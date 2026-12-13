#include <Jevaing/Runtime.h>

#include <Jevaing/Audio.h>
#include <Jevaing/Behaviour.h>
#include <Jevaing/Input.h>
#include <Jevaing/Jevaing.h>
#include <Jevaing/Mathf.h>
#include <Jevaing/Project.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <vector>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <string>

#include "AtomicFile.h"
#include "BehaviourRuntime.h"
#include "InputState.h"
#include "Logger.h"
#include "RuntimeState.h"

namespace fs = std::filesystem;

namespace Jevaing
{
    namespace
    {
        struct TimeData
        {
            double UnscaledDelta = 0.0;
            double Delta = 0.0;
            double Elapsed = 0.0;
            double Realtime = 0.0;
            float TimeScale = 1.0f;
            float FixedDelta = 1.0f / 60.0f;
            float MaximumDelta = 1.0f / 3.0f;
            std::uint64_t Frames = 0;
        };

        TimeData& TimeState()
        {
            static TimeData data;
            return data;
        }

        int ScreenWidth = 0;
        int ScreenHeight = 0;
        bool QuitRequested = false;

        std::string& DataPathStorage()
        {
            static std::string path;
            return path;
        }

        std::string& ProductNameStorage()
        {
            static std::string name = "JevaingGame";
            return name;
        }

        std::string EnvironmentVariable(const char* name)
        {
#ifdef _WIN32
            char* buffer = nullptr;
            std::size_t size = 0;
            if (_dupenv_s(&buffer, &size, name) != 0 || !buffer) return {};
            std::string value(buffer);
            std::free(buffer);
            return value;
#else
            const char* value = std::getenv(name);
            return value ? std::string(value) : std::string{};
#endif
        }

        std::string SafeFolderName(const std::string& name)
        {
            std::string result;
            for (char c : name)
                result += (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == ' ')
                    ? c : '_';
            return result.empty() ? std::string("JevaingGame") : result;
        }
    }

    namespace Internal::RuntimeState
    {
        void BeginFrame(double rawDeltaTime)
        {
            TimeData& time = TimeState();
            const double raw = std::max(0.0, rawDeltaTime);
            time.UnscaledDelta = std::min(raw, static_cast<double>(time.MaximumDelta));
            time.Delta = time.UnscaledDelta * std::max(0.0f, time.TimeScale);
            time.Elapsed += time.Delta;
            time.Realtime += raw;
            ++time.Frames;
            Input::UpdateVirtualAxes(static_cast<float>(time.UnscaledDelta));
        }

        void SetScreenSize(int width, int height)
        {
            ScreenWidth = width;
            ScreenHeight = height;
        }

        void Reset()
        {
            const float fixedDelta = TimeState().FixedDelta;
            TimeState() = {};
            TimeState().FixedDelta = fixedDelta;
            QuitRequested = false;
        }
    }

    // --- Time -------------------------------------------------------------
    namespace Time
    {
        float DeltaTime() { return static_cast<float>(TimeState().Delta); }
        float UnscaledDeltaTime() { return static_cast<float>(TimeState().UnscaledDelta); }
        float Elapsed() { return static_cast<float>(TimeState().Elapsed); }
        float RealtimeSinceStartup() { return static_cast<float>(TimeState().Realtime); }
        float FixedDeltaTime() { return TimeState().FixedDelta; }
        void SetFixedDeltaTime(float seconds) { TimeState().FixedDelta = std::max(0.001f, seconds); }
        float TimeScale() { return TimeState().TimeScale; }
        void SetTimeScale(float scale) { TimeState().TimeScale = std::max(0.0f, scale); }
        std::uint64_t FrameCount() { return TimeState().Frames; }
        float MaximumDeltaTime() { return TimeState().MaximumDelta; }
        void SetMaximumDeltaTime(float seconds) { TimeState().MaximumDelta = std::max(0.001f, seconds); }
    }

