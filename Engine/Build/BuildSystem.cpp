#include "BuildSystem.h"
#include "IconTool.h"

#include <Jevaing/Jevaing.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cwctype>
#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Jevaing::Internal
{
    namespace
    {
        namespace fs = std::filesystem;

        bool IsWithin(const fs::path& root, const fs::path& path)
        {
            auto a = root.begin(), b = path.begin();
            while (a != root.end() && b != path.end() && *a == *b) { ++a; ++b; }
            return a == root.end();
        }

#ifdef _WIN32
        std::wstring QuoteArgument(const std::wstring& value)
        {
            // Plain arguments stay unquoted: some tools (cmd.exe) reject quoted switches.
            if (!value.empty() && value.find_first_of(L" \t\"") == std::wstring::npos)
                return value;
            std::wstring result = L"\"";
            std::size_t slashes = 0;
            for (wchar_t c : value)
            {
                if (c == L'\\') { ++slashes; continue; }
                if (c == L'"')
                {
                    result.append(slashes * 2 + 1, L'\\');
                    result += c;
                    slashes = 0;
                    continue;
                }
                result.append(slashes, L'\\');
                slashes = 0;
                result += c;
            }
            result.append(slashes * 2, L'\\');
            return result + L"\"";
        }

        enum class ProcessOutcome
        {
            Exited,
            Failed,
            TimedOut,
            Canceled
        };

        // Tool output arrives in the console code page; ImGui and the logs use UTF-8.
        std::string ConsoleBytesToUtf8(const std::string& bytes)
        {
            if (bytes.empty()) return {};
            const int size = static_cast<int>(bytes.size());
            if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, nullptr, 0) > 0)
                return bytes;
            const int wideLength = MultiByteToWideChar(CP_OEMCP, 0, bytes.data(), size, nullptr, 0);
            if (wideLength <= 0) return bytes;
            std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
            MultiByteToWideChar(CP_OEMCP, 0, bytes.data(), size, wide.data(), wideLength);
            const int utf8Length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), wideLength,
                nullptr, 0, nullptr, nullptr);
            if (utf8Length <= 0) return bytes;
            std::string utf8(static_cast<std::size_t>(utf8Length), '\0');
            WideCharToMultiByte(CP_UTF8, 0, wide.data(), wideLength, utf8.data(), utf8Length,
                nullptr, nullptr);
            return utf8;
        }

        bool LooksLikeBuildError(const std::string& line)
        {
            std::string lower = line;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            // "error C2065" / "error LNK2019": a code must follow the prefix.
            auto codeAfter = [&lower](const std::string& prefix)
            {
                for (std::size_t at = lower.find(prefix); at != std::string::npos;
                    at = lower.find(prefix, at + 1))
                {
                    const std::size_t next = at + prefix.size();
                    if (next < lower.size() && std::isdigit(static_cast<unsigned char>(lower[next])))
                        return true;
                }
                return false;
            };
            return lower.find(": error") != std::string::npos ||
                codeAfter("error c") || codeAfter("error lnk") ||
                lower.find("fatal error") != std::string::npos ||
                lower.find("cmake error") != std::string::npos;
        }

        // Runs a child without a console window. Its stdout/stderr are forwarded
        // line by line, and the whole process tree lives in a job object so that
        // cancel or timeout also stops MSBuild/compiler grandchildren.
        ProcessOutcome RunProcessCaptured(const std::vector<std::wstring>& arguments,
            DWORD& exitCode, DWORD timeout, BuildProgress* progress,
            std::vector<std::string>* errorLines)
        {
            exitCode = 1;
            std::wstring command;
            for (const auto& arg : arguments)
            {
                if (!command.empty()) command += L' ';
                command += QuoteArgument(arg);
            }

            SECURITY_ATTRIBUTES security{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
            HANDLE readPipe = nullptr;
            HANDLE writePipe = nullptr;
            if (!CreatePipe(&readPipe, &writePipe, &security, 0))
                return ProcessOutcome::Failed;
            SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);
            HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ,
                FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr);

            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdInput = nullInput == INVALID_HANDLE_VALUE ? nullptr : nullInput;
            startup.hStdOutput = writePipe;
            startup.hStdError = writePipe;

            HANDLE job = CreateJobObjectW(nullptr, nullptr);
            if (job)
            {
                JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
                limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                SetInformationJobObject(job, JobObjectExtendedLimitInformation,
                    &limits, sizeof(limits));
            }

            PROCESS_INFORMATION process{};
            const BOOL created = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE,
                CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup, &process);
            CloseHandle(writePipe);
            if (nullInput != INVALID_HANDLE_VALUE) CloseHandle(nullInput);
            if (!created)
            {
                CloseHandle(readPipe);
                if (job) CloseHandle(job);
                return ProcessOutcome::Failed;
            }
            if (job && !AssignProcessToJobObject(job, process.hProcess))
            {
                CloseHandle(job);
                job = nullptr;
            }
            ResumeThread(process.hThread);

            std::string pending;
            auto emitLine = [&](std::string line)
            {
                while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                    line.pop_back();
                if (line.empty()) return;
                line = ConsoleBytesToUtf8(line);
                if (progress) progress->AppendLine(line);
                if (errorLines && errorLines->size() < 200 && LooksLikeBuildError(line))
                    errorLines->push_back(line);
            };
            auto drain = [&]()
            {
                DWORD available = 0;
                while (PeekNamedPipe(readPipe, nullptr, 0, nullptr, &available, nullptr) &&
                    available > 0)
                {
                    char buffer[4096];
                    DWORD read = 0;
                    const DWORD request = std::min<DWORD>(available, sizeof(buffer));
                    if (!ReadFile(readPipe, buffer, request, &read, nullptr) || read == 0) break;
                    pending.append(buffer, read);
                }
                std::size_t newline = 0;
                while ((newline = pending.find('\n')) != std::string::npos)
                {
                    emitLine(pending.substr(0, newline));
                    pending.erase(0, newline + 1);
                }
            };

            const ULONGLONG started = GetTickCount64();
            ProcessOutcome outcome = ProcessOutcome::Exited;
            for (;;)
            {
                const DWORD wait = WaitForSingleObject(process.hProcess, 50);
                drain();
                if (wait == WAIT_OBJECT_0) break;
                if (wait != WAIT_TIMEOUT) { outcome = ProcessOutcome::Failed; break; }
                if (progress && progress->CancelRequested.load())
                { outcome = ProcessOutcome::Canceled; break; }
                if (timeout != INFINITE && GetTickCount64() - started >= timeout)
                { outcome = ProcessOutcome::TimedOut; break; }
            }
            if (outcome != ProcessOutcome::Exited)
            {
                if (job) TerminateJobObject(job, 1);
                else TerminateProcess(process.hProcess, 1);
                WaitForSingleObject(process.hProcess, 5000);
            }
            drain();
            emitLine(pending);
            if (outcome == ProcessOutcome::Exited &&
                !GetExitCodeProcess(process.hProcess, &exitCode))
                outcome = ProcessOutcome::Failed;
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            CloseHandle(readPipe);
            if (job) CloseHandle(job);
            return outcome;
        }

        bool RunProcess(const std::vector<std::wstring>& arguments, DWORD& exitCode,
            DWORD timeout = INFINITE, BuildProgress* progress = nullptr,
            std::vector<std::string>* errorLines = nullptr)
        {
            return RunProcessCaptured(arguments, exitCode, timeout, progress, errorLines) ==
                ProcessOutcome::Exited;
        }

        // Serializes builds that share one .jevaing-build directory, e.g. two
        // editors or Play and Build at the same time.
        class BuildDirectoryLock
        {
        public:
            explicit BuildDirectoryLock(const fs::path& buildDir)
            {
                std::wstring key = buildDir.wstring();
                std::transform(key.begin(), key.end(), key.begin(), [](wchar_t c)
                {
                    return static_cast<wchar_t>(std::towlower(c));
                });
                const std::wstring name = L"Local\\JevaingBuild-" +
                    std::to_wstring(std::hash<std::wstring>{}(key));
                m_mutex = CreateMutexW(nullptr, FALSE, name.c_str());
            }
            ~BuildDirectoryLock()
            {
                if (m_owned) ReleaseMutex(m_mutex);
                if (m_mutex) CloseHandle(m_mutex);
            }
            BuildDirectoryLock(const BuildDirectoryLock&) = delete;
            BuildDirectoryLock& operator=(const BuildDirectoryLock&) = delete;

            // Returns false when canceled before the lock became available.
            bool Acquire(BuildProgress* progress)
            {
                if (!m_mutex) return true;
                for (;;)
                {
                    const DWORD wait = WaitForSingleObject(m_mutex, 100);
                    if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
                    {
                        m_owned = true;
                        return true;
                    }
                    if (wait != WAIT_TIMEOUT) return true;
                    if (progress)
                    {
                        progress->Phase = BuildPhase::WaitingForLock;
                        if (progress->CancelRequested.load()) return false;
                    }
                }
            }

        private:
            HANDLE m_mutex = nullptr;
            bool m_owned = false;
        };

        bool IsProcessAlive(DWORD processId)
        {
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
            if (!process) return GetLastError() == ERROR_ACCESS_DENIED;
            DWORD code = 0;
            const bool alive = GetExitCodeProcess(process, &code) && code == STILL_ACTIVE;
            CloseHandle(process);
            return alive;
        }

        // A running game keeps its .exe locked, but Windows allows renaming it.
        void CopyReplacingLockedFile(const fs::path& source, const fs::path& destination,
            std::error_code& ec)
        {
            ec.clear();
            fs::copy_file(source, destination, fs::copy_options::overwrite_existing, ec);
            if (!ec || !fs::exists(destination)) return;
            std::error_code renameError;
            const fs::path aside = destination.string() + ".old-" +
                std::to_string(GetTickCount64());
            fs::rename(destination, aside, renameError);
            if (renameError) return;
            ec.clear();
            fs::copy_file(source, destination, fs::copy_options::overwrite_existing, ec);
            std::error_code ignored;
            fs::remove(aside, ignored);
        }

        void RemoveStaleRenamedFiles(const fs::path& directory)
        {
            std::error_code ec;
            for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
            {
                if (it->is_symlink(ec) || !it->is_regular_file(ec)) continue;
                if (it->path().filename().string().find(".old-") == std::string::npos) continue;
                std::error_code ignored;
                fs::remove(it->path(), ignored);
            }
        }