    // --- Screen -----------------------------------------------------------
    namespace Screen
    {
        int Width() { return ScreenWidth; }
        int Height() { return ScreenHeight; }
        float AspectRatio()
        {
            return ScreenWidth > 0 && ScreenHeight > 0
                ? static_cast<float>(ScreenWidth) / static_cast<float>(ScreenHeight) : 16.0f / 9.0f;
        }
    }

    // --- Application ------------------------------------------------------
    namespace Application
    {
        void Quit() { QuitRequested = true; }
        bool IsQuitRequested() { return QuitRequested; }

        const std::string& DataPath()
        {
            std::string& path = DataPathStorage();
            if (path.empty())
            {
                std::error_code ec;
                path = fs::current_path(ec).string();
            }
            return path;
        }

        std::string PersistentDataPath()
        {
            fs::path base;
#ifdef _WIN32
            base = EnvironmentVariable("APPDATA");
#else
            base = EnvironmentVariable("XDG_DATA_HOME");
            if (base.empty())
            {
                const std::string home = EnvironmentVariable("HOME");
                if (!home.empty()) base = fs::path(home) / ".local" / "share";
            }
#endif
            if (base.empty()) base = DataPath();
            return (base / "Jevaing" / SafeFolderName(ProductName())).string();
        }

        const std::string& ProductName() { return ProductNameStorage(); }

        void SetProductName(const std::string& name)
        {
            if (!name.empty()) ProductNameStorage() = name;
        }

        void SetQuitOnEscape(bool quit) { Internal::InputState::SetQuitOnEscape(quit); }
    }

    // --- Debug ------------------------------------------------------------
    namespace Debug
    {
        void LogMessage(int severity, const std::string& message)
        {
            if (severity >= 2) Internal::Logger::Error(message);
            else if (severity == 1) Internal::Logger::Warning(message);
            else Internal::Logger::Info(message);
        }
    }

    // --- Random -----------------------------------------------------------
    namespace
    {
        std::mt19937& Generator()
        {
            static std::mt19937 generator(static_cast<std::uint32_t>(
                std::chrono::high_resolution_clock::now().time_since_epoch().count()));
            return generator;
        }
    }

    namespace Random
    {
        void InitState(std::uint32_t seed) { Generator().seed(seed); }

        float Value()
        {
            return std::uniform_real_distribution<float>(0.0f, 1.0f)(Generator());
        }

        float Range(float min, float max)
        {
            if (max < min) std::swap(min, max);
            return min + (max - min) * Value();
        }

        int Range(int min, int max)
        {
            if (max <= min) return min;
            return std::uniform_int_distribution<int>(min, max - 1)(Generator());
        }

        Vec2 InsideUnitCircle()
        {
            const float angle = Range(0.0f, 2.0f * Mathf::PI);
            const float radius = std::sqrt(Value());
            return { std::cos(angle) * radius, std::sin(angle) * radius };
        }

        Vec3 OnUnitSphere()
        {
            const float z = Range(-1.0f, 1.0f);
            const float angle = Range(0.0f, 2.0f * Mathf::PI);
            const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
            return { r * std::cos(angle), r * std::sin(angle), z };
        }

        Vec3 InsideUnitSphere()
        {
            return OnUnitSphere() * std::cbrt(Value());
        }

        Color ColorHSV(float hueMin, float hueMax, float saturationMin, float saturationMax,
            float valueMin, float valueMax)
        {
            return ColorFromHSV(Range(hueMin, hueMax), Range(saturationMin, saturationMax),
                Range(valueMin, valueMax));
        }
    }

    Color ColorFromHSV(float hue, float saturation, float value, float alpha)
    {
        hue = Mathf::Repeat(hue, 1.0f) * 6.0f;
        saturation = Mathf::Clamp01(saturation);
        value = Mathf::Clamp01(value);
        const int sector = static_cast<int>(std::floor(hue)) % 6;
        const float f = hue - std::floor(hue);
        const float p = value * (1.0f - saturation);
        const float q = value * (1.0f - saturation * f);
        const float t = value * (1.0f - saturation * (1.0f - f));
        switch (sector)
        {
            case 0: return { value, t, p, alpha };
            case 1: return { q, value, p, alpha };
            case 2: return { p, value, t, alpha };
            case 3: return { p, q, value, alpha };
            case 4: return { t, p, value, alpha };
            default: return { value, p, q, alpha };
        }
    }

    // --- PlayerPrefs ------------------------------------------------------
    namespace
    {
        struct PrefsData
        {
            bool Loaded = false;
            std::string OverridePath;
            std::string LoadedPath;
            std::map<std::string, std::string> Values;
        };

        PrefsData& Prefs()
        {
            static PrefsData data;
            return data;
        }

        std::string PrefsPath()
        {
            if (!Prefs().OverridePath.empty()) return Prefs().OverridePath;
            return (fs::path(Application::PersistentDataPath()) / "PlayerPrefs.txt").string();
        }

        std::string Escape(const std::string& text)
        {
            std::string result;
            for (char c : text)
            {
                if (c == '\\') result += "\\\\";
                else if (c == '\n') result += "\\n";
                else if (c == '\r') result += "\\r";
                else if (c == '=') result += "\\e";
                else result += c;
            }
            return result;
        }

        std::string Unescape(const std::string& text)
        {
            std::string result;
            for (std::size_t i = 0; i < text.size(); ++i)
            {
                if (text[i] != '\\' || i + 1 >= text.size()) { result += text[i]; continue; }
                const char next = text[++i];
                result += next == 'n' ? '\n' : next == 'r' ? '\r' : next == 'e' ? '=' : next;
            }
            return result;
        }

        void EnsurePrefsLoaded()
        {
            PrefsData& prefs = Prefs();
            const std::string path = PrefsPath();
            if (prefs.Loaded && prefs.LoadedPath == path) return;
            prefs.Loaded = true;
            prefs.LoadedPath = path;
            prefs.Values.clear();
            std::ifstream file(path, std::ios::binary);
            std::string line;
            while (std::getline(file, line))
            {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                const std::size_t separator = line.find('=');
                if (separator == std::string::npos) continue;
                prefs.Values[Unescape(line.substr(0, separator))] = Unescape(line.substr(separator + 1));
            }
        }
    }

    namespace PlayerPrefs
    {
        void Save()
        {
            EnsurePrefsLoaded();
            const fs::path path = PrefsPath();
            std::error_code ec;
            fs::create_directories(path.parent_path(), ec);
            std::string error;
            if (!Internal::WriteAtomicFile(path, [](std::ostream& output)
                {
                    for (const auto& [key, value] : Prefs().Values)
                        output << Escape(key) << '=' << Escape(value) << '\n';
                }, error))
                Internal::Logger::Warning("[Jevaing][PlayerPrefs] " + error);
        }

        void SetString(const std::string& key, const std::string& value)
        {
            EnsurePrefsLoaded();
            Prefs().Values[key] = value;
            Save();
        }

        std::string GetString(const std::string& key, const std::string& defaultValue)
        {
            EnsurePrefsLoaded();
            const auto found = Prefs().Values.find(key);
            return found == Prefs().Values.end() ? defaultValue : found->second;
        }

        void SetInt(const std::string& key, int value) { SetString(key, std::to_string(value)); }

        int GetInt(const std::string& key, int defaultValue)
        {
            const std::string text = GetString(key, {});
            try { return text.empty() ? defaultValue : std::stoi(text); }
            catch (const std::exception&) { return defaultValue; }
        }

        void SetFloat(const std::string& key, float value)
        {
            std::ostringstream stream;
            stream.precision(9);
            stream << value;
            SetString(key, stream.str());
        }