#endif

        bool IsValidProjectName(const std::string& name)
        {
            if (name.empty() || name.size() > 64 || !std::isalpha(static_cast<unsigned char>(name[0])))
                return false;

            return std::all_of(name.begin(), name.end(), [](unsigned char c)
            {
                return std::isalnum(c) || c == '_' || c == '-';
            });
        }

        void ReplaceAll(std::string& value, const std::string& from, const std::string& to)
        {
            std::size_t position = 0;
            while ((position = value.find(from, position)) != std::string::npos)
            {
                value.replace(position, from.length(), to);
                position += to.length();
            }
        }

        bool WriteFile(const fs::path& path, const std::string& content, std::string& error)
        {
            std::ofstream out(path, std::ios::binary);
            if (!out || !(out << content))
            {
                error = "Cannot write: " + path.string();
                return false;
            }
            return true;
        }

        const char* ConfigurationName(BuildConfiguration configuration)
        {
            return configuration == BuildConfiguration::Release ? "Release" : "Debug";
        }

        std::string RcEscape(const std::string& value)
        {
            std::string escaped;
            for (char character : value)
            {
                if (character == '"' || character == '\\') escaped.push_back('\\');
                escaped.push_back(character);
            }
            return escaped;
        }

        // "1.2.3" -> "1,2,3,0"; missing/invalid parts become 0.
        std::string VersionToCommaQuad(const std::string& version)
        {
            int parts[4] = { 0, 0, 0, 0 };
            std::size_t start = 0;
            for (int index = 0; index < 4 && start <= version.size(); ++index)
            {
                const std::size_t dot = version.find('.', start);
                const std::string piece = version.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
                if (!piece.empty()) parts[index] = piece.empty() ? 0 : (std::atoi(piece.c_str()) < 0 ? 0 : std::atoi(piece.c_str()));
                if (dot == std::string::npos) break;
                start = dot + 1;
            }
            return std::to_string(parts[0]) + "," + std::to_string(parts[1]) + "," +
                std::to_string(parts[2]) + "," + std::to_string(parts[3]);
        }

        // Prepares an optional Windows resource (.rc) embedding the project's
        // icon and version metadata into the exported/Play executable. Writes
        // into buildDir so it never touches the project's own files. Returns
        // an empty path (not an error) when the project has no icon set and
        // no metadata to embed; the generated CMakeLists.txt treats a missing
        // resource file as "nothing to embed".
        fs::path PrepareGameResource(const ProjectConfig& project, const fs::path& buildDir, std::string& error)
        {
            error.clear();
            const bool hasIcon = !project.IconPath.empty();
            const bool hasMetadata = !project.CompanyName.empty() || !project.Description.empty() ||
                !project.GetEffectiveProductName().empty();
            if (!hasIcon && !hasMetadata) return {};

            const fs::path resourceDir = buildDir / "resource";
            std::error_code dirError;
            fs::create_directories(resourceDir, dirError);
            if (dirError)
            {
                error = "Cannot create resource directory: " + dirError.message();
                return {};
            }

            fs::path iconIcoPath;
            if (hasIcon)
            {
                std::string resolvedIcon, resolveError;
                if (!Project::ResolvePathChecked(project, project.IconPath, resolvedIcon, resolveError))
                {
                    error = "Invalid project icon path: " + resolveError;
                    return {};
                }
                iconIcoPath = resolvedIcon;
                if (iconIcoPath.extension() != ".ico")
                {
                    // Defensive: Project Settings always saves a .ico, but a
                    // hand-edited jevaing.project could point at a PNG.
                    const fs::path converted = resourceDir / "icon.ico";
                    if (!ConvertImageToIco(iconIcoPath.string(), converted.string(), error)) return {};
                    iconIcoPath = converted;
                }
            }

            std::ostringstream rc;
            rc << "#include <winres.h>\n";
            if (hasIcon)
                rc << "IDI_ICON1 ICON \"" << RcEscape(iconIcoPath.generic_string()) << "\"\n";
            rc << "VS_VERSION_INFO VERSIONINFO\n"
               << "FILEVERSION " << VersionToCommaQuad(project.Version) << "\n"
               << "PRODUCTVERSION " << VersionToCommaQuad(project.Version) << "\n"
               << "FILEFLAGSMASK 0x3fL\nFILEFLAGS 0x0L\nFILEOS 0x40004L\nFILETYPE 0x1L\nFILESUBTYPE 0x0L\n"
               << "BEGIN\n"
               << "  BLOCK \"StringFileInfo\"\n  BEGIN\n    BLOCK \"040904b0\"\n    BEGIN\n"
               << "      VALUE \"CompanyName\", \"" << RcEscape(project.CompanyName) << "\"\n"
               << "      VALUE \"FileDescription\", \"" << RcEscape(project.Description) << "\"\n"
               << "      VALUE \"FileVersion\", \"" << RcEscape(project.Version) << "\"\n"
               << "      VALUE \"ProductName\", \"" << RcEscape(project.GetEffectiveProductName()) << "\"\n"
               << "      VALUE \"ProductVersion\", \"" << RcEscape(project.Version) << "\"\n"
               << "    END\n  END\n"
               << "  BLOCK \"VarFileInfo\"\n  BEGIN\n    VALUE \"Translation\", 0x409, 1200\n  END\n"
               << "END\n";

            const fs::path rcPath = resourceDir / "game.rc";
            if (!WriteFile(rcPath, rc.str(), error)) return {};
            return rcPath;
        }

        bool CopyDirectory(const fs::path& source, const fs::path& destination, std::string& error)
        {
            std::error_code ec;
            if (fs::exists(destination, ec))
            {
                for (fs::recursive_directory_iterator entry(destination, fs::directory_options::none, ec), end;
                    !ec && entry != end; entry.increment(ec))
                {
                    if (entry->is_symlink(ec) || ec)
                    {
                        error = "Export destination contains a symbolic link: " + entry->path().string();
                        return false;
                    }
                }
                if (ec) { error = "Cannot inspect export destination: " + ec.message(); return false; }
            }
            fs::create_directories(destination, ec);
            if (ec)
            {
                error = "Cannot create destination: " + ec.message();
                return false;
            }
            if (!fs::exists(source))
                return true;

            for (fs::recursive_directory_iterator entry(source, fs::directory_options::none, ec), end;
                !ec && entry != end; entry.increment(ec))
            {
                if (entry->is_symlink(ec) || ec)
                {
                    error = "Asset directory contains a symbolic link or cannot be inspected: " + entry->path().string();
                    return false;
                }
            }
            if (ec) { error = "Cannot inspect assets: " + ec.message(); return false; }

            fs::copy(source, destination,
                fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
            if (ec)
            {
                error = "Cannot copy assets: " + ec.message();
                return false;
            }
            return true;
        }

        // Only the project's own source is compiled. The engine source path is
        // passed at build time, never written into the generated CMake project.
        const char* ProjectCmake = R"JEVAING(cmake_minimum_required(VERSION 3.20)
project(@NAME@ LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(JEVAING_ENGINE_ROOT "" CACHE PATH "Path to Jevaing engine source")
if(NOT EXISTS "@DOLLAR@{JEVAING_ENGINE_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Set JEVAING_ENGINE_ROOT to the Jevaing source directory.")
endif()
set(JEVAING_BUILD_SANDBOX OFF CACHE BOOL "" FORCE)
set(JEVAING_BUILD_EDITOR OFF CACHE BOOL "" FORCE)
set(JEVAING_BUILD_XBOX_SMOKE_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("@DOLLAR@{JEVAING_ENGINE_ROOT}" JevaingBuild)

file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS
    "@DOLLAR@{CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "@DOLLAR@{CMAKE_CURRENT_SOURCE_DIR}/*.c"
)
list(FILTER GAME_SOURCES EXCLUDE REGEX "[/\\\\](\\.jevaing-build|\\.jevaing-play|\\.git|Builds)[/\\\\]")
add_executable(@NAME@ @DOLLAR@{GAME_SOURCES})
target_include_directories(@NAME@ PRIVATE Source)
target_link_libraries(@NAME@ PRIVATE JevaingEngine)
# Set by the editor/BuildSystem when Project Settings has an icon or
# version metadata to embed; harmless no-op otherwise.
if(WIN32 AND DEFINED JEVAING_GAME_RESOURCE_RC AND EXISTS "@DOLLAR@{JEVAING_GAME_RESOURCE_RC}")
    target_sources(@NAME@ PRIVATE "@DOLLAR@{JEVAING_GAME_RESOURCE_RC}")
endif()
set_target_properties(@NAME@ PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "@DOLLAR@{CMAKE_CURRENT_BINARY_DIR}/bin/Debug"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "@DOLLAR@{CMAKE_CURRENT_BINARY_DIR}/bin/Release"
)
add_custom_command(TARGET @NAME@ POST_BUILD
    COMMAND "@DOLLAR@{CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:@NAME@>/Assets"
    COMMAND "@DOLLAR@{CMAKE_COMMAND}" -E copy_directory "@DOLLAR@{CMAKE_CURRENT_SOURCE_DIR}/Assets" "$<TARGET_FILE_DIR:@NAME@>/Assets"
    COMMAND "@DOLLAR@{CMAKE_COMMAND}" -E copy_directory "@DOLLAR@{CMAKE_CURRENT_SOURCE_DIR}/Scenes" "$<TARGET_FILE_DIR:@NAME@>/Scenes"
    COMMAND "@DOLLAR@{CMAKE_COMMAND}" -E copy_if_different "@DOLLAR@{CMAKE_CURRENT_SOURCE_DIR}/jevaing.project" "$<TARGET_FILE_DIR:@NAME@>/jevaing.project"
    VERBATIM
)
)JEVAING";

        const char* GameHeader = R"JEVAING(#pragma once
#ifdef __cplusplus
extern "C" {
#endif
float JevaingDemoSpeed(void);
#ifdef __cplusplus
}
#endif
)JEVAING";

        const char* GameC = R"JEVAING(#include "GameCode.h"
float JevaingDemoSpeed(void) { return 2.0f; }
)JEVAING";

        // Like Unity: the executable only boots the project. Gameplay lives in
        // Behaviour scripts attached to entities in the scene.
        const char* GameCpp = R"JEVAING(#include <Jevaing/Jevaing.h>

// Entry point. RunProject loads jevaing.project, opens the startup scene and
// runs every Behaviour attached to its entities (Unity's MonoBehaviours).
// Write gameplay in Behaviour scripts such as Source/PlayerController.cpp.
int main(int argc, char** argv)
{
    Jevaing::GameConfig config;
    config.Width = 1280;
    config.Height = 720;
    return Jevaing::RunProject(argc, argv, config);
}
)JEVAING";

        const char* PlayerControllerCpp = R"JEVAING(#include <Jevaing/Jevaing.h>
#include "GameCode.h"

using namespace Jevaing;

// Attached to the "Player" entity in Scenes/main.scene.
// Move with WASD / arrow keys / gamepad, jump scale with Space.
class PlayerController : public Behaviour
{
public:
    float Speed = 3.0f;

    void Start() override
    {
        Debug::Log("PlayerController started on ", gameObject.GetName());
    }

    void Update(float deltaTime) override
    {
        const float speed = Speed * JevaingDemoSpeed() * 0.5f;
        const Vec3 move = {
            Input::GetAxis("Horizontal") * speed * deltaTime,
            Input::GetAxis("Vertical") * speed * deltaTime,
            0.0f
        };
        gameObject.Translate(move);
        gameObject.Rotate({ 0.0f, deltaTime, 0.0f });

        if (Input::GetButtonDown("Jump"))
            gameObject.SetScale(gameObject.GetScale().X > 1.0f ? Vec3::One() : Vec3{ 1.5f, 1.5f, 1.5f });
        if (Input::GetButtonDown("Cancel"))
            Application::Quit();
    }

    void OnGUI(Graphics2D& gui) override
    {
        gui.DrawText2D("WASD MOVE - SPACE GROW - ESC QUIT", { 0.0f, -0.9f }, 0.045f, Color::White());
    }
};

JEVAING_BEHAVIOUR(PlayerController)
)JEVAING";
        bool SaveAndRestoreSceneTest(bool playMode, std::string& error)
        {
            struct CameraProbe final : Graphics3D
            {
                PerspectiveCamera Camera;
                bool Seen = false;
                void SetCamera(const PerspectiveCamera& camera) override
                { Camera = camera; Seen = true; }
                void DrawSkybox(const Skybox&) override {}
                void DrawCube(const Transform&, const Color&) override {}
                void DrawMesh(const Mesh&, const Transform&, const Material&) override {}
                void SetDirectionalLight(const DirectionalLight&) override {}
            };
            error.clear();
            const fs::path file = fs::temp_directory_path() /
                (std::string(playMode ? "jevaing-play-restore-" : "jevaing-roundtrip-") +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".scene");

            Scene editable("test");
            const EntityId object = editable.CreateEntity("Box");
            editable.FindEntity(object)->Transform.LocalTransform.Position = {1.0f, 2.0f, 3.0f};
            editable.FindEntity(object)->Scripts.push_back("Source/MoveBox.cpp");
            const EntityId cameraId = editable.CreateEntity("Camera");
            SceneEntity* testCamera = editable.FindEntity(cameraId);
            testCamera->Camera = CameraComponent{};
            testCamera->Camera->Primary = true;
            testCamera->Transform.LocalTransform.Position = { 2.0f, 3.0f, 4.0f };
            testCamera->Transform.LocalTransform.Rotation.Y = Pi * 0.5f;
            const EntityId child = editable.CreateEntity("Child");
            if (!editable.SetParent(child, object, &error))
                return false;
            const EntityId canvasId = editable.CreateEntity("Canvas");
            SceneEntity* canvas = editable.FindEntity(canvasId);
            canvas->Canvas = CanvasComponent{};
            canvas->Canvas->ReferenceResolution = { 1600.0f, 900.0f };
            canvas->RectTransform = RectTransformComponent{};
            const EntityId buttonId = editable.CreateEntity("PlayButton");
            SceneEntity* button = editable.FindEntity(buttonId);
            button->RectTransform = RectTransformComponent{};
            button->RectTransform->AnchoredPosition = { 40.0f, -25.0f };
            button->UIImage = UIImageComponent{};
            button->UIText = UITextComponent{};
            button->UIText->Text = "PLAY";
            button->UIButton = UIButtonComponent{};
            if (!editable.SetParent(buttonId, canvasId, &error))
                return false;
            if (playMode) editable.ClearSkybox();
            if (!editable.Save(file.string(), error))
                return false;

            Scene loaded;
            const bool read = loaded.Load(file.string(), "", error);
            std::error_code ignored;
            fs::remove(file, ignored);
            if (!read)
                return false;
            CameraProbe probe;
            loaded.Render(probe);
            if (!probe.Seen || std::fabs(probe.Camera.Position.X - 2.0f) > 0.001f ||
                std::fabs(probe.Camera.Target.X - 3.0f) > 0.001f ||
                std::fabs(probe.Camera.Target.Z - 4.0f) > 0.001f)
            {
                error = "Camera direction did not follow its saved transform.";
                return false;
            }

            auto* restored = loaded.FindEntityByName("Box");
            auto* restoredChild = loaded.FindEntityByName("Child");
            if (!restored || !restoredChild || restoredChild->Parent != restored->Id)
            {
                error = "Hierarchy was lost when restoring a scene.";
                return false;
            }
            if (restored->Scripts != std::vector<std::string>{ "Source/MoveBox.cpp" })
            {
                error = "Attached scripts were lost when restoring a scene.";
                return false;
            }
            if ((!playMode && !loaded.GetSkybox()) || (playMode && loaded.GetSkybox()))
            {
                error = "Default or disabled skybox state was not preserved.";
                return false;
            }
            if (std::fabs(restored->Transform.LocalTransform.Position.X - 1.0f) > 0.001f)
            {
                error = "Scene transform roundtrip failed.";
                return false;
            }
            RegisterScript("Source/MoveBox.cpp", [](Scene& scene, EntityId id, double dt)
            {
                if (auto* entity = scene.FindEntity(id))
                    entity->Transform.LocalTransform.Position.X += static_cast<float>(dt);
            });
            loaded.Update(0.5);
            if (std::fabs(restored->Transform.LocalTransform.Position.X - 1.5f) > 0.001f)
            {
                error = "Attached script did not update its entity.";
                return false;
            }
            const SceneEntity* restoredCanvas = loaded.FindEntityByName("Canvas");
            const SceneEntity* restoredButton = loaded.FindEntityByName("PlayButton");
            if (!restoredCanvas || !restoredCanvas->Canvas || !restoredCanvas->RectTransform ||
                std::fabs(restoredCanvas->Canvas->ReferenceResolution.X - 1600.0f) > 0.001f ||
                !restoredButton || restoredButton->Parent != restoredCanvas->Id ||
                !restoredButton->RectTransform || !restoredButton->UIImage ||
                !restoredButton->UIText || restoredButton->UIText->Text != "PLAY" ||
                !restoredButton->UIButton)
            {
                error = "Canvas UI components were lost when restoring a scene.";
                return false;
            }

            if (playMode)
            {
                restored->Transform.LocalTransform.Position.X = 99.0f;
                const auto* original = editable.FindEntityByName("Box");
                if (!original || std::fabs(original->Transform.LocalTransform.Position.X - 1.0f) > 0.001f)
                {
                    error = "Play Mode mutated the original edit scene.";
                    return false;
                }
            }
            return true;
        }
    }

    const char* BuildPhaseToString(BuildPhase phase)
    {
        switch (phase)
        {
            case BuildPhase::Idle: return "Idle";
            case BuildPhase::WaitingForLock: return "Waiting for another build";
            case BuildPhase::Configuring: return "Configuring CMake";
            case BuildPhase::Compiling: return "Compiling C/C++";
            case BuildPhase::Staging: return "Staging files";
            case BuildPhase::SmokeTest: return "Running smoke test";
            case BuildPhase::Finished: return "Finished";
        }
        return "Unknown";
    }

    void BuildProgress::AppendLine(const std::string& line)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_last = line;
        if (m_pending.size() < 20000) m_pending.push_back(line);
    }

    std::vector<std::string> BuildProgress::TakeLines()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::vector<std::string> lines;
        lines.swap(m_pending);
        return lines;
    }

    std::string BuildProgress::LastLine() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_last;
    }

    const char* PlayBuildFolderName()
    {
        return ".jevaing-play";
    }

    void CleanupStalePlayBuilds(const std::string& projectDirectory)
    {
#ifdef _WIN32
        if (projectDirectory.empty()) return;
        const fs::path project(projectDirectory);
        auto removeIfDead = [](const fs::path& folder, const std::string& pidText)
        {
            if (pidText.empty() || pidText.size() > 10 ||
                !std::all_of(pidText.begin(), pidText.end(), [](unsigned char c) { return std::isdigit(c); }))
                return;
            const unsigned long long pid = std::stoull(pidText);
            if (pid == GetCurrentProcessId() || pid > 0xffffffffull ||
                IsProcessAlive(static_cast<DWORD>(pid))) return;
            std::error_code ec;
            if (fs::is_symlink(folder, ec) || ec) return;
            fs::remove_all(folder, ec);
        };
        std::error_code ec;
        const fs::path playRoot = project / PlayBuildFolderName();
        if (!fs::is_symlink(playRoot, ec))
            for (fs::directory_iterator it(playRoot, ec), end; !ec && it != end; it.increment(ec))
                if (it->is_directory(ec) && !it->is_symlink(ec))
                    removeIfDead(it->path(), it->path().filename().string());
        // Older editors staged Play builds in Builds/.jevaing-play-<pid>.
        ec.clear();
        const fs::path legacyRoot = project / "Builds";
        const std::string legacyPrefix = ".jevaing-play-";
        if (!fs::is_symlink(legacyRoot, ec))
            for (fs::directory_iterator it(legacyRoot, ec), end; !ec && it != end; it.increment(ec))
            {
                const std::string name = it->path().filename().string();
                if (it->is_directory(ec) && !it->is_symlink(ec) &&
                    name.rfind(legacyPrefix, 0) == 0)
                    removeIfDead(it->path(), name.substr(legacyPrefix.size()));
            }
#else
        (void)projectDirectory;
#endif
    }

    const char* BuildTargetToString(BuildTarget target)
    {
        switch (target)
        {
            case BuildTarget::WindowsDesktopX64: return "Windows Desktop x64";
            case BuildTarget::XboxDevModeUwpX64: return "Xbox Dev Mode / UWP x64";
            case BuildTarget::XboxOneGdkX64: return "Xbox One / GDK x64";
            case BuildTarget::XboxSeriesGdkX64: return "Xbox Series X|S / GDK x64";
        }
        return "Unknown";
    }

    std::vector<BuildTargetInfo> GetBuildTargetInfo()
    {
#ifdef _WIN32
        constexpr bool windows = true;
#else
        constexpr bool windows = false;
#endif
        return {
            {BuildTarget::WindowsDesktopX64, "Windows Desktop x64", windows, false,
                windows ? "Requires CMake and the MSVC toolchain." : "Windows host required."},
            {BuildTarget::XboxDevModeUwpX64, "Xbox Dev Mode / UWP x64", false, true,
                "Experimental smoke test only; packaging and hardware launch not verified."},
            {BuildTarget::XboxOneGdkX64, "Xbox One / GDK x64", false, true,
                "Requires an authorized GDK; commercial build not implemented."},
            {BuildTarget::XboxSeriesGdkX64, "Xbox Series X|S / GDK x64", false, true,
                "Requires an authorized GDK; commercial build not implemented."}
        };
    }

    bool CreateProjectFromTemplate(
        const std::string& name, const std::string& parent,
        std::string& projectFile, std::string& error)
    {
        error.clear();
        projectFile.clear();
        if (!IsValidProjectName(name))
        {
            error = "Project name must start with a letter and contain only letters, digits, - or _.";
            return false;
        }

        const fs::path directory = fs::path(parent) / name;
        if (fs::exists(directory))
        {
            error = "Project directory already exists: " + directory.string();
            return false;
        }

        std::error_code ec;
        fs::create_directories(directory / "Assets" / "Models", ec);
        if (!ec) fs::create_directories(directory / "Assets" / "Textures", ec);
        if (!ec) fs::create_directories(directory / "Assets" / "Sprites", ec);
        if (!ec) fs::create_directories(directory / "Assets" / "Audio", ec);
        if (!ec) fs::create_directories(directory / "Assets" / "Prefabs", ec);
        if (!ec) fs::create_directories(directory / "Scenes", ec);
        if (!ec) fs::create_directories(directory / "Source", ec);
        if (ec)
        {
            error = "Cannot create project: " + ec.message();
            return false;
        }

        ProjectConfig project;
        project.Name = name;
        project.StartupScene = "Scenes/main.scene";
        project.AssetRoot = "Assets";
        project.SceneRoot = "Scenes";
        project.ProjectDirectory = directory.string();

        Scene scene("main");
        const EntityId camera = scene.CreateEntity("Camera");
        scene.FindEntity(camera)->Camera = CameraComponent{};
        scene.FindEntity(camera)->Camera->Primary = true;
        scene.FindEntity(camera)->Transform.LocalTransform.Position = { 0.0f, 1.0f, -6.0f };
        scene.FindEntity(camera)->Tag = "MainCamera";
        const EntityId light = scene.CreateEntity("Directional Light");
        scene.FindEntity(light)->Light = LightComponent{};
        scene.FindEntity(light)->Transform.LocalTransform.Rotation = { 0.9f, -0.5f, 0.0f };
        const EntityId player = scene.CreateEntity("Player");
        SceneEntity* playerEntity = scene.FindEntity(player);
        playerEntity->Tag = "Player";
        playerEntity->MeshRenderer = MeshRendererComponent{};
        playerEntity->MeshRenderer->HasMaterialOverride = true;
        playerEntity->MeshRenderer->MaterialOverride.BaseColor = { 0.25f, 0.65f, 0.95f, 1.0f };
        playerEntity->Scripts.push_back("Source/PlayerController.cpp");
        const bool saved =
            Project::Save((directory / "jevaing.project").string(), project, error) &&
            scene.Save((directory / "Scenes" / "main.scene").string(), error);
        if (!saved)
            return false;

        std::string cmake = ProjectCmake;
        ReplaceAll(cmake, "@NAME@", name);
        ReplaceAll(cmake, "@DOLLAR@", "$");
        if (!WriteFile(directory / "CMakeLists.txt", cmake, error) ||
            !WriteFile(directory / "Source" / "Game.cpp", GameCpp, error) ||
            !WriteFile(directory / "Source" / "PlayerController.cpp", PlayerControllerCpp, error) ||
            !WriteFile(directory / "Source" / "GameCode.c", GameC, error) ||
            !WriteFile(directory / "Source" / "GameCode.h", GameHeader, error))
            return false;

        projectFile = (directory / "jevaing.project").string();
        return true;
    }

    BuildResult BuildWindowsDesktop(
        const ProjectConfig& project, const BuildSettings& settings, bool runAfterBuild)
    {
        return BuildWindowsDesktop(project, settings, runAfterBuild, nullptr);
    }

    BuildResult BuildWindowsDesktop(
        const ProjectConfig& project, const BuildSettings& settings, bool runAfterBuild,
        BuildProgress* progress)
    {
        BuildResult result;
        auto canceled = [&]()
        {
            if (!progress || !progress->CancelRequested.load()) return false;
            result.Success = false;
            result.Canceled = true;
            result.Message = "Build canceled.";
            progress->Phase = BuildPhase::Finished;
            return true;
        };
        auto setPhase = [&](BuildPhase phase)
        {
            if (progress) progress->Phase = phase;
        };
        if (canceled()) return result;
#ifndef _WIN32
        (void)project;
        (void)settings;
        (void)runAfterBuild;
        (void)setPhase;
        result.Message = "Windows Desktop builds require a Windows development host.";
        return result;
#else
        if (settings.Target != BuildTarget::WindowsDesktopX64)
        {
            result.Message = "Unsupported target for Windows Desktop build.";
            return result;
        }
        if (!settings.TrustProjectBuildScripts)
        {
            result.Message = "Building executes the project's CMake scripts. Enable trust for this project explicitly.";
            return result;
        }
        std::string validationError;
        if (!Project::Validate(project, validationError))
        {
            result.Message = validationError;
            return result;
        }
#ifndef JEVAING_SOURCE_ROOT
        result.Message = "JEVAING_SOURCE_ROOT is not configured.";
        return result;
#else
        const fs::path projectDir = fs::absolute(project.ProjectDirectory);
        const fs::path engineRoot = fs::path(JEVAING_SOURCE_ROOT);
        const fs::path cmakeFile = projectDir / "CMakeLists.txt";
        if (!fs::exists(cmakeFile) || !fs::exists(engineRoot / "CMakeLists.txt"))
        {
            result.Message = "Project or engine CMakeLists.txt not found.";
            return result;
        }

        const std::string config = ConfigurationName(settings.Configuration);
        const fs::path buildDir = projectDir / ".jevaing-build";
        const fs::path outputDir = settings.OutputDirectory.empty()
            ? projectDir / "Builds"
            : (fs::path(settings.OutputDirectory).is_absolute()
                ? fs::path(settings.OutputDirectory)
                : projectDir / settings.OutputDirectory);
        std::error_code pathError;
        const fs::path canonicalProject = fs::weakly_canonical(projectDir, pathError);
        const fs::path canonicalOutput = fs::weakly_canonical(outputDir, pathError);
        const fs::path canonicalAssets = fs::weakly_canonical(projectDir / project.AssetRoot, pathError);
        const fs::path canonicalScenes = fs::weakly_canonical(projectDir / project.SceneRoot, pathError);
        const fs::path canonicalSource = fs::weakly_canonical(projectDir / "Source", pathError);
        const fs::path canonicalBuild = fs::weakly_canonical(buildDir, pathError);
        const std::string startup = settings.StartupScene.empty() ? project.StartupScene : settings.StartupScene;
        std::vector<std::string> selectedScenes = settings.ScenesInBuild;
        if (selectedScenes.empty()) selectedScenes.push_back(startup);
        if (std::find(selectedScenes.begin(), selectedScenes.end(), startup) == selectedScenes.end())
        {
            result.Message = "Startup scene must be included in Scenes in Build.";
            return result;
        }
        std::vector<fs::path> scenePaths;
        for (const std::string& scene : selectedScenes)
        {
            std::string resolved, sceneError;
            if (!Project::ResolvePathChecked(project, scene, resolved, sceneError) ||
                !IsWithin(canonicalScenes, fs::path(resolved)) ||
                !fs::is_regular_file(resolved) || fs::is_symlink(resolved))
            {
                result.Message = "Invalid scene in build: " + scene;
                return result;
            }
            scenePaths.push_back(resolved);
        }
        if (pathError || canonicalOutput == canonicalProject ||
            !IsWithin(canonicalProject, canonicalOutput) ||
            IsWithin(canonicalAssets, canonicalOutput) ||
            IsWithin(canonicalScenes, canonicalOutput) ||
            IsWithin(canonicalSource, canonicalOutput) ||
            IsWithin(canonicalBuild, canonicalOutput))
        {
            result.Message = "Build output must be inside the project and outside source, scene, asset and build directories.";
            return result;
        }
        BuildDirectoryLock buildLock(buildDir);
        if (!buildLock.Acquire(progress) || canceled()) { canceled(); return result; }

        auto failWithFirstError = [&](const std::string& message)
        {
            result.Message = message;
            if (!result.ErrorLines.empty())
                result.Message += " First error: " + result.ErrorLines.front();
        };
        std::string resourceError;
        const fs::path gameResourceRc = PrepareGameResource(project, buildDir, resourceError);
        if (!resourceError.empty())
        {
            result.Message = "Could not prepare game icon/version resource: " + resourceError;
            return result;
        }
        std::vector<std::wstring> configureArgs = {L"cmake", L"-S", projectDir.wstring(), L"-B", buildDir.wstring(),
            L"-DJEVAING_ENGINE_ROOT:PATH=" + engineRoot.wstring(),
            // Always re-pass this (possibly empty) so a stale cache entry
            // from a previous build never keeps embedding a removed icon.
            L"-DJEVAING_GAME_RESOURCE_RC:FILEPATH=" + gameResourceRc.wstring()};

        DWORD exitCode = 0;
        setPhase(BuildPhase::Configuring);
        if (!RunProcess(configureArgs, exitCode, INFINITE,
            progress, &result.ErrorLines) || exitCode != 0)
        {
            if (canceled()) return result;
            failWithFirstError("CMake configure failed. Check Visual Studio, CMake and dependencies.");
            return result;
        }
        if (canceled()) return result;
        setPhase(BuildPhase::Compiling);
        if (!RunProcess({L"cmake", L"--build", buildDir.wstring(), L"--config",
            fs::path(config).wstring(), L"--target", fs::path(project.Name).wstring()}, exitCode,
            INFINITE, progress, &result.ErrorLines) || exitCode != 0)
        {
            if (canceled()) return result;
            failWithFirstError("CMake compilation failed.");
            return result;
        }
        if (canceled()) return result;
        setPhase(BuildPhase::Staging);

        const fs::path exe = buildDir / "bin" / config / (project.Name + ".exe");
        if (!fs::exists(exe))
        {
            result.Message = "Build succeeded but game executable was not found: " + exe.string();
            return result;
        }

        std::string error;
        std::error_code ec;
        fs::create_directories(outputDir, ec);
        if (ec)
        {
            result.Message = "Cannot create output directory: " + ec.message();
            return result;
        }
        fs::path stagedComponent = outputDir;
        for (const auto& component : fs::path(project.SceneRoot))
        {
            stagedComponent /= component;
            if (fs::exists(stagedComponent, ec) && fs::is_symlink(stagedComponent, ec))
            {
                result.Message = "Export scene directory contains a symbolic link.";
                return result;
            }
            if (ec) { result.Message = "Cannot inspect export scene directory: " + ec.message(); return result; }
        }
        const fs::path stagedScenes = fs::weakly_canonical(outputDir / project.SceneRoot, ec);
        if (ec || stagedScenes == canonicalOutput || !IsWithin(canonicalOutput, stagedScenes))
        {
            result.Message = "Export scene directory escapes build output.";
            return result;
        }
        fs::remove_all(stagedScenes, ec);
        if (ec)
        {
            result.Message = "Cannot clear staged scenes: " + ec.message();
            return result;
        }
        fs::path stagedAssetComponent = outputDir;
        for (const auto& component : fs::path(project.AssetRoot))
        {
            stagedAssetComponent /= component;
            if (fs::exists(stagedAssetComponent, ec) && fs::is_symlink(stagedAssetComponent, ec))
            {
                result.Message = "Export asset directory contains a symbolic link.";
                return result;
            }
            if (ec) { result.Message = "Cannot inspect export asset directory: " + ec.message(); return result; }
        }
        const fs::path stagedAssets = fs::weakly_canonical(stagedAssetComponent, ec);
        if (ec || stagedAssets == canonicalOutput || !IsWithin(canonicalOutput, stagedAssets))
        {
            result.Message = "Export asset directory escapes build output.";
            return result;
        }
        const fs::path destination = outputDir / exe.filename();
        if (fs::is_symlink(destination, ec))
        {
            result.Message = "Export executable destination is a symbolic link.";
            return result;
        }
        ec.clear();
        RemoveStaleRenamedFiles(outputDir);
        CopyReplacingLockedFile(exe, destination, ec);
        if (ec)
        {
            result.Message = "Cannot copy the game executable (is an older copy still running?): " +
                ec.message();
            return result;
        }
        if (!CopyDirectory(projectDir / project.AssetRoot, outputDir / project.AssetRoot, error))
        {
            result.Message = error;
            return result;
        }
        for (const fs::path& scene : scenePaths)
        {
            const fs::path relative = fs::relative(scene, canonicalProject, ec);
            const fs::path staged = outputDir / relative;
            if (ec) { result.Message = "Cannot stage scene: " + ec.message(); return result; }
            fs::create_directories(staged.parent_path(), ec);
            if (!ec) fs::copy_file(scene, staged, fs::copy_options::overwrite_existing, ec);
            if (ec) { result.Message = "Cannot stage scene: " + ec.message(); return result; }
        }
        ProjectConfig exported = project;
        exported.ProjectDirectory = outputDir.string();
        exported.StartupScene = startup;
        if (!Project::Save((outputDir / "jevaing.project").string(), exported, error))
        { result.Message = "Cannot stage project metadata: " + error; return result; }

        if (settings.SmokeTestExport)
        {
            setPhase(BuildPhase::SmokeTest);
            if (!RunProcess({destination.wstring(), L"--renderer", L"null", L"--frames", L"2"},
                exitCode, 30000, progress) || exitCode != 0)
            {
                if (canceled()) return result;
                result.Message = "Exported game failed its two-frame runtime smoke test.";
                return result;
            }
        }

        setPhase(BuildPhase::Finished);
        result.Success = true;
        result.OutputPath = destination.string();
        result.Message = "Game build completed. Validate on a clean Windows installation.";
        if (runAfterBuild)
        {
            if (!RunProcess({destination.wstring()}, exitCode) || exitCode != 0)
                result.Message += " Game process returned a nonzero status.";
        }
        return result;
#endif
#endif
    }

    bool EditorSceneRoundTripTest(std::string& error)
    {
        return SaveAndRestoreSceneTest(false, error);
    }

    bool PlayModeRestoreTest(std::string& error)
    {
        return SaveAndRestoreSceneTest(true, error);
    }

    bool CancellableProcessTest(std::string& error)
    {
        error.clear();
#ifndef _WIN32
        return true;
#else
        // 1. Output of a hidden child is captured line by line.
        BuildProgress capture;
        DWORD exitCode = 1;
        if (!RunProcess({L"cmake", L"-E", L"echo", L"jevaing-capture-ok"}, exitCode,
            10000, &capture) || exitCode != 0)
        {
            error = "Could not run a captured child process (is CMake on PATH?).";
            return false;
        }
        const std::vector<std::string> lines = capture.TakeLines();
        if (std::find(lines.begin(), lines.end(), "jevaing-capture-ok") == lines.end())
        {
            error = "Child process output was not captured.";
            return false;
        }

        // 2. Cancel stops a long-running process tree quickly ("cmake -E env"
        //    runs the sleeping cmake as a grandchild, like MSBuild under cmake).
        BuildProgress cancel;
        std::thread canceller([&cancel]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            cancel.CancelRequested = true;
        });
        const auto started = std::chrono::steady_clock::now();
        const ProcessOutcome outcome = RunProcessCaptured(
            {L"cmake", L"-E", L"env", L"cmake", L"-E", L"sleep", L"30"}, exitCode, 60000, &cancel, nullptr);
        canceller.join();
        const auto elapsed = std::chrono::steady_clock::now() - started;
        if (outcome != ProcessOutcome::Canceled)
        {
            error = "Cancel did not stop the child process.";
            return false;
        }
        if (elapsed > std::chrono::seconds(10))
        {
            error = "Canceling the child process took too long.";
            return false;
        }

        // 3. A build canceled before it starts returns immediately.
        BuildProgress preCanceled;
        preCanceled.CancelRequested = true;
        ProjectConfig project;
        BuildSettings settings;
        settings.TrustProjectBuildScripts = true;
        const BuildResult result = BuildWindowsDesktop(project, settings, false, &preCanceled);
        if (result.Success || !result.Canceled)
        {
            error = "A canceled build did not report cancellation.";
            return false;
        }

        // 4. Error detection recognizes MSVC and CMake failures but not summaries.
        if (!LooksLikeBuildError("Game.cpp(3,1): error C2065: 'x': undeclared identifier") ||
            !LooksLikeBuildError("CMake Error at CMakeLists.txt:4 (message):") ||
            !LooksLikeBuildError("LINK : fatal error LNK1104: cannot open file") ||
            LooksLikeBuildError("    0 Errores") || LooksLikeBuildError("Build succeeded."))
        {
            error = "Build error line detection is wrong.";
            return false;
        }
        return true;
#endif
    }
}