        float GetFloat(const std::string& key, float defaultValue)
        {
            const std::string text = GetString(key, {});
            try { return text.empty() ? defaultValue : std::stof(text); }
            catch (const std::exception&) { return defaultValue; }
        }

        bool HasKey(const std::string& key)
        {
            EnsurePrefsLoaded();
            return Prefs().Values.count(key) != 0;
        }

        void DeleteKey(const std::string& key)
        {
            EnsurePrefsLoaded();
            if (Prefs().Values.erase(key) != 0) Save();
        }

        void DeleteAll()
        {
            EnsurePrefsLoaded();
            Prefs().Values.clear();
            Save();
        }

        void SetStoragePathForTesting(const std::string& path)
        {
            Prefs().OverridePath = path;
            Prefs().Loaded = false;
        }
    }

    // --- SceneManager -------------------------------------------------------
    namespace
    {
        Scene* ActiveScene = nullptr;
        std::string& ActiveScenePath()
        {
            static std::string path;
            return path;
        }
        std::optional<std::string>& PendingSceneLoad()
        {
            static std::optional<std::string> pending;
            return pending;
        }
    }

    namespace SceneManager
    {
        void LoadScene(const std::string& scene) { PendingSceneLoad() = scene; }
        void ReloadScene() { PendingSceneLoad() = ActiveScenePath(); }
        Scene* GetActiveScene() { return ActiveScene; }
        const std::string& GetActiveScenePath() { return ActiveScenePath(); }
    }

    // --- ProjectGame --------------------------------------------------------
    ProjectGame::ProjectGame(std::string projectFile)
        : m_projectFile(std::move(projectFile))
    {
    }

    void ProjectGame::OnStart()
    {
        ProjectConfig project;
        std::string error;
        if (m_projectFile.empty() || !Project::Load(m_projectFile, project, error))
        {
            m_error = error.empty() ? "No jevaing.project file was found." : error;
            Internal::Logger::Error("[Jevaing][Project] " + m_error);
            m_failed = true;
            Application::Quit();
            return;
        }

        m_projectDirectory = project.ProjectDirectory;
        m_startupScene = project.StartupScene;
        m_sceneRoot = project.SceneRoot;
        if (!Project::ResolvePathChecked(project, project.AssetRoot, m_assetRoot, error))
            m_assetRoot = Project::ResolvePath(project, project.AssetRoot);
        DataPathStorage() = m_projectDirectory;
        Application::SetProductName(project.Name);
        Audio::SetSearchRoot(m_assetRoot);

        PendingSceneLoad().reset();
        if (!LoadSceneNow(m_startupScene))
        {
            m_failed = true;
            Application::Quit();
        }
    }

    bool ProjectGame::LoadSceneNow(const std::string& requested)
    {
        std::string relative = requested;
        const fs::path asPath(relative);
        if (!asPath.has_extension()) relative += ".scene";
        if (!asPath.has_parent_path()) relative = m_sceneRoot + "/" + relative;

        ProjectConfig project;
        project.ProjectDirectory = m_projectDirectory;
        std::string resolved;
        std::string error;
        if (!Project::ResolvePathChecked(project, relative, resolved, error))
        {
            m_error = error;
            Internal::Logger::Error("[Jevaing][SceneManager] " + error);
            return false;
        }

        auto next = std::make_unique<Scene>();
        if (!next->Load(resolved, m_assetRoot, error))
        {
            m_error = error;
            Internal::Logger::Error("[Jevaing][SceneManager] " + error);
            return false;
        }

        if (m_scene) m_scene->OnUnload();
        m_scene = std::move(next);
        ActiveScene = m_scene.get();
        ActiveScenePath() = relative;
        PhysicsSettings physics = m_scene->GetPhysicsSettings();
        physics.FixedDeltaTime = Time::FixedDeltaTime();
        m_scene->SetPhysicsSettings(physics);
        // Unity sends Awake to every active object when a scene loads.
        m_scene->GetBehaviourRuntime().Sync(*m_scene);
        Internal::Logger::Info("[Jevaing][SceneManager] Loaded " + relative);
        return true;
    }

    void ProjectGame::OnUpdate(double deltaTime)
    {
        if (m_failed) return;
        if (PendingSceneLoad())
        {
            const std::string request = *PendingSceneLoad();
            PendingSceneLoad().reset();
            LoadSceneNow(request);
        }
        if (!m_scene) return;
        PhysicsSettings physics = m_scene->GetPhysicsSettings();
        physics.FixedDeltaTime = Time::FixedDeltaTime();
        m_scene->SetPhysicsSettings(physics);
        m_scene->Update(deltaTime);
    }

    void ProjectGame::OnRender(Graphics2D& graphics)
    {
        if (!m_scene) return;
        m_scene->Render(graphics);
        m_scene->RenderGUI(graphics);
    }

    void ProjectGame::OnRender(Graphics3D& graphics)
    {
        if (!m_scene) return;
        const bool hasCamera = std::any_of(m_scene->GetEntities().begin(), m_scene->GetEntities().end(),
            [&](const SceneEntity& entity) { return entity.Camera && m_scene->IsActiveInHierarchy(entity.Id); });
        if (hasCamera) m_scene->Render(graphics);
    }

    void ProjectGame::OnStop()
    {
        if (m_scene) m_scene->OnUnload();
        m_scene.reset();
        ActiveScene = nullptr;
        Audio::StopAll();
    }

    namespace
    {
        std::string FindProjectFile(int argc, char** argv)
        {
            std::vector<fs::path> roots;
            std::error_code ec;
            if (argc > 0 && argv && argv[0])
            {
                const fs::path executable = fs::absolute(argv[0], ec);
                if (!ec) roots.push_back(executable.parent_path());
            }
            roots.push_back(fs::current_path(ec));
            for (const fs::path& root : std::vector<fs::path>(roots))
            {
                fs::path current = root;
                for (int depth = 0; depth < 6 && !current.empty(); ++depth)
                {
                    const fs::path candidate = current / "jevaing.project";
                    if (fs::is_regular_file(candidate, ec)) return candidate.string();
                    if (!current.has_parent_path() || current.parent_path() == current) break;
                    current = current.parent_path();
                }
            }
            return {};
        }

        bool ReadProjectConfig(const std::string& projectFile, ProjectConfig& out)
        {
            std::string error;
            return Project::Load(projectFile, out, error);
        }
    }

    int RunProject(int argc, char** argv, GameConfig config)
    {
        const std::string projectFile = FindProjectFile(argc, argv);
        if (!projectFile.empty())
        {
            std::error_code ec;
            fs::current_path(fs::path(projectFile).parent_path(), ec);
            ProjectConfig project;
            if (ReadProjectConfig(projectFile, project))
            {
                // Only fill in values the caller left at GameConfig's
                // defaults; an explicit Game.cpp GameConfig always wins.
                const GameConfig defaults;
                if (config.Title.empty() || config.Title == defaults.Title)
                {
                    const std::string name = project.GetEffectiveProductName();
                    if (!name.empty()) config.Title = name;
                }
                if (config.Width == defaults.Width) config.Width = project.DefaultWidth;
                if (config.Height == defaults.Height) config.Height = project.DefaultHeight;
                if (config.Fullscreen == defaults.Fullscreen) config.Fullscreen = project.Fullscreen;
                if (config.Resizable == defaults.Resizable) config.Resizable = project.Resizable;
                if (config.IconPath.empty() && !project.IconPath.empty())
                {
                    std::string resolved, iconError;
                    if (Project::ResolvePathChecked(project, project.IconPath, resolved, iconError))
                        config.IconPath = resolved;
                }
            }
        }
        config.QuitOnEscape = false;
        ProjectGame game(projectFile);
        const int result = Run(game, config, argc, argv);
        return game.Failed() ? 2 : result;
    }
}
