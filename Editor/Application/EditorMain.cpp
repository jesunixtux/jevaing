#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Windows.h>
#include <d3d11.h>
#include <tchar.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <lunasvg.h>

#include <Jevaing/Jevaing.h>

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "misc/cpp/imgui_stdlib.h"
#include "../../Engine/Build/BuildSystem.h"
#include "../../Engine/Core/Logger.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd,
    UINT msg,
    WPARAM wParam,
    LPARAM lParam
);

namespace
{
    struct ConsoleEntry
    {
        Jevaing::Internal::LogLevel Level = Jevaing::Internal::LogLevel::Info;
        std::string Message;
    };

    struct EditorState
    {
        bool HasProject = false;
        bool Playing = false;
        bool PlayingExternal = false;
        HANDLE GameProcess = nullptr;
        HWND GameWindow = nullptr;
        bool GameEmbedded = false;
        bool EmbedAttempted = false;
        float GameAspect = 16.0f / 9.0f;
        LONG_PTR GameOriginalStyle = 0;
        LONG_PTR GameOriginalExStyle = 0;
        std::string GameExecutablePath;
        std::string PlayMessage;
        std::future<Jevaing::Internal::BuildResult> PlayBuildFuture;
        std::string PlayBuildProject;
        std::filesystem::path PlayBuildScene;
        bool PlayBuildPending = false;
        bool PlayBuildCanceled = false;
        bool Paused = false;
        bool StepRequested = false;
        bool DirtyScene = false;
        bool ShowInfo = true;
        bool ShowProjectBrowser = true;
        bool ShowHierarchy = true;
        bool ShowScene = true;
        bool ShowGame = true;
        bool ShowInspector = true;
        bool ShowProject = true;
        bool ShowConsole = true;
        bool ShowBuildSettings = true;
        bool RequestUnsavedPopup = false;
        std::string NewProjectName = "MyGame";
        std::string NewProjectLocation;
        std::string OpenProjectPath;
        std::vector<std::string> RecentProjects;
        std::string HubMessage;
        std::string CurrentScenePath;
        std::string PendingPath;
        std::string ProjectSelectedDirectory;
        std::string ProjectSelectedAsset;
        std::string ProjectDragCandidate;
        ImVec2 ProjectDragOrigin{};
        std::string ProjectSearch;
        float ProjectTileSize = 86.0f;
        std::string NewAssetName = "NewScript.cpp";
        std::string NewAssetDirectory;
        std::string NewAssetError;
        int NewAssetKind = 0;
        bool OpenNewAssetDialog = false;
        Jevaing::ProjectConfig Project;
        Jevaing::Scene EditScene{"Untitled"};
        Jevaing::Scene PlayScene{"Play"};
        Jevaing::EntityId SelectedEntity = Jevaing::InvalidEntityId;
        Jevaing::Vec3 SceneViewPosition = {};
        float SceneViewZoom = 1.0f;
        float SceneViewYaw = Jevaing::Pi * 0.25f;
        float SceneViewPitch = Jevaing::Pi * 0.14f;
        bool SceneViewPerspective = true;
        int SceneTool = 1;
        bool SceneToolLocal = false;
        int TransformGizmoAxis = 0;
        Jevaing::EntityId TransformDragEntity = Jevaing::InvalidEntityId;
        Jevaing::Transform TransformDragStart = {};
        ImVec2 TransformDragMouse = {};
        bool TransformDragChanged = false;
        Jevaing::Internal::BuildSettings BuildSettings;
        std::vector<ConsoleEntry> Console;
        bool ShowInfoLogs = true;
        bool ShowWarningLogs = true;
        bool ShowErrorLogs = true;
    };

    enum class PendingEditorAction
    {
        None,
        Exit,
        CloseProject,
        LoadProject,
        LoadScene
    };

    enum class EditorProjectMode
    {
        TwoD,
        ThreeD
    };

    enum class EditorPrimitive
    {
        Cube,
        Sphere,
        Capsule,
        Cylinder,
        Plane,
        Quad,
        Sprite2D,
        Circle2D,
        Canvas,
        UIImage,
        UIButton,
        UIText
    };

    ID3D11Device* g_device = nullptr;
    ID3D11DeviceContext* g_context = nullptr;
    IDXGISwapChain* g_swapChain = nullptr;
    ID3D11RenderTargetView* g_renderTargetView = nullptr;
    HWND g_hwnd = nullptr;
    struct EditorTextureView
    {
        std::shared_ptr<const Jevaing::Texture2D> Texture;
        ID3D11ShaderResourceView* View = nullptr;
    };
    std::unordered_map<const Jevaing::Texture2D*, EditorTextureView> g_textureViews;
    std::unordered_map<std::string, std::shared_ptr<const Jevaing::Texture2D>> g_svgIcons;
    ID3D11ShaderResourceView* GetEditorTextureView(
        const std::shared_ptr<const Jevaing::Texture2D>& texture);
    EditorState g_editor;
    PendingEditorAction g_pendingAction = PendingEditorAction::None;
    EditorProjectMode g_projectMode = EditorProjectMode::ThreeD;

    void ClearEditorTextureViews()
    {
        for (auto& [_, cached] : g_textureViews)
        {
            if (cached.View) cached.View->Release();
        }
        g_textureViews.clear();
        g_svgIcons.clear();
    }

    std::filesystem::path EditorIconPath(const char* name)
    {
        wchar_t buffer[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
        if (length == 0 || length >= MAX_PATH) return {};
        return std::filesystem::path(buffer).parent_path() / "icons" / name;
    }

    ID3D11ShaderResourceView* GetEditorSvgIcon(const std::filesystem::path& path)
    {
        const std::string key = path.string();
        auto cached = g_svgIcons.find(key);
        if (cached != g_svgIcons.end()) return GetEditorTextureView(cached->second);
        auto document = lunasvg::Document::loadFromFile(key);
        if (!document) return nullptr;
        auto bitmap = document->renderToBitmap(128, 128);
        if (bitmap.isNull()) return nullptr;
        bitmap.convertToRGBA();
        auto texture = std::make_shared<Jevaing::Texture2D>();
        texture->SourcePath = key;
        texture->Width = bitmap.width();
        texture->Height = bitmap.height();
        texture->Channels = 4;
        texture->Format = Jevaing::PixelFormat::Rgba8;
        texture->Pixels.resize(static_cast<size_t>(texture->Width * texture->Height * 4));
        for (int row = 0; row < texture->Height; ++row)
            std::memcpy(texture->Pixels.data() + static_cast<size_t>(row * texture->Width * 4),
                bitmap.data() + static_cast<size_t>(row * bitmap.stride()),
                static_cast<size_t>(texture->Width * 4));
        g_svgIcons.emplace(key, texture);
        return GetEditorTextureView(texture);
    }

    ID3D11ShaderResourceView* GetEditorTextureView(
        const std::shared_ptr<const Jevaing::Texture2D>& texture)
    {
        if (!g_device || !texture || texture->Empty() ||
            texture->Format != Jevaing::PixelFormat::Rgba8)
            return nullptr;

        auto cached = g_textureViews.find(texture.get());
        if (cached != g_textureViews.end()) return cached->second.View;

        D3D11_TEXTURE2D_DESC textureDesc{};
        textureDesc.Width = static_cast<UINT>(texture->Width);
        textureDesc.Height = static_cast<UINT>(texture->Height);
        textureDesc.MipLevels = 1;
        textureDesc.ArraySize = 1;
        textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        textureDesc.SampleDesc.Count = 1;
        textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
        textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA initialData{};
        initialData.pSysMem = texture->Pixels.data();
        initialData.SysMemPitch = static_cast<UINT>(texture->Width * 4);

        ID3D11Texture2D* nativeTexture = nullptr;
        if (FAILED(g_device->CreateTexture2D(&textureDesc, &initialData, &nativeTexture)) ||
            !nativeTexture)
            return nullptr;

        ID3D11ShaderResourceView* view = nullptr;
        const HRESULT result = g_device->CreateShaderResourceView(nativeTexture, nullptr, &view);
        nativeTexture->Release();
        if (FAILED(result) || !view) return nullptr;

        g_textureViews.emplace(texture.get(), EditorTextureView{ texture, view });
        return view;
    }

    ImU32 PackColor(const Jevaing::Color& color)
    {
        auto byte = [](float value) {
            return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
        };
        return IM_COL32(byte(color.R), byte(color.G), byte(color.B), byte(color.A));
    }

    void ApplyEditorTheme()
    {
        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 0.0f;
        style.ChildRounding = 0.0f;
        style.FrameRounding = 2.0f;
        style.TabRounding = 2.0f;
        style.GrabRounding = 2.0f;
        style.WindowBorderSize = 0.0f;
        style.ChildBorderSize = 0.0f;
        style.FrameBorderSize = 1.0f;
        style.ItemSpacing = ImVec2(7.0f, 5.0f);
        style.FramePadding = ImVec2(7.0f, 4.0f);
        style.WindowPadding = ImVec2(8.0f, 7.0f);
        const ImVec4 panel(0.18f, 0.19f, 0.20f, 1.0f);
        const ImVec4 bar(0.14f, 0.15f, 0.16f, 1.0f);
        const ImVec4 control(0.24f, 0.25f, 0.27f, 1.0f);
        const ImVec4 hover(0.30f, 0.33f, 0.36f, 1.0f);
        const ImVec4 accent(0.24f, 0.47f, 0.69f, 1.0f);
        ImVec4* colors = style.Colors;
        colors[ImGuiCol_WindowBg] = panel;
        colors[ImGuiCol_ChildBg] = panel;
        colors[ImGuiCol_PopupBg] = ImVec4(.20f,.21f,.23f,1);
        colors[ImGuiCol_MenuBarBg] = bar;
        colors[ImGuiCol_TitleBg] = bar;
        colors[ImGuiCol_TitleBgActive] = bar;
        colors[ImGuiCol_Tab] = bar;
        colors[ImGuiCol_TabHovered] = hover;
        colors[ImGuiCol_TabActive] = panel;
        colors[ImGuiCol_FrameBg] = control;
        colors[ImGuiCol_FrameBgHovered] = hover;
        colors[ImGuiCol_FrameBgActive] = accent;
        colors[ImGuiCol_Button] = control;
        colors[ImGuiCol_ButtonHovered] = hover;
        colors[ImGuiCol_ButtonActive] = accent;
        colors[ImGuiCol_Header] = control;
        colors[ImGuiCol_HeaderHovered] = hover;
        colors[ImGuiCol_HeaderActive] = accent;
        colors[ImGuiCol_CheckMark] = accent;
        colors[ImGuiCol_SliderGrab] = accent;
        colors[ImGuiCol_DockingPreview] = accent;
        colors[ImGuiCol_Separator] = ImVec4(.11f,.12f,.13f,1);
        colors[ImGuiCol_Text] = ImVec4(.85f,.87f,.89f,1);
        colors[ImGuiCol_TextDisabled] = ImVec4(.58f,.61f,.64f,1);
    }

    void RequestPendingAction(PendingEditorAction action, const std::string& path = {});
    void StopPlayMode();
    std::string LowerName(const std::string& value);

    void MarkSceneChanged()
    {
        if (!g_editor.Playing || g_editor.PlayingExternal)
        {
            g_editor.DirtyScene = true;
        }
    }

    void AddConsoleLog(
        Jevaing::Internal::LogLevel level,
        const std::string& message
    )
    {
        g_editor.Console.push_back({ level, message });

        if (g_editor.Console.size() > 500)
        {
            g_editor.Console.erase(g_editor.Console.begin());
        }
    }

    void CreateRenderTarget()
    {
        ID3D11Texture2D* backBuffer = nullptr;
        g_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
        if (backBuffer)
        {
            g_device->CreateRenderTargetView(backBuffer, nullptr, &g_renderTargetView);
            backBuffer->Release();
        }
    }

    void CleanupRenderTarget()
    {
        if (g_renderTargetView)
        {
            g_renderTargetView->Release();
            g_renderTargetView = nullptr;
        }
    }

    bool CreateDeviceD3D(HWND hwnd)
    {
        DXGI_SWAP_CHAIN_DESC desc = {};
        desc.BufferCount = 2;
        desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BufferDesc.RefreshRate.Numerator = 60;
        desc.BufferDesc.RefreshRate.Denominator = 1;
        desc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.OutputWindow = hwnd;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Windowed = TRUE;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        const D3D_FEATURE_LEVEL featureLevelArray[2] =
        {
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_0
        };
        D3D_FEATURE_LEVEL featureLevel;

        const HRESULT result =
            D3D11CreateDeviceAndSwapChain(
                nullptr,
                D3D_DRIVER_TYPE_HARDWARE,
                nullptr,
                0,
                featureLevelArray,
                2,
                D3D11_SDK_VERSION,
                &desc,
                &g_swapChain,
                &g_device,
                &featureLevel,
                &g_context
            );

        if (FAILED(result))
        {
            return false;
        }

        CreateRenderTarget();
        return true;
    }

    void CleanupDeviceD3D()
    {
        CleanupRenderTarget();

        if (g_swapChain)
        {
            g_swapChain->Release();
            g_swapChain = nullptr;
        }

        if (g_context)
        {
            g_context->Release();
            g_context = nullptr;
        }

        if (g_device)
        {
            g_device->Release();
            g_device = nullptr;
        }
    }

    LRESULT WINAPI WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (g_editor.PlayingExternal && g_editor.GameEmbedded &&
            IsWindow(g_editor.GameWindow) &&
            (msg == WM_KEYDOWN || msg == WM_KEYUP))
        {
            PostMessageW(g_editor.GameWindow, msg, wParam, lParam);
        }
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
        {
            return true;
        }

        switch (msg)
        {
            case WM_SIZE:
                if (g_device && wParam != SIZE_MINIMIZED)
                {
                    CleanupRenderTarget();
                    g_swapChain->ResizeBuffers(
                        0,
                        static_cast<UINT>(LOWORD(lParam)),
                        static_cast<UINT>(HIWORD(lParam)),
                        DXGI_FORMAT_UNKNOWN,
                        0
                    );
                    CreateRenderTarget();
                }
                return 0;

            case WM_SYSCOMMAND:
                if ((wParam & 0xfff0) == SC_KEYMENU)
                {
                    return 0;
                }
                break;

            case WM_DESTROY:
                g_hwnd = nullptr;
                PostQuitMessage(0);
                return 0;

            case WM_CLOSE:
                RequestPendingAction(PendingEditorAction::Exit);
                return 0;
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    std::string ToRelativeScenePath(const std::filesystem::path& path)
    {
        if (!g_editor.HasProject)
        {
            return path.string();
        }

        std::error_code ec;
        const std::filesystem::path relative =
            std::filesystem::relative(
                path,
                g_editor.Project.ProjectDirectory,
                ec
            );

        return ec ? path.string() : relative.string();
    }

    EditorProjectMode DetectProjectMode(const Jevaing::Scene& scene,
        const std::string& projectName)
    {
        int twoD = 0;
        int threeD = 0;
        for (const auto& entity : scene.GetEntities())
        {
            if (entity.SpriteRenderer2D || entity.RigidBody2D ||
                entity.BoxCollider2D || entity.CircleCollider2D) ++twoD;
            if (entity.MeshRenderer || entity.RigidBody3D ||
                entity.BoxCollider3D || entity.SphereCollider3D ||
                entity.CapsuleCollider3D) ++threeD;
        }
        if (twoD == 0 && threeD == 0)
        {
            if (projectName.find("2D") != std::string::npos ||
                projectName.find("2d") != std::string::npos)
                return EditorProjectMode::TwoD;
        }
        return twoD > threeD ? EditorProjectMode::TwoD : EditorProjectMode::ThreeD;
    }

    std::filesystem::path RecentProjectsFile()
    {
        const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
        if (length > 1)
        {
            std::wstring value(length, L'\0');
            if (GetEnvironmentVariableW(L"LOCALAPPDATA", value.data(), length))
            {
                value.resize(length - 1);
                return std::filesystem::path(value) / "Jevaing" / "recent-projects.txt";
            }
        }
        return std::filesystem::temp_directory_path() / "Jevaing" / "recent-projects.txt";
    }

    void SaveRecentProjects()
    {
        const auto path = RecentProjectsFile();
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return;
        std::ofstream file(path, std::ios::trunc);
        for (const auto& project : g_editor.RecentProjects)
            file << project << '\n';
    }

    void LoadRecentProjects()
    {
        std::ifstream file(RecentProjectsFile());
        std::string path;
        while (std::getline(file, path) && g_editor.RecentProjects.size() < 10)
            if (!path.empty() && std::find(g_editor.RecentProjects.begin(),
                g_editor.RecentProjects.end(), path) == g_editor.RecentProjects.end())
                g_editor.RecentProjects.push_back(path);
    }

    std::optional<std::filesystem::path> BrowseProjectPath(bool folder,
        const std::filesystem::path& initial)
    {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return std::nullopt;
        IFileOpenDialog* dialog = nullptr;
        std::optional<std::filesystem::path> result;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&dialog))))
        {
            DWORD options = 0;
            dialog->GetOptions(&options);
            dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
            dialog->SetTitle(folder ? L"Choose a project folder" :
                L"Choose jevaing.project");
            if (!folder)
            {
                const COMDLG_FILTERSPEC filter[] = { { L"Jevaing project", L"*.project" } };
                dialog->SetFileTypes(1, filter);
                dialog->SetFileName(L"jevaing.project");
            }
            const auto start = std::filesystem::is_directory(initial) ? initial :
                initial.parent_path();
            if (!start.empty() && std::filesystem::is_directory(start))
            {
                IShellItem* item = nullptr;
                if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr,
                    IID_PPV_ARGS(&item))))
                {
                    dialog->SetFolder(item);
                    item->Release();
                }
            }
            if (SUCCEEDED(dialog->Show(g_hwnd)))
            {
                IShellItem* item = nullptr;
                if (SUCCEEDED(dialog->GetResult(&item)))
                {
                    PWSTR path = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
                    {
                        result = std::filesystem::path(path);
                        CoTaskMemFree(path);
                    }
                    item->Release();
                }
            }
            dialog->Release();
        }
        if (SUCCEEDED(initialized)) CoUninitialize();
        return result;
    }

    bool LoadProject(const std::string& projectPath)
    {
        std::string error;
        Jevaing::ProjectConfig config;

        if (!Jevaing::Project::Load(projectPath, config, error))
        {
            g_editor.HubMessage = error;
            Jevaing::Internal::Logger::Error(error);
            return false;
        }

        Jevaing::Scene scene;
        const std::string scenePath =
            Jevaing::Project::ResolveStartupScenePath(config);

        if (!scene.Load(scenePath, Jevaing::Project::ResolvePath(config, config.AssetRoot), error))
        {
            g_editor.HubMessage = error;
            Jevaing::Internal::Logger::Error(error);
            return false;
        }

        StopPlayMode();
        g_editor.PlayBuildCanceled = true;
        ClearEditorTextureViews();
        g_editor.Project = config;
        g_editor.EditScene = std::move(scene);
        g_projectMode = DetectProjectMode(g_editor.EditScene, config.Name);
        g_editor.CurrentScenePath = scenePath;
        g_editor.HasProject = true;
        g_editor.Playing = false;
        g_editor.PlayingExternal = false;
        g_editor.PlayMessage.clear();
        g_editor.Paused = false;
        g_editor.StepRequested = false;
        g_editor.DirtyScene = false;
        g_editor.SelectedEntity = Jevaing::InvalidEntityId;
        g_editor.ProjectSelectedDirectory =
            (std::filesystem::path(config.ProjectDirectory) / config.AssetRoot).string();
        g_editor.ProjectSelectedAsset.clear();
        g_editor.ProjectSearch.clear();
        g_editor.BuildSettings.StartupScene = config.StartupScene;
        g_editor.BuildSettings.ScenesInBuild = { config.StartupScene };
        g_editor.BuildSettings.TrustProjectBuildScripts = false;
        const std::string recent = std::filesystem::absolute(projectPath).string();
        g_editor.RecentProjects.erase(std::remove(g_editor.RecentProjects.begin(),
            g_editor.RecentProjects.end(), recent), g_editor.RecentProjects.end());
        g_editor.RecentProjects.insert(g_editor.RecentProjects.begin(), recent);
        if (g_editor.RecentProjects.size() > 10) g_editor.RecentProjects.resize(10);
        SaveRecentProjects();
        g_editor.HubMessage.clear();
        Jevaing::Internal::Logger::Info("Opened project: " + config.Name);
        return true;
    }

    void SaveScene()
    {
        if (!g_editor.HasProject || g_editor.CurrentScenePath.empty())
        {
            return;
        }

        std::string error;
        if (!g_editor.EditScene.Save(g_editor.CurrentScenePath, error))
        {
            Jevaing::Internal::Logger::Error(error);
            return;
        }

        g_editor.DirtyScene = false;
        Jevaing::Internal::Logger::Info("Saved scene: " + g_editor.CurrentScenePath);
    }

    bool LoadSceneFile(const std::string& scenePath)
    {
        if (!g_editor.HasProject)
        {
            return false;
        }

        std::error_code pathError;
        const std::filesystem::path sceneRoot = std::filesystem::weakly_canonical(
            Jevaing::Project::ResolvePath(g_editor.Project, g_editor.Project.SceneRoot), pathError);
        const std::filesystem::path selected = std::filesystem::weakly_canonical(scenePath, pathError);
        auto rootPart = sceneRoot.begin(), selectedPart = selected.begin();
        while (rootPart != sceneRoot.end() && selectedPart != selected.end() &&
            *rootPart == *selectedPart) { ++rootPart; ++selectedPart; }
        if (pathError || rootPart != sceneRoot.end() || selected == sceneRoot)
        {
            Jevaing::Internal::Logger::Error("Scene must be inside the project's scene directory.");
            return false;
        }

        std::string error;
        Jevaing::Scene scene;
        const std::string assetRoot =
            Jevaing::Project::ResolvePath(g_editor.Project, g_editor.Project.AssetRoot);

        if (!scene.Load(selected.string(), assetRoot, error))
        {
            Jevaing::Internal::Logger::Error(error);
            return false;
        }

        StopPlayMode();
        g_editor.PlayBuildCanceled = true;
        g_editor.EditScene = std::move(scene);
        g_projectMode = DetectProjectMode(g_editor.EditScene, g_editor.Project.Name);
        g_editor.CurrentScenePath = selected.string();
        g_editor.SelectedEntity = Jevaing::InvalidEntityId;
        g_editor.DirtyScene = false;
        Jevaing::Internal::Logger::Info("Loaded scene: " + scenePath);
        return true;
    }

    void CloseProject()
    {
        StopPlayMode();
        g_editor.PlayBuildCanceled = true;
        ClearEditorTextureViews();
        g_editor.HasProject = false;
        g_editor.DirtyScene = false;
        g_editor.CurrentScenePath.clear();
        g_editor.PendingPath.clear();
        g_editor.ProjectSelectedDirectory.clear();
        g_editor.ProjectSelectedAsset.clear();
        g_editor.ProjectSearch.clear();
        g_editor.Project = Jevaing::ProjectConfig{};
        g_editor.PlayMessage.clear();
        g_editor.EditScene = Jevaing::Scene{"Untitled"};
        g_editor.PlayScene = Jevaing::Scene{"Play"};
        g_editor.SelectedEntity = Jevaing::InvalidEntityId;
        g_editor.ShowProjectBrowser = true;
        Jevaing::Internal::Logger::Info("Closed project.");
    }

    std::string EnsureExampleTextureInProject()
    {
        if (!g_editor.HasProject)
        {
            return {};
        }

        const std::filesystem::path source =
            std::filesystem::current_path() / "geometry" / "texture" / "base.png";
        const std::filesystem::path textures =
            std::filesystem::path(g_editor.Project.ProjectDirectory) /
            g_editor.Project.AssetRoot /
            "Textures";
        const std::filesystem::path destination = textures / "base.png";

        if (std::filesystem::exists(source) && !std::filesystem::exists(destination))
        {
            std::filesystem::create_directories(textures);
            std::filesystem::copy_file(
                source,
                destination,
                std::filesystem::copy_options::overwrite_existing
            );
        }

        return (std::filesystem::path("Textures") / "base.png").string();
    }

    std::shared_ptr<const Jevaing::Texture2D> LoadProjectTexture(
        const std::string& relativePath)
    {
        if (!g_editor.HasProject || relativePath.empty()) return {};
        const std::filesystem::path root =
            std::filesystem::path(g_editor.Project.ProjectDirectory) /
            g_editor.Project.AssetRoot;
        std::string error;
        auto texture = Jevaing::Assets::LoadTexture2D((root / relativePath).string(), &error);
        if (!texture && !error.empty())
            Jevaing::Internal::Logger::Warning(error);
        return texture;
    }

    Jevaing::Scene& EditableScene()
    {
        return g_editor.Playing && !g_editor.PlayingExternal
            ? g_editor.PlayScene : g_editor.EditScene;
    }

    Jevaing::SceneEntity* CreatePrimitive(EditorPrimitive primitive)
    {
        if (!g_editor.HasProject)
        {
            return nullptr;
        }

        Jevaing::Scene& scene = EditableScene();
        const char* name = "Entity";
        switch (primitive)
        {
            case EditorPrimitive::Cube: name = "Cube"; break;
            case EditorPrimitive::Sphere: name = "Sphere"; break;
            case EditorPrimitive::Capsule: name = "Capsule"; break;
            case EditorPrimitive::Cylinder: name = "Cylinder"; break;
            case EditorPrimitive::Plane: name = "Plane"; break;
            case EditorPrimitive::Quad: name = "Quad"; break;
            case EditorPrimitive::Sprite2D: name = "Sprite"; break;
            case EditorPrimitive::Circle2D: name = "Circle"; break;
            case EditorPrimitive::Canvas: name = "Canvas"; break;
            case EditorPrimitive::UIImage: name = "Image"; break;
            case EditorPrimitive::UIButton: name = "Button"; break;
            case EditorPrimitive::UIText: name = "Text"; break;
        }

        Jevaing::SceneEntity* entity = scene.FindEntity(scene.CreateEntity(name));
        if (!entity)
        {
            return nullptr;
        }

        entity->Transform.LocalTransform.Position = {};
        entity->Transform.LocalTransform.Scale = { 1.0f, 1.0f, 1.0f };

        switch (primitive)
        {
            case EditorPrimitive::Cube:
                entity->MeshRenderer = Jevaing::MeshRendererComponent{};
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColor = { 0.25f, 0.62f, 1.0f, 1.0f };
                entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                break;

            case EditorPrimitive::Sphere:
                entity->MeshRenderer = Jevaing::MeshRendererComponent{};
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColor = { 0.36f, 0.78f, 1.0f, 1.0f };
                entity->SphereCollider3D = Jevaing::SphereCollider3DComponent{};
                break;

            case EditorPrimitive::Capsule:
                entity->MeshRenderer = Jevaing::MeshRendererComponent{};
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColor = { 0.82f, 0.68f, 1.0f, 1.0f };
                entity->CapsuleCollider3D = Jevaing::CapsuleCollider3DComponent{};
                break;

            case EditorPrimitive::Cylinder:
                entity->MeshRenderer = Jevaing::MeshRendererComponent{};
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColor = { 1.0f, 0.68f, 0.32f, 1.0f };
                entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                break;

            case EditorPrimitive::Plane:
                entity->Transform.LocalTransform.Scale = { 6.0f, 0.08f, 6.0f };
                entity->MeshRenderer = Jevaing::MeshRendererComponent{};
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColor = { 0.42f, 0.54f, 0.44f, 1.0f };
                entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                entity->BoxCollider3D->Size = { 6.0f, 0.08f, 6.0f };
                break;

            case EditorPrimitive::Quad:
                entity->MeshRenderer = Jevaing::MeshRendererComponent{};
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColor = { 0.95f, 0.95f, 0.78f, 1.0f };
                entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                entity->BoxCollider3D->Size = { 1.0f, 1.0f, 0.08f };
                break;

            case EditorPrimitive::Sprite2D:
                entity->SpriteRenderer2D = Jevaing::SpriteRenderer2DComponent{};
                entity->SpriteRenderer2D->TexturePath = EnsureExampleTextureInProject();
                entity->SpriteRenderer2D->Texture =
                    LoadProjectTexture(entity->SpriteRenderer2D->TexturePath);
                entity->SpriteRenderer2D->Size = { 1.0f, 1.0f };
                entity->BoxCollider2D = Jevaing::BoxCollider2DComponent{};
                break;

            case EditorPrimitive::Circle2D:
                entity->SpriteRenderer2D = Jevaing::SpriteRenderer2DComponent{};
                entity->SpriteRenderer2D->Tint = { 0.35f, 0.82f, 1.0f, 1.0f };
                entity->SpriteRenderer2D->Size = { 1.0f, 1.0f };
                entity->CircleCollider2D = Jevaing::CircleCollider2DComponent{};
                break;

            case EditorPrimitive::Canvas:
                entity->Canvas = Jevaing::CanvasComponent{};
                entity->RectTransform = Jevaing::RectTransformComponent{};
                entity->RectTransform->AnchorMin = { 0.0f, 0.0f };
                entity->RectTransform->AnchorMax = { 1.0f, 1.0f };
                entity->RectTransform->SizeDelta = {};
                break;

            case EditorPrimitive::UIImage:
            case EditorPrimitive::UIButton:
            case EditorPrimitive::UIText:
            {
                Jevaing::SceneEntity* canvas = nullptr;
                for (auto& candidate : scene.GetEntities())
                    if (candidate.Canvas) { canvas = &candidate; break; }
                if (!canvas)
                    canvas = CreatePrimitive(EditorPrimitive::Canvas);
                entity = scene.FindEntity(entity->Id);
                if (!entity) return nullptr;
                entity->RectTransform = Jevaing::RectTransformComponent{};
                if (canvas) scene.SetParent(entity->Id, canvas->Id);
                if (primitive == EditorPrimitive::UIImage || primitive == EditorPrimitive::UIButton)
                {
                    entity->UIImage = Jevaing::UIImageComponent{};
                    entity->UIImage->Color = primitive == EditorPrimitive::UIButton
                        ? Jevaing::Color{ 0.22f, 0.45f, 0.75f, 1.0f }
                        : Jevaing::Color{ 0.85f, 0.85f, 0.88f, 1.0f };
                }
                if (primitive == EditorPrimitive::UIButton)
                {
                    entity->UIButton = Jevaing::UIButtonComponent{};
                    entity->UIText = Jevaing::UITextComponent{};
                    entity->UIText->Text = "Button";
                }
                if (primitive == EditorPrimitive::UIText)
                {
                    entity->UIText = Jevaing::UITextComponent{};
                    entity->RectTransform->SizeDelta = { 240.0f, 50.0f };
                }
                break;
            }
        }

        g_editor.SelectedEntity = entity->Id;
        MarkSceneChanged();
        return entity;
    }

    void ExecutePendingAction()
    {
        const PendingEditorAction action = g_pendingAction;
        const std::string path = g_editor.PendingPath;
        g_pendingAction = PendingEditorAction::None;
        g_editor.PendingPath.clear();

        switch (action)
        {
            case PendingEditorAction::Exit:
                PostQuitMessage(0);
                break;

            case PendingEditorAction::CloseProject:
                CloseProject();
                break;

            case PendingEditorAction::LoadProject:
                LoadProject(path);
                break;

            case PendingEditorAction::LoadScene:
                LoadSceneFile(path);
                break;

            case PendingEditorAction::None:
                break;
        }
    }

    void RequestPendingAction(PendingEditorAction action, const std::string& path)
    {
        if (g_editor.DirtyScene)
        {
            g_pendingAction = action;
            g_editor.PendingPath = path;
            g_editor.RequestUnsavedPopup = true;
            return;
        }

        g_pendingAction = action;
        g_editor.PendingPath = path;
        ExecutePendingAction();
    }

    Jevaing::Scene& ActiveScene()
    {
        return g_editor.Playing && !g_editor.PlayingExternal
            ? g_editor.PlayScene : g_editor.EditScene;
    }

    HWND FindGameWindow()
    {
        if (!g_editor.GameProcess) return nullptr;
        struct Search { DWORD ProcessId; HWND Window = nullptr; } search{
            GetProcessId(g_editor.GameProcess), nullptr };
        EnumWindows([](HWND window, LPARAM data) -> BOOL
        {
            auto& state = *reinterpret_cast<Search*>(data);
            DWORD processId = 0;
            GetWindowThreadProcessId(window, &processId);
            if (processId == state.ProcessId && IsWindowVisible(window) &&
                GetWindow(window, GW_OWNER) == nullptr)
            {
                state.Window = window;
                return FALSE;
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&search));
        return search.Window;
    }

    void TryEmbedGameWindow()
    {
        if (!g_editor.PlayingExternal || g_editor.EmbedAttempted) return;
        HWND window = FindGameWindow();
        if (!window) return;
        g_editor.EmbedAttempted = true;
        g_editor.GameWindow = window;
        g_editor.GameOriginalStyle = GetWindowLongPtrW(window, GWL_STYLE);
        g_editor.GameOriginalExStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
        RECT client{};
        if (GetClientRect(window, &client) && client.bottom > client.top)
            g_editor.GameAspect = static_cast<float>(client.right - client.left) /
                static_cast<float>(client.bottom - client.top);
        const LONG_PTR childStyle =
            (g_editor.GameOriginalStyle & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW | WS_POPUP)) |
            WS_CHILD | WS_VISIBLE;
        SetWindowLongPtrW(window, GWL_STYLE, childStyle);
        SetParent(window, g_hwnd);
        if (GetParent(window) != g_hwnd)
        {
            SetWindowLongPtrW(window, GWL_STYLE, g_editor.GameOriginalStyle);
            g_editor.GameWindow = nullptr;
            Jevaing::Internal::Logger::Warning("Windows could not embed the game. It remains in a separate window.");
            return;
        }
        SetWindowPos(window, HWND_TOP, 0, 0, 1, 1,
            SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_HIDEWINDOW);
        g_editor.GameEmbedded = true;
        Jevaing::Internal::Logger::Info("Game embedded in the Game panel.");
    }

    void PositionEmbeddedGame(const ImVec2& frameMin, const ImVec2& frameMax)
    {
        TryEmbedGameWindow();
        if (!g_editor.GameEmbedded || !IsWindow(g_editor.GameWindow)) return;
        POINT position = {
            static_cast<LONG>(frameMin.x), static_cast<LONG>(frameMin.y) };
        // ImGui coordinates are already relative to this editor viewport.
        const int width = std::max(1, static_cast<int>(frameMax.x - frameMin.x));
        const int height = std::max(1, static_cast<int>(frameMax.y - frameMin.y));
        RECT current{};
        GetWindowRect(g_editor.GameWindow, &current);
        MapWindowPoints(HWND_DESKTOP, g_hwnd,
            reinterpret_cast<POINT*>(&current), 2);
        const bool hidden = !IsWindowVisible(g_editor.GameWindow);
        if (hidden || std::abs(current.left - position.x) > 1 ||
            std::abs(current.top - position.y) > 1 ||
            std::abs(current.right - current.left - width) > 1 ||
            std::abs(current.bottom - current.top - height) > 1)
        {
            SetWindowPos(g_editor.GameWindow, HWND_TOP, position.x, position.y,
                width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }

    void StartPlayMode()
    {
        if (!g_editor.HasProject || g_editor.Playing || g_editor.PlayBuildPending) return;
        Jevaing::Internal::BuildSettings playSettings = g_editor.BuildSettings;
        playSettings.Target = Jevaing::Internal::BuildTarget::WindowsDesktopX64;
        playSettings.OutputDirectory = (std::filesystem::path("Builds") /
            (".jevaing-play-" + std::to_string(GetCurrentProcessId()))).string();
        // Pressing Play explicitly requests a build of this project's C++ code.
        playSettings.TrustProjectBuildScripts = true;
        std::error_code pathError;
        const std::filesystem::path sceneRelative = std::filesystem::relative(
            g_editor.CurrentScenePath, g_editor.Project.ProjectDirectory, pathError);
        if (pathError || sceneRelative.empty() || *sceneRelative.begin() == "..")
        {
            g_editor.PlayMessage = "Save the scene inside this project before pressing Play.";
            Jevaing::Internal::Logger::Error(g_editor.PlayMessage);
            return;
        }
        playSettings.StartupScene = sceneRelative.generic_string();
        if (std::find(playSettings.ScenesInBuild.begin(), playSettings.ScenesInBuild.end(),
                playSettings.StartupScene) == playSettings.ScenesInBuild.end())
            playSettings.ScenesInBuild.push_back(playSettings.StartupScene);

        Jevaing::Internal::Logger::Info("Compiling current C++ code for Play...");
        g_editor.PlayBuildProject = g_editor.Project.ProjectDirectory;
        g_editor.PlayBuildScene = sceneRelative;
        g_editor.PlayBuildCanceled = false;
        g_editor.PlayBuildPending = true;
        g_editor.PlayMessage = "Compiling C++ code for Play...";
        g_editor.ShowGame = true;
        const Jevaing::ProjectConfig project = g_editor.Project;
        g_editor.PlayBuildFuture = std::async(std::launch::async,
            [project, playSettings]()
            {
                return Jevaing::Internal::BuildWindowsDesktop(project, playSettings, false);
            });
    }

    void FinishPlayBuild()
    {
        if (!g_editor.PlayBuildPending ||
            g_editor.PlayBuildFuture.wait_for(std::chrono::seconds(0)) !=
                std::future_status::ready) return;
        Jevaing::Internal::BuildResult result;
        try
        {
            result = g_editor.PlayBuildFuture.get();
        }
        catch (const std::exception& exception)
        {
            result.Message = std::string("Play compilation failed: ") + exception.what();
        }
        g_editor.PlayBuildPending = false;
        if (g_editor.PlayBuildCanceled || !g_editor.HasProject ||
            g_editor.PlayBuildProject != g_editor.Project.ProjectDirectory) return;
        if (!result.Success)
        {
            g_editor.PlayMessage = result.Message;
            Jevaing::Internal::Logger::Error(g_editor.PlayMessage);
            g_editor.ShowGame = true;
            return;
        }
        const std::filesystem::path executable(result.OutputPath);
        const std::filesystem::path previewScene =
            executable.parent_path() / g_editor.PlayBuildScene;
        std::string sceneError;
        if (!g_editor.EditScene.Save(previewScene.string(), sceneError))
        {
            g_editor.PlayMessage = "Could not stage the current scene for Play: " + sceneError;
            Jevaing::Internal::Logger::Error(g_editor.PlayMessage);
            return;
        }

        const std::wstring file = executable.wstring();
        std::wstring command = L"\"" + file + L"\"";
        const std::wstring directory = executable.parent_path().wstring();
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(file.c_str(), command.data(), nullptr, nullptr, FALSE,
            0, nullptr, directory.c_str(), &startup, &process))
        {
            g_editor.PlayMessage = "Could not launch the compiled game (Windows error " +
                std::to_string(GetLastError()) + ").";
            Jevaing::Internal::Logger::Error(g_editor.PlayMessage);
            return;
        }
        CloseHandle(process.hThread);
        g_editor.GameProcess = process.hProcess;
        g_editor.GameWindow = nullptr;
        g_editor.GameEmbedded = false;
        g_editor.EmbedAttempted = false;
        g_editor.GameAspect = 16.0f / 9.0f;
        g_editor.GameExecutablePath = executable.string();
        g_editor.Playing = true;
        g_editor.PlayingExternal = true;
        g_editor.PlayMessage.clear();
        g_editor.Paused = false;
        g_editor.StepRequested = false;
        g_editor.ShowGame = true;
        ImGui::SetWindowFocus("Game");
        Jevaing::Internal::Logger::Info("Running game: " + g_editor.GameExecutablePath);
    }

    void StartSceneSimulation()
    {
        if (!g_editor.HasProject || g_editor.Playing)
        {
            return;
        }

        std::string error;
        const std::filesystem::path snapshot = std::filesystem::temp_directory_path() /
            ("jevaing-editor-playmode-" + std::to_string(GetCurrentProcessId()) + "-" +
             std::to_string(GetTickCount64()) + ".scene");

        if (!g_editor.EditScene.Save(snapshot.string(), error))
        {
            Jevaing::Internal::Logger::Error(error);
            return;
        }

        Jevaing::Scene playScene;

        if (!playScene.Load(
            snapshot.string(),
            Jevaing::Project::ResolvePath(g_editor.Project, g_editor.Project.AssetRoot),
            error
        ))
        {
            std::error_code ignored;
            std::filesystem::remove(snapshot, ignored);
            Jevaing::Internal::Logger::Error(error);
            return;
        }

        std::error_code ignored;
        std::filesystem::remove(snapshot, ignored);
        g_editor.PlayScene = std::move(playScene);
        g_editor.Playing = true;
        g_editor.PlayingExternal = false;
        g_editor.PlayMessage.clear();
        g_editor.Paused = false;
        g_editor.StepRequested = false;
        Jevaing::Internal::Logger::Info("Play Mode started.");
    }

    void StopPlayMode()
    {
        if (!g_editor.Playing)
        {
            return;
        }

        if (g_editor.GameProcess)
        {
            if (WaitForSingleObject(g_editor.GameProcess, 0) == WAIT_TIMEOUT)
            {
                if (HWND window = g_editor.GameWindow ? g_editor.GameWindow : FindGameWindow())
                {
                    const DWORD gameThread = GetWindowThreadProcessId(window, nullptr);
                    if (gameThread) PostThreadMessageW(gameThread, WM_QUIT, 0, 0);
                    if (WaitForSingleObject(g_editor.GameProcess, 200) == WAIT_TIMEOUT)
                        PostMessageW(window, WM_CLOSE, 0, 0);
                }
                if (WaitForSingleObject(g_editor.GameProcess, 300) == WAIT_TIMEOUT)
                {
                    if (g_editor.GameEmbedded && IsWindow(g_editor.GameWindow))
                    {
                        SetParent(g_editor.GameWindow, nullptr);
                        SetWindowLongPtrW(g_editor.GameWindow, GWL_STYLE, g_editor.GameOriginalStyle);
                        SetWindowLongPtrW(g_editor.GameWindow, GWL_EXSTYLE, g_editor.GameOriginalExStyle);
                        SetWindowPos(g_editor.GameWindow, HWND_TOP, 0, 0, 0, 0,
                            SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
                    }
                    TerminateProcess(g_editor.GameProcess, 1);
                    WaitForSingleObject(g_editor.GameProcess, 2000);
                    Jevaing::Internal::Logger::Warning("Game was forced to stop after ignoring its close request.");
                }
            }
            CloseHandle(g_editor.GameProcess);
            g_editor.GameProcess = nullptr;
        }
        g_editor.GameWindow = nullptr;
        g_editor.GameEmbedded = false;
        g_editor.EmbedAttempted = false;
        g_editor.GameExecutablePath.clear();
        g_editor.PlayScene = Jevaing::Scene{"Play"};
        g_editor.Playing = false;
        g_editor.PlayingExternal = false;
        g_editor.Paused = false;
        g_editor.StepRequested = false;
        Jevaing::Internal::Logger::Info("Play Mode stopped. Edit Scene restored.");
    }

    void RenderProjectBrowser()
    {
        if (!ImGui::Begin("Project Browser", &g_editor.ShowProjectBrowser, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::End();
            return;
        }
        ImGui::TextUnformatted("JEVAING HUB");
        ImGui::TextDisabled("Create a project or open an existing one.");
        ImGui::SeparatorText("New Project");
        ImGui::InputText("Project Name", &g_editor.NewProjectName);
        ImGui::SetNextItemWidth(-90.0f);
        ImGui::InputText("##NewProjectLocation", &g_editor.NewProjectLocation);
        ImGui::SameLine();
        if (ImGui::Button("Browse...##new"))
            if (auto folder = BrowseProjectPath(true, g_editor.NewProjectLocation))
                g_editor.NewProjectLocation = folder->string();
        ImGui::TextDisabled("Save in: %s", g_editor.NewProjectLocation.c_str());
        int mode = g_projectMode == EditorProjectMode::ThreeD ? 1 : 0;
        if (ImGui::Combo("Template", &mode, "2D\0 3D\0"))
        {
            g_projectMode =
                mode == 0
                    ? EditorProjectMode::TwoD
                    : EditorProjectMode::ThreeD;
        }

        if (ImGui::Button("Create Project"))
        {
            std::string projectFile;
            std::string error;
            if (Jevaing::Internal::CreateProjectFromTemplate(
                g_editor.NewProjectName,
                g_editor.NewProjectLocation.empty()
                    ? std::filesystem::current_path().string()
                    : g_editor.NewProjectLocation,
                projectFile,
                error
            ))
            {
                RequestPendingAction(PendingEditorAction::LoadProject, projectFile);
            }
            else
            {
                g_editor.HubMessage = error;
                Jevaing::Internal::Logger::Error(error);
            }
        }

        ImGui::SeparatorText("Open Project");
        ImGui::SetNextItemWidth(-90.0f);
        ImGui::InputTextWithHint("##OpenProjectPath", "Project folder or jevaing.project",
            &g_editor.OpenProjectPath);
        ImGui::SameLine();
        if (ImGui::Button("Browse...##open"))
            if (auto file = BrowseProjectPath(false, g_editor.OpenProjectPath))
                g_editor.OpenProjectPath = file->string();
        if (ImGui::Button("Choose Folder..."))
            if (auto folder = BrowseProjectPath(true, g_editor.OpenProjectPath))
                g_editor.OpenProjectPath = folder->string();

        ImGui::SameLine();
        if (ImGui::Button("Open Project"))
        {
            std::filesystem::path path(g_editor.OpenProjectPath);
            if (std::filesystem::is_directory(path)) path /= "jevaing.project";
            if (!std::filesystem::is_regular_file(path))
                g_editor.HubMessage = "Choose a folder containing jevaing.project.";
            else
            {
                g_editor.HubMessage.clear();
                RequestPendingAction(PendingEditorAction::LoadProject, path.string());
            }
        }

        if (!g_editor.HubMessage.empty())
            ImGui::TextWrapped("%s", g_editor.HubMessage.c_str());
        ImGui::SeparatorText("Recent Projects");
        if (g_editor.RecentProjects.empty())
            ImGui::TextDisabled("Projects you open will appear here.");
        for (const std::string& recent : g_editor.RecentProjects)
        {
            const std::filesystem::path path(recent);
            const bool exists = std::filesystem::is_regular_file(path);
            ImGui::PushID(recent.c_str());
            ImGui::BeginDisabled(!exists);
            if (ImGui::Selectable(path.parent_path().filename().string().c_str()))
                RequestPendingAction(PendingEditorAction::LoadProject, recent);
            ImGui::EndDisabled();
            ImGui::TextDisabled("%s%s", recent.c_str(), exists ? "" : " (missing)");
            ImGui::PopID();
        }
        ImGui::End();
    }

    bool HierarchyMatches(const Jevaing::SceneEntity& entity,
        const ImGuiTextFilter& filter)
    {
        if (filter.PassFilter(entity.Name.c_str())) return true;
        for (Jevaing::EntityId childId : entity.Children)
        {
            const Jevaing::SceneEntity* child = EditableScene().FindEntity(childId);
            if (child && HierarchyMatches(*child, filter)) return true;
        }
        return false;
    }

    void AttachScriptToEntity(Jevaing::EntityId id, const std::string& source)
    {
        if (!g_editor.HasProject || g_editor.Playing) return;
        const std::filesystem::path root(g_editor.Project.ProjectDirectory);
        std::error_code ec;
        const auto file = std::filesystem::weakly_canonical(source, ec);
        const auto codeRoot = std::filesystem::weakly_canonical(root, ec);
        if (ec || !std::filesystem::is_regular_file(file) ||
            std::filesystem::is_symlink(file) || file.extension() != ".cpp") return;
        const auto relative = file.lexically_relative(codeRoot);
        if (relative.empty() || *relative.begin() == ".." || relative == ".") return;
        Jevaing::SceneEntity* entity = EditableScene().FindEntity(id);
        if (!entity) return;
        const std::string script = relative.generic_string();
        if (std::find(entity->Scripts.begin(), entity->Scripts.end(), script) ==
            entity->Scripts.end())
        {
            entity->Scripts.push_back(script);
            MarkSceneChanged();
            Jevaing::Internal::Logger::Info("Attached " + script + " to " + entity->Name);
        }
    }

    void RenderEntityNode(Jevaing::SceneEntity& entity, const ImGuiTextFilter& filter)
    {
        if (filter.IsActive() && !HierarchyMatches(entity, filter)) return;
        ImGuiTreeNodeFlags flags =
            ImGuiTreeNodeFlags_OpenOnArrow |
            ImGuiTreeNodeFlags_SpanAvailWidth;

        if (entity.Children.empty())
        {
            flags |= ImGuiTreeNodeFlags_Leaf;
        }

        if (g_editor.SelectedEntity == entity.Id)
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        const bool open =
            ImGui::TreeNodeEx(
                reinterpret_cast<void*>(static_cast<intptr_t>(entity.Id)),
                flags,
                "%s",
                entity.Name.c_str()
            );

        if (ImGui::IsItemClicked())
        {
            g_editor.SelectedEntity = entity.Id;
        }
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("JEVAING_CPP_SCRIPT"))
                AttachScriptToEntity(entity.Id,
                    std::string(static_cast<const char*>(payload->Data)));
            ImGui::EndDragDropTarget();
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
            ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
            !g_editor.ProjectDragCandidate.empty())
        {
            const ImVec2 position = ImGui::GetMousePos();
            const float dx = position.x - g_editor.ProjectDragOrigin.x;
            const float dy = position.y - g_editor.ProjectDragOrigin.y;
            if (dx * dx + dy * dy > 256.0f)
                AttachScriptToEntity(entity.Id, g_editor.ProjectDragCandidate);
        }

        if (ImGui::BeginPopupContextItem())
        {
            if (ImGui::MenuItem("Create Empty"))
            {
                Jevaing::Scene& scene = EditableScene();
                Jevaing::EntityId childId = scene.CreateEntity("Entity");
                scene.SetParent(childId, entity.Id);
                if (!g_editor.Playing)
                {
                    MarkSceneChanged();
                }
            }

            if (ImGui::MenuItem("Delete"))
            {
                EditableScene().DestroyEntity(entity.Id);
                g_editor.SelectedEntity = Jevaing::InvalidEntityId;
                if (!g_editor.Playing)
                {
                    MarkSceneChanged();
                }
                ImGui::EndPopup();
                if (open)
                {
                    ImGui::TreePop();
                }
                return;
            }

            ImGui::EndPopup();
        }

        if (open)
        {
            std::vector<Jevaing::EntityId> children = entity.Children;
            for (Jevaing::EntityId childId : children)
            {
                Jevaing::SceneEntity* child = EditableScene().FindEntity(childId);
                if (child)
                {
                    RenderEntityNode(*child, filter);
                }
            }
            ImGui::TreePop();
        }
    }

    void RenderHierarchy()
    {
        if (!ImGui::Begin("Hierarchy", &g_editor.ShowHierarchy))
        {
            ImGui::End();
            return;
        }

        if (ImGui::Button("Create"))
        {
            ImGui::OpenPopup("HierarchyCreatePopup");
        }

        if (ImGui::BeginPopup("HierarchyCreatePopup"))
        {
            if (ImGui::MenuItem("Empty"))
            {
                g_editor.SelectedEntity = EditableScene().CreateEntity("Entity");
                if (!g_editor.Playing)
                {
                    MarkSceneChanged();
                }
            }

            if (ImGui::BeginMenu("3D Object"))
            {
                if (ImGui::MenuItem("Cube")) CreatePrimitive(EditorPrimitive::Cube);
                if (ImGui::MenuItem("Sphere")) CreatePrimitive(EditorPrimitive::Sphere);
                if (ImGui::MenuItem("Capsule")) CreatePrimitive(EditorPrimitive::Capsule);
                if (ImGui::MenuItem("Cylinder")) CreatePrimitive(EditorPrimitive::Cylinder);
                if (ImGui::MenuItem("Plane")) CreatePrimitive(EditorPrimitive::Plane);
                if (ImGui::MenuItem("Quad")) CreatePrimitive(EditorPrimitive::Quad);
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("2D Object"))
            {
                if (ImGui::MenuItem("Sprite")) CreatePrimitive(EditorPrimitive::Sprite2D);
                if (ImGui::MenuItem("Circle")) CreatePrimitive(EditorPrimitive::Circle2D);
                if (ImGui::MenuItem("Quad")) CreatePrimitive(EditorPrimitive::Sprite2D);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("UI"))
            {
                if (ImGui::MenuItem("Canvas")) CreatePrimitive(EditorPrimitive::Canvas);
                if (ImGui::MenuItem("Image")) CreatePrimitive(EditorPrimitive::UIImage);
                if (ImGui::MenuItem("Button")) CreatePrimitive(EditorPrimitive::UIButton);
                if (ImGui::MenuItem("Text")) CreatePrimitive(EditorPrimitive::UIText);
                ImGui::EndMenu();
            }

            ImGui::EndPopup();
        }

        static ImGuiTextFilter filter;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1.0f);
        filter.Draw("Search objects");
        ImGui::Separator();
        if (ImGui::Selectable(g_editor.Project.Name.c_str(),
            g_editor.SelectedEntity == Jevaing::InvalidEntityId))
            g_editor.SelectedEntity = Jevaing::InvalidEntityId;

        for (Jevaing::SceneEntity& entity : EditableScene().GetEntities())
        {
            if (entity.Parent == Jevaing::InvalidEntityId)
            {
                RenderEntityNode(entity, filter);
            }
        }

        ImGui::End();
    }

    void EditVec3(const char* label, Jevaing::Vec3& value)
    {
        float values[3] = { value.X, value.Y, value.Z };
        if (ImGui::DragFloat3(label, values, 0.05f))
        {
            value = { values[0], values[1], values[2] };
            MarkSceneChanged();
        }
    }

    void EditPhysicsMaterial(const char* id, Jevaing::PhysicsMaterial& material)
    {
        ImGui::PushID(id);
        if (ImGui::DragFloat("Friction", &material.Friction, 0.01f, 0.0f, 1.0f))
            MarkSceneChanged();
        if (ImGui::DragFloat("Bounciness", &material.Restitution, 0.01f, 0.0f, 1.0f))
            MarkSceneChanged();
        if (ImGui::DragFloat("Density", &material.Density, 0.05f, 0.01f, 1000.0f))
            MarkSceneChanged();
        ImGui::PopID();
    }

    template <typename Component>
    void RemoveComponentButton(const char* label, std::optional<Component>& component)
    {
        ImGui::SameLine();
        if (ImGui::SmallButton(label))
        {
            component.reset();
            MarkSceneChanged();
        }
    }

    void RenderInspector()
    {
        if (!ImGui::Begin("Inspector", &g_editor.ShowInspector))
        {
            ImGui::End();
            return;
        }
        Jevaing::SceneEntity* entity =
            EditableScene().FindEntity(g_editor.SelectedEntity);

        if (!entity)
        {
            ImGui::TextUnformatted(g_editor.EditScene.GetName().c_str());
            ImGui::SeparatorText("Scene Settings");
            Jevaing::Scene& scene = EditableScene();
            bool hasSkybox = scene.GetSkybox().has_value();
            if (ImGui::Checkbox("Procedural skybox", &hasSkybox))
            {
                if (hasSkybox) scene.SetSkybox(Jevaing::Skybox{});
                else scene.ClearSkybox();
                MarkSceneChanged();
            }
            if (scene.GetSkybox())
            {
                Jevaing::Skybox skybox = *scene.GetSkybox();
                auto editColor = [&](const char* label, Jevaing::Color& color)
                {
                    float rgb[] = { color.R, color.G, color.B };
                    if (ImGui::ColorEdit3(label, rgb))
                    {
                        color.R = rgb[0]; color.G = rgb[1]; color.B = rgb[2];
                        scene.SetSkybox(skybox);
                        MarkSceneChanged();
                    }
                };
                editColor("Zenith", skybox.Zenith);
                editColor("Horizon", skybox.Horizon);
                editColor("Nadir", skybox.Nadir);
            }
            ImGui::End();
            return;
        }

        ImGui::TextDisabled("GameObject  |  ID %llu",
            static_cast<unsigned long long>(entity->Id));
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::InputText("##ObjectName", &entity->Name))
        {
            MarkSceneChanged();
        }
        ImGui::Separator();
        ImGui::SeparatorText("Scripts");
        ImGui::Button("Drop a .cpp here or onto this object in Hierarchy",
            ImVec2(-1.0f, 34.0f));
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("JEVAING_CPP_SCRIPT"))
                AttachScriptToEntity(entity->Id,
                    std::string(static_cast<const char*>(payload->Data)));
            ImGui::EndDragDropTarget();
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
            ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
            !g_editor.ProjectDragCandidate.empty())
        {
            const ImVec2 position = ImGui::GetMousePos();
            const float dx = position.x - g_editor.ProjectDragOrigin.x;
            const float dy = position.y - g_editor.ProjectDragOrigin.y;
            if (dx * dx + dy * dy > 256.0f)
                AttachScriptToEntity(entity->Id, g_editor.ProjectDragCandidate);
        }
        if (std::filesystem::path(g_editor.ProjectSelectedAsset).extension() == ".cpp" &&
            ImGui::Button("Attach selected .cpp"))
            AttachScriptToEntity(entity->Id, g_editor.ProjectSelectedAsset);
        for (size_t index = 0; index < entity->Scripts.size();)
        {
            ImGui::PushID(static_cast<int>(index));
            ImGui::TextUnformatted(entity->Scripts[index].c_str());
            ImGui::SameLine();
            const bool remove = ImGui::SmallButton("Remove");
            ImGui::PopID();
            if (remove)
            {
                entity->Scripts.erase(entity->Scripts.begin() + index);
                MarkSceneChanged();
            }
            else ++index;
        }

        if (!entity->RectTransform &&
            ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            EditVec3("Position", entity->Transform.LocalTransform.Position);
            EditVec3("Rotation", entity->Transform.LocalTransform.Rotation);
            EditVec3("Scale", entity->Transform.LocalTransform.Scale);
        }
        if (entity->RectTransform &&
            ImGui::CollapsingHeader("Rect Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto editVec2 = [](const char* label, Jevaing::Vec2& value)
            {
                float values[] = { value.X, value.Y };
                if (ImGui::DragFloat2(label, values, 1.0f))
                {
                    value = { values[0], values[1] };
                    MarkSceneChanged();
                }
            };
            editVec2("Anchored Position", entity->RectTransform->AnchoredPosition);
            editVec2("Size Delta", entity->RectTransform->SizeDelta);
            editVec2("Anchor Min", entity->RectTransform->AnchorMin);
            editVec2("Anchor Max", entity->RectTransform->AnchorMax);
            editVec2("Pivot", entity->RectTransform->Pivot);
        }

        if (entity->Camera)
        {
            ImGui::SeparatorText("CameraComponent");
            bool primary = entity->Camera->Primary;
            if (ImGui::Checkbox("Primary camera", &primary))
            {
                if (primary)
                    for (auto& other : EditableScene().GetEntities())
                        if (other.Camera) other.Camera->Primary = false;
                entity->Camera->Primary = primary;
                MarkSceneChanged();
            }
            float fovDegrees = entity->Camera->Camera.VerticalFovRadians * 180.0f / Jevaing::Pi;
            if (ImGui::DragFloat("Vertical FOV", &fovDegrees, 0.25f, 20.0f, 120.0f))
            {
                entity->Camera->Camera.VerticalFovRadians = fovDegrees * Jevaing::Pi / 180.0f;
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Near clip", &entity->Camera->Camera.NearPlane,
                0.01f, 0.01f, entity->Camera->Camera.FarPlane - 0.01f)) MarkSceneChanged();
            if (ImGui::DragFloat("Far clip", &entity->Camera->Camera.FarPlane,
                0.5f, entity->Camera->Camera.NearPlane + 0.01f, 10000.0f)) MarkSceneChanged();
            if (ImGui::Button("Align View to Camera"))
            {
                const Jevaing::Transform transform =
                    EditableScene().GetWorldTransform(entity->Id);
                g_editor.SceneViewYaw = transform.Rotation.Y;
                g_editor.SceneViewPitch = -transform.Rotation.X;
                const float yaw = g_editor.SceneViewYaw;
                const float pitch = g_editor.SceneViewPitch;
                g_editor.SceneViewPosition = transform.Position + Jevaing::Vec3{
                    std::sin(yaw) * std::cos(pitch), std::sin(pitch),
                    std::cos(yaw) * std::cos(pitch) } * 8.0f;
            }
            ImGui::SameLine();
            if (ImGui::Button("Align Camera to View") &&
                entity->Parent == Jevaing::InvalidEntityId)
            {
                const float yaw = g_editor.SceneViewYaw;
                const float pitch = g_editor.SceneViewPitch;
                entity->Transform.LocalTransform.Position =
                    g_editor.SceneViewPosition - Jevaing::Vec3{
                        std::sin(yaw) * std::cos(pitch), std::sin(pitch),
                        std::cos(yaw) * std::cos(pitch) } * 8.0f;
                entity->Transform.LocalTransform.Rotation = { -pitch, yaw, 0.0f };
                MarkSceneChanged();
            }
            if (entity->Parent != Jevaing::InvalidEntityId)
                ImGui::TextDisabled("Align Camera to View requires an unparented camera.");
            ImGui::TextDisabled("Game view shows this camera when Primary is enabled.");
            RemoveComponentButton("Remove Camera", entity->Camera);
        }

        if (entity->MeshRenderer)
        {
            ImGui::SeparatorText("MeshRendererComponent");
            if (ImGui::InputText("Model path", &entity->MeshRenderer->ModelPath))
            {
                entity->MeshRenderer->ModelAsset.reset();
                MarkSceneChanged();
            }
            Jevaing::Color& color = entity->MeshRenderer->MaterialOverride.BaseColor;
            float rgb[] = { color.R, color.G, color.B };
            if (ImGui::ColorEdit3("Material color", rgb))
            {
                color.R = rgb[0]; color.G = rgb[1]; color.B = rgb[2];
                entity->MeshRenderer->HasMaterialOverride = true;
                MarkSceneChanged();
            }
            ImGui::InputText("Albedo texture",
                &entity->MeshRenderer->MaterialOverride.BaseColorTexturePath);
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                entity->MeshRenderer->HasMaterialOverride = true;
                entity->MeshRenderer->MaterialOverride.BaseColorTexture = LoadProjectTexture(
                    entity->MeshRenderer->MaterialOverride.BaseColorTexturePath);
                MarkSceneChanged();
            }
            RemoveComponentButton("Remove MeshRenderer", entity->MeshRenderer);
        }

        if (entity->SpriteRenderer2D)
        {
            ImGui::SeparatorText("SpriteRenderer2DComponent");
            ImGui::InputText("Texture path", &entity->SpriteRenderer2D->TexturePath);
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                entity->SpriteRenderer2D->Texture =
                    LoadProjectTexture(entity->SpriteRenderer2D->TexturePath);
                MarkSceneChanged();
            }
            if (!g_editor.ProjectSelectedAsset.empty())
            {
                const std::string selectedExtension =
                    LowerName(std::filesystem::path(g_editor.ProjectSelectedAsset).extension().string());
                if ((selectedExtension == ".png" || selectedExtension == ".jpg" ||
                    selectedExtension == ".jpeg" || selectedExtension == ".bmp") &&
                    ImGui::SmallButton("Use selected texture"))
                {
                    const std::filesystem::path assetRoot =
                        std::filesystem::path(g_editor.Project.ProjectDirectory) /
                        g_editor.Project.AssetRoot;
                    std::error_code ec;
                    const std::filesystem::path relative = std::filesystem::relative(
                        g_editor.ProjectSelectedAsset, assetRoot, ec);
                    if (!ec)
                    {
                        entity->SpriteRenderer2D->TexturePath = relative.string();
                        entity->SpriteRenderer2D->Texture =
                            LoadProjectTexture(entity->SpriteRenderer2D->TexturePath);
                        MarkSceneChanged();
                    }
                }
            }
            float spriteSize[] = { entity->SpriteRenderer2D->Size.X, entity->SpriteRenderer2D->Size.Y };
            if (ImGui::DragFloat2("Sprite size", spriteSize, 0.01f, 0.01f, 100.0f))
            {
                entity->SpriteRenderer2D->Size = { spriteSize[0], spriteSize[1] };
                MarkSceneChanged();
            }
            Jevaing::Color& tint = entity->SpriteRenderer2D->Tint;
            float tintRgb[] = { tint.R, tint.G, tint.B };
            if (ImGui::ColorEdit3("Sprite tint", tintRgb))
            {
                tint.R = tintRgb[0]; tint.G = tintRgb[1]; tint.B = tintRgb[2];
                MarkSceneChanged();
            }
            if (ImGui::DragInt("Layer", &entity->SpriteRenderer2D->Layer)) MarkSceneChanged();
            RemoveComponentButton("Remove SpriteRenderer2D", entity->SpriteRenderer2D);
        }

        if (entity->Canvas)
        {
            ImGui::SeparatorText("Canvas");
            int mode = static_cast<int>(entity->Canvas->RenderMode);
            if (ImGui::Combo("Render Mode", &mode,
                "Screen Space - Overlay\0Screen Space - Camera\0World Space\0"))
            {
                entity->Canvas->RenderMode = static_cast<Jevaing::CanvasRenderMode>(mode);
                MarkSceneChanged();
            }
            float resolution[] = { entity->Canvas->ReferenceResolution.X,
                entity->Canvas->ReferenceResolution.Y };
            if (ImGui::DragFloat2("Reference Resolution", resolution, 1.0f, 1.0f))
            {
                entity->Canvas->ReferenceResolution = { resolution[0], resolution[1] };
                MarkSceneChanged();
            }
            if (ImGui::SliderFloat("Match Width or Height",
                &entity->Canvas->MatchWidthOrHeight, 0.0f, 1.0f)) MarkSceneChanged();
            if (ImGui::Checkbox("Pixel Perfect", &entity->Canvas->PixelPerfect)) MarkSceneChanged();
            if (ImGui::DragInt("Sorting Order", &entity->Canvas->SortingOrder)) MarkSceneChanged();
            RemoveComponentButton("Remove Canvas", entity->Canvas);
        }

        if (entity->UIImage)
        {
            ImGui::SeparatorText("Image");
            ImGui::InputText("Source Image", &entity->UIImage->TexturePath);
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                entity->UIImage->Texture = LoadProjectTexture(entity->UIImage->TexturePath);
                MarkSceneChanged();
            }
            float rgba[] = { entity->UIImage->Color.R, entity->UIImage->Color.G,
                entity->UIImage->Color.B, entity->UIImage->Color.A };
            if (ImGui::ColorEdit4("Color##UIImage", rgba))
            {
                entity->UIImage->Color = { rgba[0], rgba[1], rgba[2], rgba[3] };
                MarkSceneChanged();
            }
            if (ImGui::Checkbox("Preserve Aspect", &entity->UIImage->PreserveAspect)) MarkSceneChanged();
            if (ImGui::Checkbox("Raycast Target##Image", &entity->UIImage->RaycastTarget)) MarkSceneChanged();
            RemoveComponentButton("Remove Image", entity->UIImage);
        }

        if (entity->UIText)
        {
            ImGui::SeparatorText("Text");
            if (ImGui::InputTextMultiline("Text##UIText", &entity->UIText->Text,
                ImVec2(-1.0f, 58.0f))) MarkSceneChanged();
            float rgba[] = { entity->UIText->Color.R, entity->UIText->Color.G,
                entity->UIText->Color.B, entity->UIText->Color.A };
            if (ImGui::ColorEdit4("Color##UIText", rgba))
            {
                entity->UIText->Color = { rgba[0], rgba[1], rgba[2], rgba[3] };
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Font Size", &entity->UIText->FontSize, 1.0f, 4.0f, 200.0f))
                MarkSceneChanged();
            if (ImGui::Checkbox("Raycast Target##Text", &entity->UIText->RaycastTarget)) MarkSceneChanged();
            RemoveComponentButton("Remove Text", entity->UIText);
        }

        if (entity->UIButton)
        {
            ImGui::SeparatorText("Button");
            if (ImGui::Checkbox("Interactable", &entity->UIButton->Interactable)) MarkSceneChanged();
            auto editButtonColor = [&](const char* label, Jevaing::Color& color)
            {
                float rgba[] = { color.R, color.G, color.B, color.A };
                if (ImGui::ColorEdit4(label, rgba))
                {
                    color = { rgba[0], rgba[1], rgba[2], rgba[3] };
                    MarkSceneChanged();
                }
            };
            editButtonColor("Normal", entity->UIButton->NormalColor);
            editButtonColor("Highlighted", entity->UIButton->HighlightedColor);
            editButtonColor("Pressed", entity->UIButton->PressedColor);
            RemoveComponentButton("Remove Button", entity->UIButton);
        }

        if (entity->RigidBody3D)
        {
            ImGui::SeparatorText("RigidBody3DComponent");
            int type = static_cast<int>(entity->RigidBody3D->Type);
            if (ImGui::Combo("Type##rb3d", &type, "Static\0Kinematic\0Dynamic\0"))
            {
                entity->RigidBody3D->Type = static_cast<Jevaing::BodyType>(type);
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Gravity Factor", &entity->RigidBody3D->GravityFactor, 0.05f))
            {
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Linear damping##rb3d", &entity->RigidBody3D->LinearDamping,
                0.01f, 0.0f, 100.0f)) MarkSceneChanged();
            if (ImGui::DragFloat("Angular damping##rb3d", &entity->RigidBody3D->AngularDamping,
                0.01f, 0.0f, 100.0f)) MarkSceneChanged();
            if (ImGui::Checkbox("Enabled##rb3d", &entity->RigidBody3D->Enabled)) MarkSceneChanged();
            RemoveComponentButton("Remove RigidBody3D", entity->RigidBody3D);
        }

        if (entity->BoxCollider3D)
        {
            ImGui::SeparatorText("BoxCollider3DComponent");
            EditVec3("Size##box3d", entity->BoxCollider3D->Size);
            EditVec3("Offset##box3d", entity->BoxCollider3D->Offset);
            if (ImGui::Checkbox("Trigger##box3d", &entity->BoxCollider3D->IsTrigger))
            {
                MarkSceneChanged();
            }
            EditPhysicsMaterial("box3d", entity->BoxCollider3D->Material);
            RemoveComponentButton("Remove BoxCollider3D", entity->BoxCollider3D);
        }

        if (entity->SphereCollider3D)
        {
            ImGui::SeparatorText("SphereCollider3DComponent");
            if (ImGui::DragFloat("Radius##sphere3d", &entity->SphereCollider3D->Radius, 0.05f, 0.01f))
            {
                MarkSceneChanged();
            }
            EditVec3("Offset##sphere3d", entity->SphereCollider3D->Offset);
            EditPhysicsMaterial("sphere3d", entity->SphereCollider3D->Material);
            if (ImGui::Checkbox("Trigger##sphere3d", &entity->SphereCollider3D->IsTrigger))
            {
                MarkSceneChanged();
            }
            RemoveComponentButton("Remove SphereCollider3D", entity->SphereCollider3D);
        }

        if (entity->CapsuleCollider3D)
        {
            ImGui::SeparatorText("CapsuleCollider3DComponent");
            if (ImGui::DragFloat("Radius##capsule3d", &entity->CapsuleCollider3D->Radius, 0.05f, 0.01f))
            {
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Height##capsule3d", &entity->CapsuleCollider3D->Height, 0.05f, 0.01f))
            {
                MarkSceneChanged();
            }
            EditVec3("Offset##capsule3d", entity->CapsuleCollider3D->Offset);
            EditPhysicsMaterial("capsule3d", entity->CapsuleCollider3D->Material);
            if (ImGui::Checkbox("Trigger##capsule3d", &entity->CapsuleCollider3D->IsTrigger))
                MarkSceneChanged();
            RemoveComponentButton("Remove CapsuleCollider3D", entity->CapsuleCollider3D);
        }

        if (entity->RigidBody2D)
        {
            ImGui::SeparatorText("RigidBody2DComponent");
            int type = static_cast<int>(entity->RigidBody2D->Type);
            if (ImGui::Combo("Type##rb2d", &type, "Static\0Kinematic\0Dynamic\0"))
            {
                entity->RigidBody2D->Type = static_cast<Jevaing::BodyType>(type);
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Gravity scale", &entity->RigidBody2D->GravityScale, 0.05f))
                MarkSceneChanged();
            if (ImGui::DragFloat("Linear damping", &entity->RigidBody2D->LinearDamping, 0.05f, 0.0f))
                MarkSceneChanged();
            if (ImGui::DragFloat("Angular damping##rb2d", &entity->RigidBody2D->AngularDamping,
                0.01f, 0.0f, 100.0f)) MarkSceneChanged();
            if (ImGui::Checkbox("Enabled##rb2d", &entity->RigidBody2D->Enabled)) MarkSceneChanged();
            RemoveComponentButton("Remove RigidBody2D", entity->RigidBody2D);
        }

        if (entity->BoxCollider2D)
        {
            ImGui::SeparatorText("BoxCollider2DComponent");
            float size[2] = { entity->BoxCollider2D->Size.X, entity->BoxCollider2D->Size.Y };
            if (ImGui::DragFloat2("Size##box2d", size, 0.05f))
            {
                entity->BoxCollider2D->Size = { size[0], size[1] };
                MarkSceneChanged();
            }
            float offset[2] = { entity->BoxCollider2D->Offset.X, entity->BoxCollider2D->Offset.Y };
            if (ImGui::DragFloat2("Offset##box2d", offset, 0.05f))
            {
                entity->BoxCollider2D->Offset = { offset[0], offset[1] };
                MarkSceneChanged();
            }
            if (ImGui::Checkbox("Trigger##box2d", &entity->BoxCollider2D->IsTrigger))
                MarkSceneChanged();
            EditPhysicsMaterial("box2d", entity->BoxCollider2D->Material);
            RemoveComponentButton("Remove BoxCollider2D", entity->BoxCollider2D);
        }

        if (entity->CircleCollider2D)
        {
            ImGui::SeparatorText("CircleCollider2DComponent");
            if (ImGui::DragFloat("Radius##circle2d", &entity->CircleCollider2D->Radius, 0.05f, 0.01f))
            {
                MarkSceneChanged();
            }
            float offset[2] = { entity->CircleCollider2D->Offset.X, entity->CircleCollider2D->Offset.Y };
            if (ImGui::DragFloat2("Offset##circle2d", offset, 0.05f))
            {
                entity->CircleCollider2D->Offset = { offset[0], offset[1] };
                MarkSceneChanged();
            }
            if (ImGui::Checkbox("Trigger##circle2d", &entity->CircleCollider2D->IsTrigger))
                MarkSceneChanged();
            EditPhysicsMaterial("circle2d", entity->CircleCollider2D->Material);
            RemoveComponentButton("Remove CircleCollider2D", entity->CircleCollider2D);
        }

        if (ImGui::Button("Add Physics 2D")) ImGui::OpenPopup("AddPhysics2DPopup");
        if (ImGui::BeginPopup("AddPhysics2DPopup"))
        {
            if (ImGui::MenuItem("Static box collider (ground)"))
            {
                if (!entity->RigidBody2D) entity->RigidBody2D = Jevaing::RigidBody2DComponent{};
                entity->RigidBody2D->Type = Jevaing::BodyType::Static;
                if (!entity->BoxCollider2D) entity->BoxCollider2D = Jevaing::BoxCollider2DComponent{};
                MarkSceneChanged();
            }
            if (ImGui::MenuItem("Dynamic body + box collider"))
            {
                if (!entity->RigidBody2D) entity->RigidBody2D = Jevaing::RigidBody2DComponent{};
                entity->RigidBody2D->Type = Jevaing::BodyType::Dynamic;
                if (!entity->BoxCollider2D) entity->BoxCollider2D = Jevaing::BoxCollider2DComponent{};
                MarkSceneChanged();
            }
            if (ImGui::MenuItem("Dynamic body + circle collider"))
            {
                if (!entity->RigidBody2D) entity->RigidBody2D = Jevaing::RigidBody2DComponent{};
                entity->RigidBody2D->Type = Jevaing::BodyType::Dynamic;
                if (!entity->CircleCollider2D) entity->CircleCollider2D = Jevaing::CircleCollider2DComponent{};
                MarkSceneChanged();
            }
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Add Physics 3D")) ImGui::OpenPopup("AddPhysics3DPopup");
        if (ImGui::BeginPopup("AddPhysics3DPopup"))
        {
            if (ImGui::MenuItem("Static box collider (ground)"))
            {
                if (!entity->RigidBody3D) entity->RigidBody3D = Jevaing::RigidBody3DComponent{};
                entity->RigidBody3D->Type = Jevaing::BodyType::Static;
                if (!entity->BoxCollider3D) entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                MarkSceneChanged();
            }
            if (ImGui::MenuItem("Dynamic body + box collider"))
            {
                if (!entity->RigidBody3D) entity->RigidBody3D = Jevaing::RigidBody3DComponent{};
                entity->RigidBody3D->Type = Jevaing::BodyType::Dynamic;
                if (!entity->BoxCollider3D) entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                MarkSceneChanged();
            }
            if (ImGui::MenuItem("Dynamic body + sphere collider"))
            {
                if (!entity->RigidBody3D) entity->RigidBody3D = Jevaing::RigidBody3DComponent{};
                entity->RigidBody3D->Type = Jevaing::BodyType::Dynamic;
                if (!entity->SphereCollider3D) entity->SphereCollider3D = Jevaing::SphereCollider3DComponent{};
                MarkSceneChanged();
            }
            if (ImGui::MenuItem("Dynamic body + capsule collider"))
            {
                if (!entity->RigidBody3D) entity->RigidBody3D = Jevaing::RigidBody3DComponent{};
                entity->RigidBody3D->Type = Jevaing::BodyType::Dynamic;
                if (!entity->CapsuleCollider3D) entity->CapsuleCollider3D = Jevaing::CapsuleCollider3DComponent{};
                MarkSceneChanged();
            }
            ImGui::EndPopup();
        }

        if (ImGui::Button("Add Component"))
        {
            ImGui::OpenPopup("AddComponentPopup");
        }

        if (ImGui::BeginPopup("AddComponentPopup"))
        {
            bool componentAdded = false;
            if (ImGui::MenuItem("CameraComponent")) { entity->Camera = Jevaing::CameraComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("MeshRendererComponent")) { entity->MeshRenderer = Jevaing::MeshRendererComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("SpriteRenderer2DComponent")) { entity->SpriteRenderer2D = Jevaing::SpriteRenderer2DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("Canvas")) { entity->Canvas = Jevaing::CanvasComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("Rect Transform")) { entity->RectTransform = Jevaing::RectTransformComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("Image")) { entity->UIImage = Jevaing::UIImageComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("Text")) { entity->UIText = Jevaing::UITextComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("Button")) { entity->UIButton = Jevaing::UIButtonComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("RigidBody2DComponent")) { entity->RigidBody2D = Jevaing::RigidBody2DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("BoxCollider2DComponent")) { entity->BoxCollider2D = Jevaing::BoxCollider2DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("CircleCollider2DComponent")) { entity->CircleCollider2D = Jevaing::CircleCollider2DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("RigidBody3DComponent")) { entity->RigidBody3D = Jevaing::RigidBody3DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("BoxCollider3DComponent")) { entity->BoxCollider3D = Jevaing::BoxCollider3DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("SphereCollider3DComponent")) { entity->SphereCollider3D = Jevaing::SphereCollider3DComponent{}; componentAdded = true; }
            if (ImGui::MenuItem("CapsuleCollider3DComponent")) { entity->CapsuleCollider3D = Jevaing::CapsuleCollider3DComponent{}; componentAdded = true; }
            if (componentAdded)
            {
                MarkSceneChanged();
            }
            ImGui::EndPopup();
        }

        ImGui::End();
    }

    ImVec2 ProjectPoint3D(const Jevaing::Vec3& point, const ImVec2& center,
        float scale, const Jevaing::Vec3& offset);

    const Jevaing::CanvasComponent* CanvasForEntity(const Jevaing::SceneEntity& entity)
    {
        const Jevaing::SceneEntity* current = &entity;
        const Jevaing::Scene& scene = EditableScene();
        for (size_t depth = 0; current && depth <= scene.GetEntities().size(); ++depth)
        {
            if (current->Canvas) return &*current->Canvas;
            current = current->Parent == Jevaing::InvalidEntityId
                ? nullptr : scene.FindEntity(current->Parent);
        }
        return nullptr;
    }

    Jevaing::Vec2 UINormalizedCenter(const Jevaing::SceneEntity& entity)
    {
        const Jevaing::CanvasComponent* canvas = CanvasForEntity(entity);
        if (!canvas || !entity.RectTransform) return {};
        const Jevaing::Vec2 resolution = {
            std::max(1.0f, canvas->ReferenceResolution.X),
            std::max(1.0f, canvas->ReferenceResolution.Y) };
        const auto& rect = *entity.RectTransform;
        return {
            ((rect.AnchorMin.X + rect.AnchorMax.X) * 0.5f - 0.5f) * 2.0f +
                rect.AnchoredPosition.X * 2.0f / resolution.X,
            ((rect.AnchorMin.Y + rect.AnchorMax.Y) * 0.5f - 0.5f) * 2.0f +
                rect.AnchoredPosition.Y * 2.0f / resolution.Y
        };
    }

    ImVec2 EntityScreenPosition(
        const Jevaing::SceneEntity& entity,
        const ImVec2& center,
        float scale,
        const Jevaing::Vec3& offset = {}
    )
    {
        const Jevaing::Vec3& p = entity.Transform.LocalTransform.Position;
        if (entity.RectTransform)
        {
            const Jevaing::Vec2 ui = UINormalizedCenter(entity);
            return { center.x + (ui.X - offset.X) * scale,
                center.y - (ui.Y - offset.Y) * scale };
        }
        if (g_projectMode == EditorProjectMode::ThreeD)
        {
            return ProjectPoint3D(p, center, scale, offset);
        }

        return ImVec2(
            center.x + (p.X - offset.X) * scale,
            center.y - (p.Y - offset.Y) * scale
        );
    }

    ImVec2 EntityScreenSize(const Jevaing::SceneEntity& entity, float scale)
    {
        float width = std::fabs(entity.Transform.LocalTransform.Scale.X);
        float height = std::fabs(entity.Transform.LocalTransform.Scale.Y);
        if (entity.Canvas)
        {
            width = height = 2.0f;
        }
        else if (entity.RectTransform)
        {
            const Jevaing::CanvasComponent* canvas = CanvasForEntity(entity);
            if (canvas)
            {
                const auto& rect = *entity.RectTransform;
                const float resolutionX = std::max(1.0f, canvas->ReferenceResolution.X);
                const float resolutionY = std::max(1.0f, canvas->ReferenceResolution.Y);
                width = std::fabs(rect.SizeDelta.X +
                    (rect.AnchorMax.X - rect.AnchorMin.X) * resolutionX) * 2.0f / resolutionX;
                height = std::fabs(rect.SizeDelta.Y +
                    (rect.AnchorMax.Y - rect.AnchorMin.Y) * resolutionY) * 2.0f / resolutionY;
            }
        }
        else if (entity.SpriteRenderer2D)
        {
            width = std::fabs(entity.SpriteRenderer2D->Size.X);
            height = std::fabs(entity.SpriteRenderer2D->Size.Y);
        }
        else if (g_projectMode == EditorProjectMode::TwoD && entity.BoxCollider2D)
        {
            width = std::fabs(entity.BoxCollider2D->Size.X *
                entity.Transform.LocalTransform.Scale.X);
            height = std::fabs(entity.BoxCollider2D->Size.Y *
                entity.Transform.LocalTransform.Scale.Y);
        }
        else if (g_projectMode == EditorProjectMode::TwoD && entity.CircleCollider2D)
        {
            width = height = entity.CircleCollider2D->Radius * 2.0f *
                std::fabs(entity.Transform.LocalTransform.Scale.X);
        }
        return ImVec2(
            std::max(10.0f, width * scale),
            std::max(10.0f, height * scale)
        );
    }

    ImU32 EntityColor(const Jevaing::SceneEntity& entity, bool selected)
    {
        if (selected)
        {
            return IM_COL32(255, 210, 75, 255);
        }
        auto toByte = [](float value) {
            return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
        };
        if (entity.SpriteRenderer2D)
        {
            const auto& tint = entity.SpriteRenderer2D->Tint;
            return IM_COL32(toByte(tint.R), toByte(tint.G), toByte(tint.B), 255);
        }
        if (entity.UIImage)
        {
            const auto& tint = entity.UIImage->Color;
            return IM_COL32(toByte(tint.R), toByte(tint.G), toByte(tint.B), toByte(tint.A));
        }
        if (entity.UIText)
        {
            const auto& tint = entity.UIText->Color;
            return IM_COL32(toByte(tint.R), toByte(tint.G), toByte(tint.B), toByte(tint.A));
        }
        if (entity.Canvas) return IM_COL32(70, 160, 235, 255);
        if (entity.MeshRenderer && entity.MeshRenderer->HasMaterialOverride)
        {
            const auto& color = entity.MeshRenderer->MaterialOverride.BaseColor;
            return IM_COL32(toByte(color.R), toByte(color.G), toByte(color.B), 255);
        }
        if (entity.Camera)
        {
            return IM_COL32(120, 230, 150, 255);
        }
        if (entity.SphereCollider3D)
        {
            return IM_COL32(92, 190, 255, 255);
        }
        if (entity.CapsuleCollider3D)
        {
            return IM_COL32(188, 150, 255, 255);
        }
        if (entity.SpriteRenderer2D)
        {
            return IM_COL32(255, 245, 175, 255);
        }
        return IM_COL32(95, 180, 255, 255);
    }

    std::string LowerName(const std::string& value)
    {
        std::string result = value;
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c)
        {
            return static_cast<char>(std::tolower(c));
        });
        return result;
    }

    bool NameContains(const Jevaing::SceneEntity& entity, const char* token)
    {
        return LowerName(entity.Name).find(token) != std::string::npos;
    }

    ImVec2 ProjectPoint3D(
        const Jevaing::Vec3& point,
        const ImVec2& center,
        float scale,
        const Jevaing::Vec3& offset
    )
    {
        const float x = point.X - offset.X;
        const float y = point.Y - offset.Y;
        const float z = point.Z - offset.Z;
        const float yaw = g_editor.SceneViewYaw;
        const float pitch = g_editor.SceneViewPitch;
        const float right = x * std::cos(yaw) - z * std::sin(yaw);
        const float depth = x * std::sin(yaw) + z * std::cos(yaw);
        const float vertical = y * std::cos(pitch) - depth * std::sin(pitch);
        const float forward = y * std::sin(pitch) + depth * std::cos(pitch);
        const float perspective = g_editor.SceneViewPerspective
            ? std::clamp(16.0f / std::max(3.0f, 16.0f + forward), 0.25f, 4.0f)
            : 1.0f;
        return ImVec2(center.x + right * scale * perspective,
            center.y - vertical * scale * perspective);
    }

    void DrawIsoBox(
        ImDrawList* drawList,
        const Jevaing::SceneEntity& entity,
        const ImVec2& center,
        float scale,
        ImU32 color,
        bool selected,
        const Jevaing::Vec3& offset
    )
    {
        const Jevaing::Vec3& p = entity.Transform.LocalTransform.Position;
        const Jevaing::Vec3& s = entity.Transform.LocalTransform.Scale;
        const float hx = std::max(0.05f, std::fabs(s.X) * 0.5f);
        const float hy = std::max(0.05f, std::fabs(s.Y) * 0.5f);
        const float hz = std::max(0.05f, std::fabs(s.Z) * 0.5f);

        const ImVec2 a = ProjectPoint3D({ p.X - hx, p.Y - hy, p.Z - hz }, center, scale, offset);
        const ImVec2 b = ProjectPoint3D({ p.X + hx, p.Y - hy, p.Z - hz }, center, scale, offset);
        const ImVec2 c = ProjectPoint3D({ p.X + hx, p.Y - hy, p.Z + hz }, center, scale, offset);
        const ImVec2 d = ProjectPoint3D({ p.X - hx, p.Y - hy, p.Z + hz }, center, scale, offset);
        const ImVec2 e = ProjectPoint3D({ p.X - hx, p.Y + hy, p.Z - hz }, center, scale, offset);
        const ImVec2 f = ProjectPoint3D({ p.X + hx, p.Y + hy, p.Z - hz }, center, scale, offset);
        const ImVec2 g = ProjectPoint3D({ p.X + hx, p.Y + hy, p.Z + hz }, center, scale, offset);
        const ImVec2 h = ProjectPoint3D({ p.X - hx, p.Y + hy, p.Z + hz }, center, scale, offset);

        const ImU32 side = color;
        const ImU32 dark = IM_COL32(
            static_cast<int>(((color >> IM_COL32_R_SHIFT) & 0xff) * 0.55f),
            static_cast<int>(((color >> IM_COL32_G_SHIFT) & 0xff) * 0.55f),
            static_cast<int>(((color >> IM_COL32_B_SHIFT) & 0xff) * 0.55f),
            255
        );
        const ImU32 mid = IM_COL32(
            static_cast<int>(((color >> IM_COL32_R_SHIFT) & 0xff) * 0.75f),
            static_cast<int>(((color >> IM_COL32_G_SHIFT) & 0xff) * 0.75f),
            static_cast<int>(((color >> IM_COL32_B_SHIFT) & 0xff) * 0.75f),
            255
        );

        drawList->AddQuadFilled(e, f, g, h, side);
        drawList->AddQuadFilled(f, b, c, g, mid);
        drawList->AddQuadFilled(h, g, c, d, dark);
        drawList->AddQuad(e, f, g, h, IM_COL32(18, 20, 24, 255), selected ? 2.5f : 1.0f);
        drawList->AddQuad(f, b, c, g, IM_COL32(18, 20, 24, 255), 1.0f);
        drawList->AddQuad(h, g, c, d, IM_COL32(18, 20, 24, 255), 1.0f);

        if (selected)
        {
            drawList->AddLine(a, b, color, 2.0f);
            drawList->AddLine(b, c, color, 2.0f);
            drawList->AddLine(c, d, color, 2.0f);
            drawList->AddLine(d, a, color, 2.0f);
        }
    }

    Jevaing::Color SampleEditorTexture(const Jevaing::Texture2D& texture,
        const Jevaing::Vec2& uv)
    {
        if (texture.Empty() || texture.Channels < 4) return { 1, 1, 1, 1 };
        const float u = uv.X - std::floor(uv.X);
        const float v = uv.Y - std::floor(uv.Y);
        const int x = std::clamp(static_cast<int>(u * texture.Width), 0, texture.Width - 1);
        const int y = std::clamp(static_cast<int>((1.0f - v) * texture.Height), 0, texture.Height - 1);
        const size_t index = static_cast<size_t>((y * texture.Width + x) * texture.Channels);
        if (index + 3 >= texture.Pixels.size()) return { 1, 1, 1, 1 };
        constexpr float scale = 1.0f / 255.0f;
        return { texture.Pixels[index] * scale, texture.Pixels[index + 1] * scale,
            texture.Pixels[index + 2] * scale, texture.Pixels[index + 3] * scale };
    }

    Jevaing::Vec3 TransformEditorPoint(const Jevaing::Vec3& point,
        const Jevaing::Mat4& matrix)
    {
        return {
            point.X * matrix.M[0][0] + point.Y * matrix.M[1][0] +
                point.Z * matrix.M[2][0] + matrix.M[3][0],
            point.X * matrix.M[0][1] + point.Y * matrix.M[1][1] +
                point.Z * matrix.M[2][1] + matrix.M[3][1],
            point.X * matrix.M[0][2] + point.Y * matrix.M[1][2] +
                point.Z * matrix.M[2][2] + matrix.M[3][2]
        };
    }

    bool DrawEditorModel3D(ImDrawList* drawList, const Jevaing::SceneEntity& entity,
        const ImVec2& center, float scale, const Jevaing::Vec3& offset, bool selected)
    {
        if (!entity.MeshRenderer || !entity.MeshRenderer->ModelAsset ||
            entity.MeshRenderer->ModelAsset->Empty()) return false;
        struct EditorTriangle { ImVec2 A, B, C; float Depth; ImU32 Color; };
        std::vector<EditorTriangle> triangles;
        triangles.reserve(std::min<size_t>(25000,
            entity.MeshRenderer->ModelAsset->TriangleCount()));
        const Jevaing::Transform world = EditableScene().GetWorldTransform(entity.Id);
        const Jevaing::Mat4 matrix = world.ToMatrix();
        for (const Jevaing::Mesh& mesh : entity.MeshRenderer->ModelAsset->Meshes)
        {
            Jevaing::Material material;
            if (entity.MeshRenderer->HasMaterialOverride)
                material = entity.MeshRenderer->MaterialOverride;
            else if (mesh.MaterialIndex < entity.MeshRenderer->ModelAsset->Materials.size())
                material = entity.MeshRenderer->ModelAsset->Materials[mesh.MaterialIndex];
            for (size_t i = 0; i + 2 < mesh.Indices.size() && triangles.size() < 25000; i += 3)
            {
                const uint32_t ia = mesh.Indices[i], ib = mesh.Indices[i + 1], ic = mesh.Indices[i + 2];
                if (ia >= mesh.Vertices.size() || ib >= mesh.Vertices.size() ||
                    ic >= mesh.Vertices.size()) continue;
                const Jevaing::Vec3 a = TransformEditorPoint(mesh.Vertices[ia].Position, matrix);
                const Jevaing::Vec3 b = TransformEditorPoint(mesh.Vertices[ib].Position, matrix);
                const Jevaing::Vec3 c = TransformEditorPoint(mesh.Vertices[ic].Position, matrix);
                const Jevaing::Vec3 normal = Jevaing::Normalize(Jevaing::Cross(b - a, c - a));
                const float lighting = std::clamp(0.48f + std::fabs(normal.Y) * 0.42f +
                    std::fabs(normal.X) * 0.10f, 0.35f, 1.0f);
                Jevaing::Color color = material.BaseColor;
                if (mesh.HasUV0 && material.BaseColorTexture && !material.BaseColorTexture->Empty())
                {
                    const Jevaing::Vec2 uv{
                        (mesh.Vertices[ia].UV.X + mesh.Vertices[ib].UV.X + mesh.Vertices[ic].UV.X) / 3.0f,
                        (mesh.Vertices[ia].UV.Y + mesh.Vertices[ib].UV.Y + mesh.Vertices[ic].UV.Y) / 3.0f };
                    const Jevaing::Color sampled = SampleEditorTexture(*material.BaseColorTexture, uv);
                    color.R *= sampled.R; color.G *= sampled.G; color.B *= sampled.B; color.A *= sampled.A;
                }
                color.R *= lighting; color.G *= lighting; color.B *= lighting;
                const float yaw = g_editor.SceneViewYaw;
                const float depth = ((a.X + b.X + c.X) / 3.0f - offset.X) * std::sin(yaw) +
                    ((a.Z + b.Z + c.Z) / 3.0f - offset.Z) * std::cos(yaw);
                triangles.push_back({ ProjectPoint3D(a, center, scale, offset),
                    ProjectPoint3D(b, center, scale, offset),
                    ProjectPoint3D(c, center, scale, offset), depth, PackColor(color) });
            }
        }
        std::sort(triangles.begin(), triangles.end(), [](const auto& a, const auto& b)
        { return a.Depth > b.Depth; });
        for (const EditorTriangle& triangle : triangles)
        {
            drawList->AddTriangleFilled(triangle.A, triangle.B, triangle.C, triangle.Color);
            if (selected)
                drawList->AddTriangle(triangle.A, triangle.B, triangle.C,
                    IM_COL32(255, 210, 75, 115), 1.0f);
        }
        return !triangles.empty();
    }

    void DrawEditorPrimitive2D(
        ImDrawList* drawList,
        const Jevaing::SceneEntity& entity,
        const ImVec2& center,
        float scale,
        ImU32 color,
        bool selected,
        const Jevaing::Vec3& offset
    )
    {
        const ImVec2 screen = EntityScreenPosition(entity, center, scale, offset);
        const ImVec2 size = EntityScreenSize(entity, scale);

        if (entity.Canvas)
        {
            drawList->AddRect(
                ImVec2(screen.x - size.x * 0.5f, screen.y - size.y * 0.5f),
                ImVec2(screen.x + size.x * 0.5f, screen.y + size.y * 0.5f),
                selected ? IM_COL32(255, 210, 75, 255) : color,
                0.0f, 0, selected ? 3.0f : 1.5f);
            return;
        }

        if (entity.CircleCollider2D || NameContains(entity, "circle"))
        {
            drawList->AddCircleFilled(screen, std::max(size.x, size.y) * 0.5f, color, 32);
            drawList->AddCircle(screen, std::max(size.x, size.y) * 0.5f, selected ? IM_COL32(255, 210, 75, 255) : IM_COL32(24, 26, 31, 255), 32, selected ? 3.0f : 1.0f);
        }
        else
        {
            const ImVec2 minimum(screen.x - size.x * 0.5f, screen.y - size.y * 0.5f);
            const ImVec2 maximum(screen.x + size.x * 0.5f, screen.y + size.y * 0.5f);
            const std::shared_ptr<const Jevaing::Texture2D> texture =
                entity.SpriteRenderer2D ? entity.SpriteRenderer2D->Texture :
                (entity.UIImage ? entity.UIImage->Texture : nullptr);
            ID3D11ShaderResourceView* textureView = GetEditorTextureView(texture);
            if (textureView)
            {
                const Jevaing::Color tint = entity.SpriteRenderer2D
                    ? entity.SpriteRenderer2D->Tint : entity.UIImage->Color;
                drawList->AddImage(
                    reinterpret_cast<ImTextureID>(textureView), minimum, maximum,
                    ImVec2(0, 0), ImVec2(1, 1),
                    PackColor(tint));
            }
            else
                drawList->AddRectFilled(minimum, maximum, color);
            drawList->AddRect(
                minimum,
                maximum,
                selected ? IM_COL32(255, 210, 75, 255) : IM_COL32(24, 26, 31, 255),
                0.0f,
                0,
                selected ? 3.0f : 1.0f
            );
            if (entity.UIText && !entity.UIText->Text.empty())
            {
                const ImVec2 textSize = ImGui::CalcTextSize(entity.UIText->Text.c_str());
                drawList->AddText(ImVec2(screen.x - textSize.x * 0.5f,
                    screen.y - textSize.y * 0.5f), PackColor(entity.UIText->Color),
                    entity.UIText->Text.c_str());
            }
        }
    }

    bool PointInEntityRect(
        const ImVec2& point,
        const Jevaing::SceneEntity& entity,
        const ImVec2& center,
        float scale,
        const Jevaing::Vec3& offset
    )
    {
        const ImVec2 screen = EntityScreenPosition(entity, center, scale, offset);
        const ImVec2 size = EntityScreenSize(entity, scale);
        return
            point.x >= screen.x - size.x * 0.5f &&
            point.x <= screen.x + size.x * 0.5f &&
            point.y >= screen.y - size.y * 0.5f &&
            point.y <= screen.y + size.y * 0.5f;
    }

    void DrawSceneEntity(
        ImDrawList* drawList,
        const Jevaing::SceneEntity& entity,
        const ImVec2& center,
        float scale,
        bool selected,
        const Jevaing::Vec3& offset = {}
    )
    {
        const ImU32 color = EntityColor(entity, selected);
        const ImVec2 screen = EntityScreenPosition(entity, center, scale, offset);

        if (g_projectMode == EditorProjectMode::ThreeD &&
            DrawEditorModel3D(drawList, entity, center, scale, offset, selected))
        {
        }
        else if (g_projectMode == EditorProjectMode::TwoD || entity.SpriteRenderer2D ||
            entity.RectTransform || entity.Canvas)
        {
            DrawEditorPrimitive2D(drawList, entity, center, scale, color, selected, offset);
        }
        else if (entity.SphereCollider3D || NameContains(entity, "sphere"))
        {
            const ImVec2 size = EntityScreenSize(entity, scale);
            const float radius = std::max(size.x, size.y) * 0.38f;
            drawList->AddCircleFilled(screen, radius, color, 40);
            drawList->AddCircle(screen, radius, selected ? IM_COL32(255, 210, 75, 255) : IM_COL32(20, 22, 26, 255), 40, selected ? 3.0f : 1.2f);
            drawList->AddEllipse(screen, ImVec2(radius, radius * 0.35f), IM_COL32(255, 255, 255, 80), 0.0f, 32, 1.0f);
        }
        else if (entity.CapsuleCollider3D || NameContains(entity, "capsule"))
        {
            const ImVec2 size = EntityScreenSize(entity, scale);
            const float radius = std::max(10.0f, size.x * 0.35f);
            const float halfHeight = std::max(radius, size.y * 0.55f);
            drawList->AddRectFilled(
                ImVec2(screen.x - radius, screen.y - halfHeight),
                ImVec2(screen.x + radius, screen.y + halfHeight),
                color
            );
            drawList->AddCircleFilled(ImVec2(screen.x, screen.y - halfHeight), radius, color, 32);
            drawList->AddCircleFilled(ImVec2(screen.x, screen.y + halfHeight), radius, color, 32);
            drawList->AddRect(ImVec2(screen.x - radius, screen.y - halfHeight), ImVec2(screen.x + radius, screen.y + halfHeight), IM_COL32(20, 22, 26, 255), 0.0f, 0, selected ? 3.0f : 1.0f);
        }
        else if (NameContains(entity, "cylinder"))
        {
            const ImVec2 size = EntityScreenSize(entity, scale);
            const float radius = std::max(10.0f, size.x * 0.45f);
            const float height = std::max(24.0f, size.y);
            drawList->AddRectFilled(ImVec2(screen.x - radius, screen.y - height * 0.5f), ImVec2(screen.x + radius, screen.y + height * 0.5f), color);
            drawList->AddEllipseFilled(ImVec2(screen.x, screen.y - height * 0.5f), ImVec2(radius, radius * 0.32f), color, 0.0f, 32);
            drawList->AddEllipse(ImVec2(screen.x, screen.y + height * 0.5f), ImVec2(radius, radius * 0.32f), IM_COL32(20, 22, 26, 255), 0.0f, 32, selected ? 3.0f : 1.0f);
            drawList->AddEllipse(ImVec2(screen.x, screen.y - height * 0.5f), ImVec2(radius, radius * 0.32f), IM_COL32(20, 22, 26, 255), 0.0f, 32, selected ? 3.0f : 1.0f);
        }
        else if (NameContains(entity, "plane"))
        {
            const Jevaing::Vec3& p = entity.Transform.LocalTransform.Position;
            const Jevaing::Vec3& s = entity.Transform.LocalTransform.Scale;
            const float hx = std::max(0.5f, std::fabs(s.X) * 0.5f);
            const float hz = std::max(0.5f, std::fabs(s.Z) * 0.5f);
            const ImVec2 a = ProjectPoint3D({ p.X - hx, p.Y, p.Z - hz }, center, scale, offset);
            const ImVec2 b = ProjectPoint3D({ p.X + hx, p.Y, p.Z - hz }, center, scale, offset);
            const ImVec2 c = ProjectPoint3D({ p.X + hx, p.Y, p.Z + hz }, center, scale, offset);
            const ImVec2 d = ProjectPoint3D({ p.X - hx, p.Y, p.Z + hz }, center, scale, offset);
            drawList->AddQuadFilled(a, b, c, d, color);
            drawList->AddQuad(a, b, c, d, selected ? IM_COL32(255, 210, 75, 255) : IM_COL32(20, 22, 26, 255), selected ? 3.0f : 1.0f);
        }
        else if (NameContains(entity, "quad"))
        {
            DrawEditorPrimitive2D(drawList, entity, center, scale, color, selected, offset);
        }
        else
        {
            DrawIsoBox(drawList, entity, center, scale, color, selected, offset);
        }

        drawList->AddText(ImVec2(screen.x + 6.0f, screen.y - 18.0f), color, entity.Name.c_str());
    }

    enum TransformGizmoAxis
    {
        GizmoAxisNone = 0,
        GizmoAxisX = 1,
        GizmoAxisY = 2,
        GizmoAxisZ = 3,
        GizmoAxisCenter = 4
    };

    float DistanceToSegment(const ImVec2& point, const ImVec2& a, const ImVec2& b)
    {
        const float abX = b.x - a.x;
        const float abY = b.y - a.y;
        const float lengthSquared = abX * abX + abY * abY;
        if (lengthSquared <= 0.0001f) return std::hypot(point.x - a.x, point.y - a.y);
        const float t = std::clamp(((point.x - a.x) * abX + (point.y - a.y) * abY) /
            lengthSquared, 0.0f, 1.0f);
        return std::hypot(point.x - (a.x + abX * t), point.y - (a.y + abY * t));
    }

    ImU32 TransformAxisColor(int axis, bool highlighted)
    {
        const int boost = highlighted ? 35 : 0;
        if (axis == GizmoAxisX) return IM_COL32(220 + boost, 55 + boost, 55 + boost, 255);
        if (axis == GizmoAxisY) return IM_COL32(65 + boost, 190 + boost, 75 + boost, 255);
        if (axis == GizmoAxisZ) return IM_COL32(55 + boost, 115 + boost, 220 + boost, 255);
        return highlighted ? IM_COL32(255, 225, 90, 255) : IM_COL32(225, 225, 225, 255);
    }

    Jevaing::Vec3 TransformAxisVector(int axis)
    {
        if (axis == GizmoAxisX) return { 1.0f, 0.0f, 0.0f };
        if (axis == GizmoAxisY) return { 0.0f, 1.0f, 0.0f };
        return { 0.0f, 0.0f, 1.0f };
    }

    Jevaing::Vec3 TransformGizmoAxisVector(int axis,
        const Jevaing::Transform& transform)
    {
        const Jevaing::Vec3 worldAxis = TransformAxisVector(axis);
        if (!g_editor.SceneToolLocal) return worldAxis;
        const Jevaing::Mat4 rotation = Jevaing::Mat4::RotationX(transform.Rotation.X) *
            Jevaing::Mat4::RotationY(transform.Rotation.Y) *
            Jevaing::Mat4::RotationZ(transform.Rotation.Z);
        return Jevaing::Normalize(TransformEditorPoint(worldAxis, rotation));
    }

    bool GetTransformGizmoGeometry(const ImVec2& center, float scale,
        const Jevaing::Vec3& offset, ImVec2& pivot, ImVec2 endpoints[3],
        float pixelsPerUnit[3])
    {
        if (g_editor.SelectedEntity == Jevaing::InvalidEntityId) return false;
        const Jevaing::SceneEntity* entity =
            EditableScene().FindEntity(g_editor.SelectedEntity);
        if (!entity) return false;
        const Jevaing::Vec3 position = entity->Transform.LocalTransform.Position;
        pivot = g_projectMode == EditorProjectMode::ThreeD
            ? ProjectPoint3D(position, center, scale, offset)
            : EntityScreenPosition(*entity, center, scale, offset);
        for (int index = 0; index < 3; ++index)
        {
            const Jevaing::Vec3 axis =
                TransformGizmoAxisVector(index + 1, entity->Transform.LocalTransform);
            ImVec2 projected;
            if (g_projectMode == EditorProjectMode::ThreeD)
                projected = ProjectPoint3D(position + axis, center, scale, offset);
            else if (index == 0) projected = { pivot.x + scale, pivot.y };
            else if (index == 1) projected = { pivot.x, pivot.y - scale };
            else projected = pivot;
            const float dx = projected.x - pivot.x;
            const float dy = projected.y - pivot.y;
            pixelsPerUnit[index] = std::max(1.0f, std::hypot(dx, dy));
            const float inverse = 68.0f / pixelsPerUnit[index];
            endpoints[index] = { pivot.x + dx * inverse, pivot.y + dy * inverse };
        }
        return true;
    }

    int HitTransformGizmo(const ImVec2& mouse, const ImVec2& center, float scale,
        const Jevaing::Vec3& offset)
    {
        ImVec2 pivot, endpoints[3];
        float pixelsPerUnit[3];
        if (!GetTransformGizmoGeometry(center, scale, offset, pivot, endpoints,
            pixelsPerUnit) || g_editor.SceneTool == 0) return GizmoAxisNone;
        const float distance = std::hypot(mouse.x - pivot.x, mouse.y - pivot.y);
        if (g_editor.SceneTool == 2)
        {
            if (g_projectMode == EditorProjectMode::TwoD)
                return std::fabs(distance - 52.0f) <= 6.0f ? GizmoAxisZ : GizmoAxisNone;
            if (std::fabs(distance - 42.0f) <= 5.0f) return GizmoAxisX;
            if (std::fabs(distance - 51.0f) <= 5.0f) return GizmoAxisY;
            if (std::fabs(distance - 60.0f) <= 5.0f) return GizmoAxisZ;
            return GizmoAxisNone;
        }
        if (std::hypot(mouse.x - pivot.x, mouse.y - pivot.y) <= 11.0f)
            return GizmoAxisCenter;
        const int axisCount = g_projectMode == EditorProjectMode::ThreeD ? 3 : 2;
        for (int index = axisCount - 1; index >= 0; --index)
            if (DistanceToSegment(mouse, pivot, endpoints[index]) <= 7.0f)
                return index + 1;
        return GizmoAxisNone;
    }

    float SnapValue(float value, float step)
    {
        return step > 0.0f ? std::round(value / step) * step : value;
    }

    void RenderTransformGizmo(ImDrawList* drawList, const ImVec2& mouse,
        const ImVec2& center, float scale, const Jevaing::Vec3& offset,
        bool allowInput)
    {
        ImVec2 pivot, endpoints[3];
        float pixelsPerUnit[3];
        if (!GetTransformGizmoGeometry(center, scale, offset, pivot, endpoints,
            pixelsPerUnit) || g_editor.SceneTool == 0) return;

        int hoveredAxis = HitTransformGizmo(mouse, center, scale, offset);
        if (g_editor.TransformGizmoAxis != GizmoAxisNone)
            hoveredAxis = g_editor.TransformGizmoAxis;

        if (allowInput && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            hoveredAxis != GizmoAxisNone)
        {
            Jevaing::SceneEntity* entity = EditableScene().FindEntity(g_editor.SelectedEntity);
            if (entity)
            {
                g_editor.TransformGizmoAxis = hoveredAxis;
                g_editor.TransformDragEntity = entity->Id;
                g_editor.TransformDragStart = entity->Transform.LocalTransform;
                g_editor.TransformDragMouse = mouse;
                g_editor.TransformDragChanged = false;
            }
        }

        Jevaing::SceneEntity* dragged =
            EditableScene().FindEntity(g_editor.TransformDragEntity);
        if (dragged && g_editor.TransformGizmoAxis != GizmoAxisNone)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                dragged->Transform.LocalTransform = g_editor.TransformDragStart;
                g_editor.TransformGizmoAxis = GizmoAxisNone;
                g_editor.TransformDragEntity = Jevaing::InvalidEntityId;
                g_editor.TransformDragChanged = false;
            }
            else if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                const ImVec2 delta(mouse.x - g_editor.TransformDragMouse.x,
                    mouse.y - g_editor.TransformDragMouse.y);
                Jevaing::Transform value = g_editor.TransformDragStart;
                const int axis = g_editor.TransformGizmoAxis;
                const bool snap = ImGui::GetIO().KeyCtrl;
                if (g_editor.SceneTool == 1)
                {
                    if (axis == GizmoAxisCenter)
                    {
                        if (g_projectMode == EditorProjectMode::TwoD)
                        {
                            value.Position.X += delta.x / scale;
                            value.Position.Y -= delta.y / scale;
                        }
                        else
                        {
                            const float yaw = g_editor.SceneViewYaw;
                            const float pitch = g_editor.SceneViewPitch;
                            const Jevaing::Vec3 right{ std::cos(yaw), 0.0f, -std::sin(yaw) };
                            const Jevaing::Vec3 up{ -std::sin(yaw) * std::sin(pitch),
                                std::cos(pitch), -std::cos(yaw) * std::sin(pitch) };
                            value.Position = value.Position + right * (delta.x / scale) -
                                up * (delta.y / scale);
                        }
                        if (snap)
                        {
                            value.Position.X = SnapValue(value.Position.X, 0.5f);
                            value.Position.Y = SnapValue(value.Position.Y, 0.5f);
                            value.Position.Z = SnapValue(value.Position.Z, 0.5f);
                        }
                    }
                    else
                    {
                        const ImVec2 direction(endpoints[axis - 1].x - pivot.x,
                            endpoints[axis - 1].y - pivot.y);
                        const float length = std::max(1.0f, std::hypot(direction.x, direction.y));
                        float amount = (delta.x * direction.x + delta.y * direction.y) /
                            length / pixelsPerUnit[axis - 1];
                        if (snap) amount = SnapValue(amount, 0.5f);
                        value.Position = value.Position +
                            TransformGizmoAxisVector(axis, g_editor.TransformDragStart) * amount;
                    }
                }
                else if (g_editor.SceneTool == 2)
                {
                    const float startAngle = std::atan2(g_editor.TransformDragMouse.y - pivot.y,
                        g_editor.TransformDragMouse.x - pivot.x);
                    const float angle = std::atan2(mouse.y - pivot.y, mouse.x - pivot.x);
                    float amount = angle - startAngle;
                    if (amount > Jevaing::Pi) amount -= Jevaing::Pi * 2.0f;
                    if (amount < -Jevaing::Pi) amount += Jevaing::Pi * 2.0f;
                    if (snap) amount = SnapValue(amount, Jevaing::Pi / 12.0f);
                    if (axis == GizmoAxisX) value.Rotation.X += amount;
                    else if (axis == GizmoAxisY) value.Rotation.Y += amount;
                    else value.Rotation.Z += amount;
                }
                else if (g_editor.SceneTool == 3)
                {
                    if (axis == GizmoAxisCenter)
                    {
                        float factor = std::max(0.01f, 1.0f + (delta.x - delta.y) / 140.0f);
                        if (snap) factor = std::max(0.1f, SnapValue(factor, 0.1f));
                        value.Scale = g_editor.TransformDragStart.Scale * factor;
                    }
                    else
                    {
                        const ImVec2 direction(endpoints[axis - 1].x - pivot.x,
                            endpoints[axis - 1].y - pivot.y);
                        const float length = std::max(1.0f, std::hypot(direction.x, direction.y));
                        float amount = (delta.x * direction.x + delta.y * direction.y) /
                            length / 68.0f;
                        if (snap) amount = SnapValue(amount, 0.1f);
                        float* component = axis == GizmoAxisX ? &value.Scale.X :
                            axis == GizmoAxisY ? &value.Scale.Y : &value.Scale.Z;
                        *component = std::max(0.01f, *component + amount);
                    }
                }
                dragged->Transform.LocalTransform = value;
                g_editor.TransformDragChanged = true;
                MarkSceneChanged();
            }
            else
            {
                g_editor.TransformGizmoAxis = GizmoAxisNone;
                g_editor.TransformDragEntity = Jevaing::InvalidEntityId;
                g_editor.TransformDragChanged = false;
            }
        }

        if (g_editor.SceneTool == 2)
        {
            const int first = g_projectMode == EditorProjectMode::TwoD ? 3 : 1;
            for (int axis = first; axis <= 3; ++axis)
            {
                const float radius = g_projectMode == EditorProjectMode::TwoD
                    ? 52.0f : 33.0f + axis * 9.0f;
                drawList->AddCircle(pivot, radius,
                    TransformAxisColor(axis, hoveredAxis == axis), 64,
                    hoveredAxis == axis ? 4.0f : 2.0f);
            }
            return;
        }

        const int axisCount = g_projectMode == EditorProjectMode::ThreeD ? 3 : 2;
        for (int index = 0; index < axisCount; ++index)
        {
            const int axis = index + 1;
            const ImU32 color = TransformAxisColor(axis, hoveredAxis == axis);
            drawList->AddLine(pivot, endpoints[index], color,
                hoveredAxis == axis ? 5.0f : 3.0f);
            if (g_editor.SceneTool == 1)
            {
                const ImVec2 d(endpoints[index].x - pivot.x, endpoints[index].y - pivot.y);
                const float length = std::max(1.0f, std::hypot(d.x, d.y));
                const ImVec2 normal(-d.y / length, d.x / length);
                const ImVec2 back(endpoints[index].x - d.x / length * 12.0f,
                    endpoints[index].y - d.y / length * 12.0f);
                drawList->AddTriangleFilled(endpoints[index],
                    { back.x + normal.x * 6.0f, back.y + normal.y * 6.0f },
                    { back.x - normal.x * 6.0f, back.y - normal.y * 6.0f }, color);
            }
            else drawList->AddRectFilled(
                { endpoints[index].x - 6.0f, endpoints[index].y - 6.0f },
                { endpoints[index].x + 6.0f, endpoints[index].y + 6.0f }, color, 1.0f);
        }
        drawList->AddRectFilled({ pivot.x - 7.0f, pivot.y - 7.0f },
            { pivot.x + 7.0f, pivot.y + 7.0f },
            TransformAxisColor(GizmoAxisCenter, hoveredAxis == GizmoAxisCenter), 1.5f);
    }

    ImVec2 SceneGizmoCenter(const ImVec2& origin, const ImVec2& size)
    {
        return { origin.x + size.x - 58.0f, origin.y + 54.0f };
    }

    bool PointNear(const ImVec2& point, const ImVec2& target, float radius)
    {
        const float dx = point.x - target.x;
        const float dy = point.y - target.y;
        return dx * dx + dy * dy <= radius * radius;
    }

    void SceneGizmoPoints(const ImVec2& origin, const ImVec2& size,
        ImVec2& center, ImVec2& x, ImVec2& y, ImVec2& z)
    {
        center = SceneGizmoCenter(origin, size);
        const float yaw = g_editor.SceneViewYaw;
        const float pitch = g_editor.SceneViewPitch;
        constexpr float length = 34.0f;
        x = { center.x + std::cos(yaw) * length,
            center.y + std::sin(yaw) * std::sin(pitch) * length };
        y = { center.x, center.y - std::cos(pitch) * length };
        z = { center.x - std::sin(yaw) * length,
            center.y + std::cos(yaw) * std::sin(pitch) * length };
    }

    bool IsOverSceneOrientationGizmo(const ImVec2& mouse,
        const ImVec2& origin, const ImVec2& size)
    {
        ImVec2 center, x, y, z;
        SceneGizmoPoints(origin, size, center, x, y, z);
        return PointNear(mouse, center, 14.0f) || PointNear(mouse, x, 13.0f) ||
            PointNear(mouse, y, 13.0f) || PointNear(mouse, z, 13.0f);
    }

    void RenderSceneOrientationGizmo(ImDrawList* drawList,
        const ImVec2& origin, const ImVec2& size, const ImVec2& mouse)
    {
        ImVec2 center, x, y, z;
        SceneGizmoPoints(origin, size, center, x, y, z);
        const bool hoverCenter = PointNear(mouse, center, 14.0f);
        const bool hoverX = PointNear(mouse, x, 13.0f);
        const bool hoverY = PointNear(mouse, y, 13.0f);
        const bool hoverZ = PointNear(mouse, z, 13.0f);

        drawList->AddCircleFilled(center, 47.0f, IM_COL32(66, 80, 99, 190), 40);
        drawList->AddLine(center, x, IM_COL32(225, 91, 91, 255), 3.0f);
        drawList->AddLine(center, y, IM_COL32(115, 220, 98, 255), 3.0f);
        drawList->AddLine(center, z, IM_COL32(88, 145, 238, 255), 3.0f);
        drawList->AddCircleFilled(x, hoverX ? 10.0f : 8.0f, IM_COL32(225, 91, 91, 255), 24);
        drawList->AddCircleFilled(y, hoverY ? 10.0f : 8.0f, IM_COL32(115, 220, 98, 255), 24);
        drawList->AddCircleFilled(z, hoverZ ? 10.0f : 8.0f, IM_COL32(88, 145, 238, 255), 24);
        drawList->AddText({ x.x - 4.0f, x.y - 7.0f }, IM_COL32_WHITE, "X");
        drawList->AddText({ y.x - 4.0f, y.y - 7.0f }, IM_COL32_WHITE, "Y");
        drawList->AddText({ z.x - 4.0f, z.y - 7.0f }, IM_COL32_WHITE, "Z");
        const ImU32 cube = hoverCenter ? IM_COL32(230, 235, 241, 255) : IM_COL32(202, 211, 220, 255);
        drawList->AddRectFilled({ center.x - 8.0f, center.y - 8.0f },
            { center.x + 8.0f, center.y + 8.0f }, cube, 2.0f);
        const char* projection = g_editor.SceneViewPerspective ? "Persp" : "Ortho";
        const ImVec2 labelSize = ImGui::CalcTextSize(projection);
        drawList->AddText({ center.x - labelSize.x * 0.5f, center.y + 52.0f },
            IM_COL32(210, 218, 228, 255), projection);

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            if (hoverX) { g_editor.SceneViewYaw = 0.0f; g_editor.SceneViewPitch = 0.0f; }
            else if (hoverY) { g_editor.SceneViewPitch = -1.4f; }
            else if (hoverZ) { g_editor.SceneViewYaw = -Jevaing::Pi * 0.5f; g_editor.SceneViewPitch = 0.0f; }
            else if (hoverCenter) g_editor.SceneViewPerspective = !g_editor.SceneViewPerspective;
        }
    }

    void RenderSceneView()
    {
        if (!ImGui::Begin("Scene", &g_editor.ShowScene))
        {
            ImGui::End();
            return;
        }

        const char* toolNames[] = { "Hand (Q)", "Move (W)", "Rotate (E)", "Scale (R)" };
        for (int tool = 0; tool < 4; ++tool)
        {
            if (tool > 0) ImGui::SameLine();
            const bool selected = g_editor.SceneTool == tool;
            if (selected)
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            if (ImGui::SmallButton(toolNames[tool])) g_editor.SceneTool = tool;
            if (selected)
                ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(g_editor.SceneToolLocal ? "Local" : "Global"))
            g_editor.SceneToolLocal = !g_editor.SceneToolLocal;
        ImGui::SameLine();
        ImGui::TextDisabled("Pivot");
        ImGui::Separator();
        int mode = g_projectMode == EditorProjectMode::ThreeD ? 1 : 0;
        ImGui::SetNextItemWidth(120.0f);
        if (ImGui::Combo("Mode", &mode, "2D\0 3D\0"))
        {
            g_projectMode =
                mode == 0
                    ? EditorProjectMode::TwoD
                    : EditorProjectMode::ThreeD;
        }
        ImGui::SameLine();
        ImGui::TextDisabled(g_editor.Playing && !g_editor.PlayingExternal
            ? "Runtime scene" : "Edit scene");
        ImGui::SameLine();
        if (ImGui::Button("Reset View"))
        {
            g_editor.SceneViewPosition = {};
            g_editor.SceneViewZoom = 1.0f;
            g_editor.SceneViewYaw = Jevaing::Pi * 0.25f;
            g_editor.SceneViewPitch = Jevaing::Pi * 0.14f;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);
        ImGui::SliderFloat("Zoom", &g_editor.SceneViewZoom, 0.25f, 3.0f, "%.2fx");
        if (g_projectMode == EditorProjectMode::ThreeD)
            ImGui::TextDisabled("Alt+LMB/RMB: orbit | RMB+WASD/QE: fly | MMB: pan | F: focus | Ctrl: snap");
        else
            ImGui::TextDisabled("MMB: pan | wheel: zoom | F: focus | Ctrl: snap");

        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 size = ImGui::GetContentRegionAvail();
        ImGui::InvisibleButton(
            "SceneCanvas",
            size,
            ImGuiButtonFlags_MouseButtonLeft |
            ImGuiButtonFlags_MouseButtonMiddle |
            ImGuiButtonFlags_MouseButtonRight
        );

        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        ImGuiIO& io = ImGui::GetIO();
        if (hovered && !io.WantTextInput && !io.MouseDown[ImGuiMouseButton_Right] &&
            g_editor.TransformGizmoAxis == GizmoAxisNone)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Q)) g_editor.SceneTool = 0;
            if (ImGui::IsKeyPressed(ImGuiKey_W)) g_editor.SceneTool = 1;
            if (ImGui::IsKeyPressed(ImGuiKey_E)) g_editor.SceneTool = 2;
            if (ImGui::IsKeyPressed(ImGuiKey_R)) g_editor.SceneTool = 3;
            if (ImGui::IsKeyPressed(ImGuiKey_F) &&
                g_editor.SelectedEntity != Jevaing::InvalidEntityId)
            {
                const Jevaing::SceneEntity* selected =
                    EditableScene().FindEntity(g_editor.SelectedEntity);
                if (selected)
                    g_editor.SceneViewPosition = selected->Transform.LocalTransform.Position;
            }
        }
        const ImVec2 mouse = io.MousePos;
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImVec2 canvasMax(origin.x + size.x, origin.y + size.y);
        if (g_projectMode == EditorProjectMode::ThreeD && EditableScene().GetSkybox())
        {
            const Jevaing::Skybox& skybox = *EditableScene().GetSkybox();
            const float horizonRatio = std::clamp(0.52f + g_editor.SceneViewPitch * 0.16f,
                0.20f, 0.82f);
            const float horizonY = origin.y + size.y * horizonRatio;
            drawList->AddRectFilledMultiColor(origin, { canvasMax.x, horizonY },
                PackColor(skybox.Zenith), PackColor(skybox.Zenith),
                PackColor(skybox.Horizon), PackColor(skybox.Horizon));
            drawList->AddRectFilledMultiColor({ origin.x, horizonY }, canvasMax,
                PackColor(skybox.Horizon), PackColor(skybox.Horizon),
                PackColor(skybox.Nadir), PackColor(skybox.Nadir));
        }
        else drawList->AddRectFilled(origin, canvasMax, IM_COL32(22, 24, 28, 255));

        if (hovered && io.MouseWheel != 0.0f)
        {
            g_editor.SceneViewZoom =
                std::clamp(g_editor.SceneViewZoom + io.MouseWheel * 0.08f, 0.25f, 3.0f);
        }

        const float baseScale = g_projectMode == EditorProjectMode::TwoD
            ? std::min(size.x, size.y) * 0.42f : 42.0f;
        const float scale = std::max(10.0f, baseScale * g_editor.SceneViewZoom);
        const Jevaing::Vec3 offset = g_editor.SceneViewPosition;
        const ImVec2 center(origin.x + size.x * 0.5f,
            origin.y + size.y * (g_projectMode == EditorProjectMode::TwoD ? 0.5f : 0.65f));

        const int verticalLineCount = static_cast<int>(size.x / scale) + 4;
        const int horizontalLineCount = static_cast<int>(size.y / scale) + 4;
        if (g_projectMode == EditorProjectMode::ThreeD)
        {
            drawList->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
            for (int i = -20; i <= 20; ++i)
            {
                drawList->AddLine(ProjectPoint3D({ static_cast<float>(i), 0, -20 }, center, scale, offset),
                    ProjectPoint3D({ static_cast<float>(i), 0, 20 }, center, scale, offset), IM_COL32(48, 52, 58, 255));
                drawList->AddLine(ProjectPoint3D({ -20, 0, static_cast<float>(i) }, center, scale, offset),
                    ProjectPoint3D({ 20, 0, static_cast<float>(i) }, center, scale, offset), IM_COL32(48, 52, 58, 255));
            }
            drawList->PopClipRect();
        }
        else
        {
            const float gridX = center.x - std::fmod(offset.X * scale, scale);
            const float gridY = center.y + std::fmod(offset.Y * scale, scale);
            for (int i = -verticalLineCount; i <= verticalLineCount; ++i)
            {
                const float x = gridX + i * scale;
                drawList->AddLine(ImVec2(x, origin.y), ImVec2(x, origin.y + size.y), IM_COL32(48, 52, 58, 255));
            }
            for (int i = -horizontalLineCount; i <= horizontalLineCount; ++i)
            {
                const float y = gridY + i * scale;
                drawList->AddLine(ImVec2(origin.x, y), ImVec2(origin.x + size.x, y), IM_COL32(48, 52, 58, 255));
            }
        }

        if (active && g_projectMode == EditorProjectMode::ThreeD &&
            (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f) ||
                (io.KeyAlt && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))) &&
            g_editor.TransformGizmoAxis == GizmoAxisNone)
        {
            g_editor.SceneViewYaw += io.MouseDelta.x * 0.008f;
            g_editor.SceneViewPitch = std::clamp(
                g_editor.SceneViewPitch + io.MouseDelta.y * 0.008f, -1.4f, 1.4f);
        }
        if (active && (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f) ||
            (g_editor.SceneTool == 0 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))))
        {
            const ImVec2 delta = io.MouseDelta;
            if (g_projectMode == EditorProjectMode::ThreeD)
            {
                const float yaw = g_editor.SceneViewYaw;
                g_editor.SceneViewPosition.X -= std::cos(yaw) * delta.x / scale;
                g_editor.SceneViewPosition.Z += std::sin(yaw) * delta.x / scale;
                g_editor.SceneViewPosition.Y += delta.y / (scale * std::max(0.2f, std::cos(g_editor.SceneViewPitch)));
            }
            else
            {
                g_editor.SceneViewPosition.X -= delta.x / scale;
                g_editor.SceneViewPosition.Y += delta.y / scale;
            }
        }

        if (g_projectMode == EditorProjectMode::ThreeD && active && io.MouseDown[ImGuiMouseButton_Right])
        {
            const float speed = (io.KeyShift ? 12.0f : 4.0f) * io.DeltaTime;
            const float yaw = g_editor.SceneViewYaw;
            const Jevaing::Vec3 forward{ std::sin(yaw), 0, std::cos(yaw) };
            const Jevaing::Vec3 right{ std::cos(yaw), 0, -std::sin(yaw) };
            if (ImGui::IsKeyDown(ImGuiKey_W)) g_editor.SceneViewPosition = g_editor.SceneViewPosition + forward * speed;
            if (ImGui::IsKeyDown(ImGuiKey_S)) g_editor.SceneViewPosition = g_editor.SceneViewPosition - forward * speed;
            if (ImGui::IsKeyDown(ImGuiKey_D)) g_editor.SceneViewPosition = g_editor.SceneViewPosition + right * speed;
            if (ImGui::IsKeyDown(ImGuiKey_A)) g_editor.SceneViewPosition = g_editor.SceneViewPosition - right * speed;
            if (ImGui::IsKeyDown(ImGuiKey_E)) g_editor.SceneViewPosition.Y += speed;
            if (ImGui::IsKeyDown(ImGuiKey_Q)) g_editor.SceneViewPosition.Y -= speed;
        }

        const bool overOrientationGizmo = g_projectMode == EditorProjectMode::ThreeD &&
            IsOverSceneOrientationGizmo(mouse, origin, size);
        const bool overTransformGizmo =
            HitTransformGizmo(mouse, center, scale, offset) != GizmoAxisNone;
        bool selectedThisFrame = false;
        if (hovered && !overOrientationGizmo && !overTransformGizmo &&
            !io.KeyAlt && g_editor.SceneTool != 0 &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            g_editor.SelectedEntity = Jevaing::InvalidEntityId;
            std::vector<Jevaing::SceneEntity>& entities = EditableScene().GetEntities();
            for (auto it = entities.rbegin(); it != entities.rend(); ++it)
            {
                if (PointInEntityRect(mouse, *it, center, scale, offset))
                {
                    g_editor.SelectedEntity = it->Id;
                    selectedThisFrame = true;
                    break;
                }
            }
        }

        for (const Jevaing::SceneEntity& entity : EditableScene().GetEntities())
        {
            DrawSceneEntity(
                drawList,
                entity,
                center,
                scale,
                entity.Id == g_editor.SelectedEntity,
                offset
            );
        }

        RenderTransformGizmo(drawList, mouse, center, scale, offset,
            hovered && !overOrientationGizmo && !io.KeyAlt && !selectedThisFrame);

        if (g_projectMode == EditorProjectMode::ThreeD)
            RenderSceneOrientationGizmo(drawList, origin, size, mouse);

        ImGui::End();
    }

    class GamePreview2D final : public Jevaing::Graphics2D
    {
    public:
        GamePreview2D(ImDrawList* drawList, ImVec2 minimum, ImVec2 maximum)
            : m_drawList(drawList), m_min(minimum), m_max(maximum) {}

        void Clear(const Jevaing::Color& color) override
        {
            m_drawList->AddRectFilled(m_min, m_max, Pack(color));
        }

        void DrawTriangle(const Jevaing::Vec2& a, const Jevaing::Vec2& b,
            const Jevaing::Vec2& c, const Jevaing::Color& color) override
        {
            m_drawList->AddTriangleFilled(Map(a), Map(b), Map(c), Pack(color));
        }

        void DrawQuad(const Jevaing::Vec2& center, const Jevaing::Vec2& size,
            const Jevaing::Color& color) override
        {
            const ImVec2 a = Map({ center.X - size.X * 0.5f, center.Y + size.Y * 0.5f });
            const ImVec2 b = Map({ center.X + size.X * 0.5f, center.Y - size.Y * 0.5f });
            m_drawList->AddRectFilled(a, b, Pack(color));
        }

        void DrawSprite(const std::shared_ptr<const Jevaing::Texture2D>& texture,
            const Jevaing::Vec2& center, const Jevaing::Vec2& size,
            const Jevaing::Color& tint) override
        {
            ID3D11ShaderResourceView* textureView = GetEditorTextureView(texture);
            if (!textureView)
            {
                DrawQuad(center, size, tint);
                return;
            }
            const ImVec2 a = Map({ center.X - size.X * 0.5f, center.Y + size.Y * 0.5f });
            const ImVec2 b = Map({ center.X + size.X * 0.5f, center.Y - size.Y * 0.5f });
            m_drawList->AddImage(reinterpret_cast<ImTextureID>(textureView), a, b,
                ImVec2(0, 0), ImVec2(1, 1), Pack(tint));
        }

    private:
        ImVec2 Map(const Jevaing::Vec2& point) const
        {
            return { m_min.x + (point.X + 1.0f) * (m_max.x - m_min.x) * 0.5f,
                m_min.y + (1.0f - point.Y) * (m_max.y - m_min.y) * 0.5f };
        }

        static ImU32 Pack(const Jevaing::Color& color)
        {
            auto byte = [](float value) {
                return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
            };
            return IM_COL32(byte(color.R), byte(color.G), byte(color.B), byte(color.A));
        }

        ImDrawList* m_drawList;
        ImVec2 m_min, m_max;
    };

    class GamePreview3D final : public Jevaing::Graphics3D
    {
    public:
        GamePreview3D(ImDrawList* drawList, ImVec2 minimum, ImVec2 maximum)
            : m_drawList(drawList), m_min(minimum), m_max(maximum) {}

        void SetCamera(const Jevaing::PerspectiveCamera& camera) override
        {
            m_camera = camera;
            m_camera.AspectRatio = (m_max.x - m_min.x) /
                std::max(1.0f, m_max.y - m_min.y);
        }

        void DrawSkybox(const Jevaing::Skybox& skybox) override
        {
            const float dy = m_camera.Target.Y - m_camera.Position.Y;
            const float horizon = std::clamp(0.5f + dy * 0.12f, 0.15f, 0.85f);
            const float middle = m_min.y + (m_max.y - m_min.y) * horizon;
            m_drawList->AddRectFilledMultiColor(m_min, { m_max.x, middle },
                Pack(skybox.Zenith), Pack(skybox.Zenith),
                Pack(skybox.Horizon), Pack(skybox.Horizon));
            m_drawList->AddRectFilledMultiColor({ m_min.x, middle }, m_max,
                Pack(skybox.Horizon), Pack(skybox.Horizon),
                Pack(skybox.Nadir), Pack(skybox.Nadir));
        }

        void DrawCube(const Jevaing::Transform& transform,
            const Jevaing::Color& color) override
        {
            static const Jevaing::Mesh cube = [] {
                Jevaing::Mesh mesh;
                constexpr float positions[8][3] = {
                    {-0.5f,-0.5f,-0.5f}, {0.5f,-0.5f,-0.5f},
                    {0.5f,0.5f,-0.5f}, {-0.5f,0.5f,-0.5f},
                    {-0.5f,-0.5f,0.5f}, {0.5f,-0.5f,0.5f},
                    {0.5f,0.5f,0.5f}, {-0.5f,0.5f,0.5f} };
                for (const auto& p : positions)
                {
                    Jevaing::Vertex3D vertex;
                    vertex.Position = { p[0], p[1], p[2] };
                    mesh.Vertices.push_back(vertex);
                }
                mesh.Indices = { 0,2,1, 0,3,2, 4,5,6, 4,6,7,
                    0,1,5, 0,5,4, 3,7,6, 3,6,2,
                    1,2,6, 1,6,5, 0,4,7, 0,7,3 };
                return mesh;
            }();
            Jevaing::Material material;
            material.BaseColor = color;
            DrawMesh(cube, transform, material);
        }

        void DrawMesh(const Jevaing::Mesh& mesh, const Jevaing::Transform& transform,
            const Jevaing::Material& material) override
        {
            if (mesh.Empty() || m_triangles.size() > 30000) return;
            const Jevaing::Mat4 matrix = transform.ToMatrix() *
                m_camera.GetViewMatrix() * m_camera.GetProjectionMatrix();
            for (size_t i = 0; i + 2 < mesh.Indices.size(); i += 3)
            {
                if (m_triangles.size() >= 30000) break;
                const uint32_t ia = mesh.Indices[i], ib = mesh.Indices[i + 1], ic = mesh.Indices[i + 2];
                if (ia >= mesh.Vertices.size() || ib >= mesh.Vertices.size() || ic >= mesh.Vertices.size()) continue;
                const Jevaing::Vec3 a = mesh.Vertices[ia].Position;
                const Jevaing::Vec3 b = mesh.Vertices[ib].Position;
                const Jevaing::Vec3 c = mesh.Vertices[ic].Position;
                const Jevaing::Vec2 uv = {
                    (mesh.Vertices[ia].UV.X + mesh.Vertices[ib].UV.X + mesh.Vertices[ic].UV.X) / 3.0f,
                    (mesh.Vertices[ia].UV.Y + mesh.Vertices[ib].UV.Y + mesh.Vertices[ic].UV.Y) / 3.0f
                };
                const ClipVertex source[3] = {
                    ToClip(a, matrix), ToClip(b, matrix), ToClip(c, matrix) };
                ClipVertex clipped[4]{};
                int clippedCount = 0;
                for (int edge = 0; edge < 3; ++edge)
                {
                    const ClipVertex& first = source[edge];
                    const ClipVertex& second = source[(edge + 1) % 3];
                    const bool firstVisible = first.W >= m_camera.NearPlane;
                    const bool secondVisible = second.W >= m_camera.NearPlane;
                    if (firstVisible) clipped[clippedCount++] = first;
                    if (firstVisible != secondVisible)
                    {
                        const float t = (m_camera.NearPlane - first.W) /
                            (second.W - first.W);
                        clipped[clippedCount++] = {
                            first.X + (second.X - first.X) * t,
                            first.Y + (second.Y - first.Y) * t,
                            m_camera.NearPlane };
                    }
                }
                if (clippedCount < 3) continue;
                const Jevaing::Vec3 normal = Jevaing::Normalize(Jevaing::Cross(b - a, c - a));
                const float light = std::clamp(0.55f + std::fabs(normal.Y) * 0.25f +
                    std::fabs(normal.X) * 0.1f, 0.4f, 1.0f);
                Jevaing::Color color = material.BaseColor;
                if (mesh.HasUV0 && material.BaseColorTexture &&
                    !material.BaseColorTexture->Empty())
                {
                    const Jevaing::Color textureColor = SampleTexture(
                        *material.BaseColorTexture, uv);
                    color.R *= textureColor.R;
                    color.G *= textureColor.G;
                    color.B *= textureColor.B;
                    color.A *= textureColor.A;
                }
                color.R *= light; color.G *= light; color.B *= light;
                for (int part = 1; part + 1 < clippedCount; ++part)
                {
                    Triangle triangle;
                    Project(clipped[0], triangle.Points[0]);
                    Project(clipped[part], triangle.Points[1]);
                    Project(clipped[part + 1], triangle.Points[2]);
                    triangle.Depth = (clipped[0].W + clipped[part].W +
                        clipped[part + 1].W) / 3.0f;
                    triangle.Color = Pack(color);
                    m_triangles.push_back(triangle);
                }
            }
        }

        void SetDirectionalLight(const Jevaing::DirectionalLight&) override {}

        void Flush()
        {
            std::sort(m_triangles.begin(), m_triangles.end(),
                [](const Triangle& a, const Triangle& b) { return a.Depth > b.Depth; });
            m_drawList->PushClipRect(m_min, m_max, true);
            for (const Triangle& triangle : m_triangles)
                m_drawList->AddTriangleFilled(triangle.Points[0],
                    triangle.Points[1], triangle.Points[2], triangle.Color);
            m_drawList->PopClipRect();
        }

    private:
        struct Triangle
        {
            ImVec2 Points[3];
            float Depth = 0;
            ImU32 Color = 0;
        };

        struct ClipVertex
        {
            float X = 0, Y = 0, W = 0;
        };

        static ClipVertex ToClip(const Jevaing::Vec3& point,
            const Jevaing::Mat4& matrix)
        {
            const float x = point.X * matrix.M[0][0] + point.Y * matrix.M[1][0] +
                point.Z * matrix.M[2][0] + matrix.M[3][0];
            const float y = point.X * matrix.M[0][1] + point.Y * matrix.M[1][1] +
                point.Z * matrix.M[2][1] + matrix.M[3][1];
            const float w = point.X * matrix.M[0][3] + point.Y * matrix.M[1][3] +
                point.Z * matrix.M[2][3] + matrix.M[3][3];
            return { x, y, w };
        }

        void Project(const ClipVertex& point, ImVec2& screen) const
        {
            screen = { m_min.x + (point.X / point.W + 1.0f) * (m_max.x - m_min.x) * 0.5f,
                m_min.y + (1.0f - point.Y / point.W) * (m_max.y - m_min.y) * 0.5f };
        }

        static ImU32 Pack(const Jevaing::Color& color)
        {
            auto byte = [](float value) {
                return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
            };
            return IM_COL32(byte(color.R), byte(color.G), byte(color.B), byte(color.A));
        }

        static Jevaing::Color SampleTexture(
            const Jevaing::Texture2D& texture,
            const Jevaing::Vec2& uv)
        {
            if (texture.Empty() || texture.Channels < 4) return { 1, 1, 1, 1 };
            const float wrappedU = uv.X - std::floor(uv.X);
            const float wrappedV = uv.Y - std::floor(uv.Y);
            const int x = std::clamp(static_cast<int>(wrappedU * texture.Width),
                0, texture.Width - 1);
            const int y = std::clamp(static_cast<int>((1.0f - wrappedV) * texture.Height),
                0, texture.Height - 1);
            const size_t index = static_cast<size_t>((y * texture.Width + x) * texture.Channels);
            if (index + 3 >= texture.Pixels.size()) return { 1, 1, 1, 1 };
            constexpr float scale = 1.0f / 255.0f;
            return {
                texture.Pixels[index] * scale,
                texture.Pixels[index + 1] * scale,
                texture.Pixels[index + 2] * scale,
                texture.Pixels[index + 3] * scale
            };
        }

        ImDrawList* m_drawList;
        ImVec2 m_min, m_max;
        Jevaing::PerspectiveCamera m_camera;
        std::vector<Triangle> m_triangles;
    };

    void RenderGameView()
    {
        if (!ImGui::Begin("Game", &g_editor.ShowGame))
        {
            if (g_editor.GameEmbedded && IsWindow(g_editor.GameWindow))
                ShowWindow(g_editor.GameWindow, SW_HIDE);
            ImGui::End();
            return;
        }

        if (g_editor.PlayingExternal)
        {
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            const ImVec2 available = ImGui::GetContentRegionAvail();
            ImGui::InvisibleButton("GameCanvas", available);
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            drawList->AddRectFilled(origin,
                ImVec2(origin.x + available.x, origin.y + available.y),
                IM_COL32(12, 13, 16, 255));
            float width = available.x;
            float height = width / g_editor.GameAspect;
            if (height > available.y)
            {
                height = available.y;
                width = height * g_editor.GameAspect;
            }
            const ImVec2 frameMin(origin.x + (available.x - width) * 0.5f,
                origin.y + (available.y - height) * 0.5f);
            const ImVec2 frameMax(frameMin.x + width, frameMin.y + height);
            if (width > 8.0f && height > 8.0f)
                PositionEmbeddedGame(frameMin, frameMax);
            if (!g_editor.GameEmbedded)
                drawList->AddText(ImVec2(origin.x + 10.0f, origin.y + 10.0f),
                    IM_COL32(225, 225, 230, 255),
                    g_editor.EmbedAttempted
                        ? "Game opened in a separate window."
                        : "Starting game...");
            ImGui::End();
            return;
        }
        if (!g_editor.PlayMessage.empty())
        {
            ImGui::TextWrapped("%s", g_editor.PlayMessage.c_str());
            ImGui::End();
            return;
        }
        ImGui::TextDisabled(g_editor.Playing ? "Scene simulation" : "Scene preview - Play opens the compiled game");

        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 available = ImGui::GetContentRegionAvail();
        ImGui::InvisibleButton("GameCanvas", available);

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->AddRectFilled(
            origin,
            ImVec2(origin.x + available.x, origin.y + available.y),
            IM_COL32(12, 13, 16, 255)
        );

        const float targetAspect = 16.0f / 9.0f;
        float width = available.x;
        float height = width / targetAspect;
        if (height > available.y)
        {
            height = available.y;
            width = height * targetAspect;
        }

        const ImVec2 frameMin(
            origin.x + (available.x - width) * 0.5f,
            origin.y + (available.y - height) * 0.5f
        );
        const ImVec2 frameMax(frameMin.x + width, frameMin.y + height);
        drawList->AddRectFilled(frameMin, frameMax, IM_COL32(24, 26, 31, 255));
        Jevaing::Scene& scene = ActiveScene();
        if (g_projectMode == EditorProjectMode::TwoD)
        {
            drawList->PushClipRect(frameMin, frameMax, true);
            GamePreview2D preview(drawList, frameMin, frameMax);
            scene.Render(preview);
            drawList->PopClipRect();
            if (scene.GetEntities().empty())
                drawList->AddText(ImVec2(frameMin.x + 12.0f, frameMin.y + 12.0f),
                    IM_COL32(215, 220, 230, 255), "Press Play to run the game's C++ visuals.");
            drawList->AddRect(frameMin, frameMax, IM_COL32(75, 82, 94, 255));
            if (g_editor.Playing && g_editor.Paused)
                drawList->AddText(ImVec2(frameMin.x + 8.0f, frameMin.y + 8.0f),
                    IM_COL32(255, 210, 75, 255), "Paused");
            ImGui::End();
            return;
        }
        GamePreview3D preview(drawList, frameMin, frameMax);
        scene.Render(preview);
        preview.Flush();
        drawList->PushClipRect(frameMin, frameMax, true);
        GamePreview2D overlayPreview(drawList, frameMin, frameMax);
        scene.Render(overlayPreview);
        drawList->PopClipRect();
        drawList->AddRect(frameMin, frameMax, IM_COL32(75, 82, 94, 255));

        if (g_editor.Playing && g_editor.Paused)
        {
            drawList->AddText(
                ImVec2(frameMin.x + 8.0f, frameMin.y + 8.0f),
                IM_COL32(255, 210, 75, 255),
                "Paused"
            );
        }

        ImGui::End();
    }

    std::string LowerExtension(const std::filesystem::path& path)
    {
        std::string extension = path.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c)
        {
            return static_cast<char>(std::tolower(c));
        });
        return extension;
    }

    bool IsKnownProjectFile(const std::filesystem::path& path)
    {
        const std::string extension = LowerExtension(path);
        return
            extension == ".scene" ||
            extension == ".cpp" ||
            extension == ".c" ||
            extension == ".h" ||
            extension == ".hpp" ||
            extension == ".glb" ||
            extension == ".gltf" ||
            extension == ".fbx" ||
            extension == ".png" ||
            extension == ".jpg" ||
            extension == ".jpeg";
    }

    bool WriteProjectTextFile(const std::filesystem::path& path, const std::string& text)
    {
        if (std::filesystem::exists(path))
        {
            Jevaing::Internal::Logger::Warning("File already exists: " + path.string());
            return false;
        }

        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;
        std::ofstream file(path);
        if (!file)
        {
            Jevaing::Internal::Logger::Error("Failed to create file: " + path.string());
            return false;
        }

        file << text;
        if (!file) return false;
        Jevaing::Internal::Logger::Info("Created file: " + path.string());
        return true;
    }

    std::vector<std::filesystem::directory_entry> ProjectEntries(
        const std::filesystem::path& directory)
    {
        std::vector<std::filesystem::directory_entry> entries;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(directory, ec), end;
             !ec && it != end; it.increment(ec))
        {
            if (it->is_symlink(ec) || ec) continue;
            if (it->path().filename() == ".keep") continue;
            entries.push_back(*it);
        }
        std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b)
        {
            std::error_code ea, eb;
            const bool da = a.is_directory(ea), db = b.is_directory(eb);
            if (da != db) return da;
            return LowerName(a.path().filename().string()) <
                LowerName(b.path().filename().string());
        });
        return entries;
    }

    void RenderFolderNode(const std::filesystem::path& path, bool root = false)
    {
        const std::string id = path.string();
        ImGui::PushID(id.c_str());
        if (ID3D11ShaderResourceView* folderIcon =
            GetEditorSvgIcon(EditorIconPath("folder.svg")))
        {
            ImGui::Image(reinterpret_cast<ImTextureID>(folderIcon), ImVec2(16.0f, 16.0f));
            ImGui::SameLine();
        }
        const bool selected = g_editor.ProjectSelectedDirectory == path.string();
        ImGuiTreeNodeFlags flags =
            ImGuiTreeNodeFlags_OpenOnArrow |
            ImGuiTreeNodeFlags_SpanAvailWidth;
        if (root) flags |= ImGuiTreeNodeFlags_DefaultOpen;
        if (selected)
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        const bool open = ImGui::TreeNodeEx(path.filename().string().c_str(), flags);
        if (ImGui::IsItemClicked())
        {
            g_editor.ProjectSelectedDirectory = path.string();
        }

        if (open)
        {
            for (const auto& entry : ProjectEntries(path))
            {
                if (entry.is_directory())
                {
                    RenderFolderNode(entry.path());
                }
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }

    void CreateProjectAssetFromMenu(const std::filesystem::path& directory)
    {
        const char* names[] = { "NewScript.cpp", "NewModule.c", "NewHeader.h", "NewFolder" };
        const char* labels[] = { "C++ Script", "C Source", "Header", "Folder" };
        for (int kind = 0; kind < 4; ++kind)
            if (ImGui::MenuItem(labels[kind]))
            {
                g_editor.NewAssetKind = kind;
                g_editor.NewAssetName = names[kind];
                g_editor.NewAssetDirectory = directory.string();
                g_editor.NewAssetError.clear();
                g_editor.OpenNewAssetDialog = true;
            }
    }

    void RenderNewAssetDialog()
    {
        if (!ImGui::BeginPopupModal("Name new asset", nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) return;
        ImGui::TextUnformatted("Name");
        ImGui::SetNextItemWidth(320.0f);
        const bool enter = ImGui::InputText("##NewAssetName", &g_editor.NewAssetName,
            ImGuiInputTextFlags_EnterReturnsTrue);
        if (!g_editor.NewAssetError.empty())
            ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.38f, 1.0f), "%s",
                g_editor.NewAssetError.c_str());
        if (ImGui::Button("Create") || enter)
        {
            const std::filesystem::path name(g_editor.NewAssetName);
            const std::string filename = name.filename().string();
            const char* extensions[] = { ".cpp", ".c", ".h", "" };
            if (name.empty() || name.has_parent_path() || filename == "." ||
                filename == ".." || filename.find_first_of("<>:\"/\\|?*") != std::string::npos ||
                (g_editor.NewAssetKind != 3 && name.extension() != extensions[g_editor.NewAssetKind]))
                g_editor.NewAssetError = "Use a valid name with the expected extension.";
            else
            {
                const std::filesystem::path path =
                    std::filesystem::path(g_editor.NewAssetDirectory) / name;
                std::error_code ec;
                const auto projectRoot = std::filesystem::weakly_canonical(
                    g_editor.Project.ProjectDirectory, ec);
                const auto parent = std::filesystem::weakly_canonical(path.parent_path(), ec);
                const auto relativeParent = parent.lexically_relative(projectRoot);
                if (ec || relativeParent.empty() || *relativeParent.begin() == "..")
                    g_editor.NewAssetError = "Select a folder inside the project.";
                else if (std::filesystem::exists(path))
                    g_editor.NewAssetError = "An asset with that name already exists.";
                else
                {
                    bool created = false;
                    if (g_editor.NewAssetKind == 3)
                        created = std::filesystem::create_directory(path, ec) && !ec;
                    else if (g_editor.NewAssetKind == 0)
                    {
                        const std::string scriptPath = path.lexically_relative(
                            g_editor.Project.ProjectDirectory).generic_string();
                        created = WriteProjectTextFile(path,
                            "#include <Jevaing/Jevaing.h>\n\nnamespace {\n"
                            "void Update(Jevaing::Scene& scene, Jevaing::EntityId entityId, double deltaTime)\n"
                            "{\n    auto* entity = scene.FindEntity(entityId);\n"
                            "    if (!entity) return;\n    (void)deltaTime;\n"
                            "    // Example: entity->Transform.LocalTransform.Position.X += static_cast<float>(deltaTime);\n"
                            "}\n\nstruct Registration { Registration() { Jevaing::RegisterScript(\"" +
                            scriptPath + "\", Update); } };\nRegistration registration;\n}\n");
                    }
                    else if (g_editor.NewAssetKind == 1)
                        created = WriteProjectTextFile(path, "void game_tick(float delta_time)\n{\n    (void)delta_time;\n}\n");
                    else
                        created = WriteProjectTextFile(path, "#pragma once\n");
                    if (created)
                    {
                        g_editor.ProjectSelectedDirectory = path.parent_path().string();
                        g_editor.ProjectSelectedAsset = path.string();
                        ImGui::CloseCurrentPopup();
                    }
                    else
                        g_editor.NewAssetError = ec ? ec.message() : "Could not create the asset.";
                }
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    void RenderProject()
    {
        if (!ImGui::Begin("Project", &g_editor.ShowProject))
        {
            ImGui::End();
            return;
        }

        if (!g_editor.HasProject)
        {
            ImGui::TextUnformatted("No project open.");
            ImGui::End();
            return;
        }

        const std::filesystem::path projectDir = g_editor.Project.ProjectDirectory;
        if (g_editor.ProjectSelectedDirectory.empty())
        {
            g_editor.ProjectSelectedDirectory =
                (projectDir / g_editor.Project.AssetRoot).string();
        }

        const std::filesystem::path selectedDir = g_editor.ProjectSelectedDirectory;
        if (ImGui::Button("Create +")) ImGui::OpenPopup("ProjectCreateMenu");
        if (ImGui::BeginPopup("ProjectCreateMenu"))
        {
            CreateProjectAssetFromMenu(selectedDir);
            ImGui::EndPopup();
        }
        if (g_editor.OpenNewAssetDialog)
        {
            ImGui::OpenPopup("Name new asset");
            g_editor.OpenNewAssetDialog = false;
        }
        RenderNewAssetDialog();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(std::min(300.0f, ImGui::GetContentRegionAvail().x * 0.5f));
        ImGui::InputTextWithHint("##ProjectSearch", "Search assets", &g_editor.ProjectSearch);
        ImGui::SameLine();
        ImGui::TextDisabled("%s", g_editor.Project.Name.c_str());

        std::error_code pathError;
        const std::filesystem::path relative = std::filesystem::relative(selectedDir, projectDir, pathError);
        std::filesystem::path crumb = projectDir;
        if (ImGui::SmallButton("Project"))
        {
            g_editor.ProjectSelectedDirectory = projectDir.string();
            g_editor.ProjectSelectedAsset.clear();
        }
        if (!pathError)
        {
            for (const auto& part : relative)
            {
                if (part == ".") continue;
                crumb /= part;
                ImGui::SameLine(); ImGui::TextDisabled(">"); ImGui::SameLine();
                const std::string label = part.string();
                ImGui::PushID(crumb.string().c_str());
                if (ImGui::SmallButton(label.c_str()))
                {
                    g_editor.ProjectSelectedDirectory = crumb.string();
                    g_editor.ProjectSelectedAsset.clear();
                }
                ImGui::PopID();
            }
        }
        ImGui::Separator();

        const float footerHeight = ImGui::GetFrameHeightWithSpacing() * 2.0f + 8.0f;
        const float paneHeight = std::max(80.0f, ImGui::GetContentRegionAvail().y - footerHeight);
        if (ImGui::BeginTable("ProjectSplit", 2,
            ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV,
            ImVec2(0.0f, paneHeight)))
        {
            ImGui::TableSetupColumn("Folders", ImGuiTableColumnFlags_WidthFixed, 210.0f);
            ImGui::TableSetupColumn("Assets");
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            const std::filesystem::path roots[] =
            {
                projectDir / g_editor.Project.AssetRoot,
                projectDir / g_editor.Project.SceneRoot,
                projectDir / "Source"
            };
            ImGui::BeginChild("ProjectFolders", ImVec2(0.0f, paneHeight - 8.0f));
            for (const std::filesystem::path& root : roots)
            {
                if (std::filesystem::exists(root))
                {
                    RenderFolderNode(root, true);
                }
            }
            ImGui::EndChild();

            ImGui::TableSetColumnIndex(1);
            ImGui::BeginChild("ProjectAssets", ImVec2(0.0f, paneHeight - 8.0f));
            if (std::filesystem::is_directory(selectedDir))
            {
                if (ImGui::BeginPopupContextWindow("ProjectCreatePopup",
                    ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
                {
                    if (ImGui::BeginMenu("Create"))
                    {
                        CreateProjectAssetFromMenu(selectedDir);
                        ImGui::EndMenu();
                    }
                    ImGui::EndPopup();
                }
                std::vector<std::filesystem::directory_entry> visible;
                if (g_editor.ProjectSearch.empty())
                    visible = ProjectEntries(selectedDir);
                else
                {
                    const std::string query = LowerName(g_editor.ProjectSearch);
                    for (const std::filesystem::path& root : roots)
                    {
                        std::error_code ec;
                        if (!std::filesystem::exists(root, ec)) continue;
                        for (std::filesystem::recursive_directory_iterator it(root, ec), end;
                             !ec && it != end && visible.size() < 5000; it.increment(ec))
                        {
                            if (it->is_symlink(ec))
                            {
                                it.disable_recursion_pending();
                                continue;
                            }
                            if (LowerName(it->path().filename().string()).find(query) != std::string::npos)
                                visible.push_back(*it);
                        }
                    }
                }

                const float tile = g_editor.ProjectTileSize;
                const int columns = std::max(1, static_cast<int>(
                    ImGui::GetContentRegionAvail().x / (tile + 12.0f)));
                if (ImGui::BeginTable("AssetGrid", columns, ImGuiTableFlags_SizingFixedFit))
                {
                    for (const auto& entry : visible)
                    {
                        std::error_code ec;
                        const bool folder = entry.is_directory(ec);
                        if (ec || (!folder && !entry.is_regular_file(ec))) continue;
                        ImGui::TableNextColumn();
                        const std::string path = entry.path().string();
                        const std::string name = entry.path().filename().string();
                        ImGui::PushID(path.c_str());
                        const ImVec2 top = ImGui::GetCursorScreenPos();
                        ImGui::InvisibleButton("AssetTile", ImVec2(tile, tile + 18.0f));
                        if (entry.path().extension() == ".cpp" &&
                            ImGui::IsItemClicked(ImGuiMouseButton_Left))
                        {
                            g_editor.ProjectDragCandidate = path;
                            g_editor.ProjectDragOrigin = ImGui::GetMousePos();
                        }
                        if (entry.path().extension() == ".cpp" &&
                            ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
                        {
                            ImGui::SetDragDropPayload("JEVAING_CPP_SCRIPT", path.c_str(),
                                path.size() + 1);
                            ImGui::Text("Attach %s", name.c_str());
                            ImGui::EndDragDropSource();
                        }
                        const bool selected = g_editor.ProjectSelectedAsset == path;
                        const bool hovered = ImGui::IsItemHovered();
                        ImDrawList* draw = ImGui::GetWindowDrawList();
                        const ImVec2 end(top.x + tile, top.y + tile + 18.0f);
                        if (selected || hovered)
                            draw->AddRectFilled(top, end,
                                selected ? IM_COL32(49, 91, 127, 255) : IM_COL32(65, 68, 72, 255), 3.0f);
                        const std::string extension = LowerExtension(entry.path());
                        const ImU32 icon = folder ? IM_COL32(219, 181, 104, 255) :
                            extension == ".scene" ? IM_COL32(91, 178, 212, 255) :
                            extension == ".cpp" || extension == ".h" || extension == ".c" ?
                                IM_COL32(149, 153, 216, 255) :
                            extension == ".png" || extension == ".jpg" ?
                                IM_COL32(199, 147, 105, 255) : IM_COL32(155, 160, 166, 255);
                        const float iconLeft = top.x + tile * .28f;
                        const float iconTop = top.y + 12.0f;
                        const bool imageAsset = extension == ".png" || extension == ".jpg" ||
                            extension == ".jpeg" || extension == ".bmp" || extension == ".tga";
                        ID3D11ShaderResourceView* thumbnailView = nullptr;
                        std::shared_ptr<const Jevaing::Texture2D> thumbnail;
                        if (!folder && imageAsset)
                        {
                            thumbnail = Jevaing::Assets::LoadTexture2D(path);
                            thumbnailView = GetEditorTextureView(thumbnail);
                        }
                        if (folder)
                            thumbnailView = GetEditorSvgIcon(EditorIconPath("folder.svg"));
                        else if (extension == ".svg")
                            thumbnailView = GetEditorSvgIcon(entry.path());
                        if (thumbnailView)
                        {
                            const float maximum = tile * 0.66f;
                            const float aspect = thumbnail && thumbnail->Height > 0
                                ? static_cast<float>(thumbnail->Width) / thumbnail->Height : 1.0f;
                            const float width = aspect >= 1.0f ? maximum : maximum * aspect;
                            const float height = aspect >= 1.0f ? maximum / aspect : maximum;
                            const ImVec2 imageMin(top.x + (tile - width) * 0.5f,
                                top.y + 5.0f + (maximum - height) * 0.5f);
                            draw->AddImage(reinterpret_cast<ImTextureID>(thumbnailView), imageMin,
                                ImVec2(imageMin.x + width, imageMin.y + height));
                        }
                        else
                            draw->AddRectFilled(ImVec2(iconLeft, iconTop),
                                ImVec2(iconLeft + tile * .44f, iconTop + tile * .42f), icon, 3.0f);
                        if (folder && !thumbnailView)
                            draw->AddRectFilled(ImVec2(iconLeft, iconTop - 5.0f),
                                ImVec2(iconLeft + tile * .23f, iconTop + 3.0f), icon, 2.0f);
                        std::string shortName = name;
                        while (shortName.size() > 3 &&
                            ImGui::CalcTextSize(shortName.c_str()).x > tile - 8.0f)
                            shortName.pop_back();
                        if (shortName != name) shortName += "...";
                        draw->AddText(ImVec2(top.x + 4.0f, top.y + tile - 4.0f),
                            IM_COL32(225, 229, 232, 255), shortName.c_str());
                        if (hovered)
                        {
                            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                                g_editor.ProjectSelectedAsset = path;
                            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                            {
                                if (folder)
                                {
                                    g_editor.ProjectSelectedDirectory = path;
                                    g_editor.ProjectSelectedAsset.clear();
                                    g_editor.ProjectSearch.clear();
                                }
                                else if (extension == ".scene")
                                    RequestPendingAction(PendingEditorAction::LoadScene, path);
                                else if (entry.path().filename() == "jevaing.project")
                                    RequestPendingAction(PendingEditorAction::LoadProject, path);
                                else
                                {
                                    const auto widePath = entry.path().wstring();
                                    const auto result = reinterpret_cast<intptr_t>(ShellExecuteW(
                                        g_hwnd, L"open", widePath.c_str(), nullptr, nullptr,
                                        SW_SHOWNORMAL));
                                    if (result <= 32)
                                        Jevaing::Internal::Logger::Error(
                                            "Could not open file with its default application: " + path);
                                }
                            }
                            ImGui::SetTooltip("%s", path.c_str());
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
            }
            ImGui::EndChild();
            ImGui::EndTable();
        }

        ImGui::SetNextItemWidth(120.0f);
        ImGui::SliderFloat("Icon size", &g_editor.ProjectTileSize, 62.0f, 124.0f, "%.0f");
        ImGui::SameLine();
        ImGui::TextDisabled("%s", g_editor.ProjectSelectedAsset.empty()
            ? ToRelativeScenePath(g_editor.ProjectSelectedDirectory).c_str()
            : ToRelativeScenePath(g_editor.ProjectSelectedAsset).c_str());

        ImGui::End();
    }

    void RenderConsole()
    {
        ImGui::Begin("Console", &g_editor.ShowConsole);
        if (ImGui::Button("Clear"))
        {
            g_editor.Console.clear();
        }
        ImGui::SameLine();
        ImGui::Checkbox("Info", &g_editor.ShowInfoLogs);
        ImGui::SameLine();
        ImGui::Checkbox("Warning", &g_editor.ShowWarningLogs);
        ImGui::SameLine();
        ImGui::Checkbox("Error", &g_editor.ShowErrorLogs);
        ImGui::Separator();

        for (const ConsoleEntry& entry : g_editor.Console)
        {
            const bool visible =
                (entry.Level == Jevaing::Internal::LogLevel::Info && g_editor.ShowInfoLogs) ||
                (entry.Level == Jevaing::Internal::LogLevel::Warning && g_editor.ShowWarningLogs) ||
                (entry.Level == Jevaing::Internal::LogLevel::Error && g_editor.ShowErrorLogs);

            if (!visible)
            {
                continue;
            }

            ImVec4 color(0.82f, 0.86f, 0.9f, 1.0f);
            if (entry.Level == Jevaing::Internal::LogLevel::Warning)
            {
                color = ImVec4(1.0f, 0.82f, 0.32f, 1.0f);
            }
            else if (entry.Level == Jevaing::Internal::LogLevel::Error)
            {
                color = ImVec4(1.0f, 0.36f, 0.36f, 1.0f);
            }

            ImGui::TextColored(color, "%s", entry.Message.c_str());
        }

        ImGui::End();
    }

    void RenderBuildSettings()
    {
        ImGui::Begin("Build Settings", &g_editor.ShowBuildSettings);
        ImGui::TextUnformatted("Scenes in Build");
        if (g_editor.HasProject)
        {
            std::error_code scanError;
            const std::filesystem::path sceneRoot = Jevaing::Project::ResolvePath(
                g_editor.Project, g_editor.Project.SceneRoot);
            for (std::filesystem::recursive_directory_iterator it(sceneRoot, scanError), end;
                 !scanError && it != end; it.increment(scanError))
            {
                if (it->is_symlink() || !it->is_regular_file() || it->path().extension() != ".scene")
                    continue;
                const std::string scene = std::filesystem::relative(
                    it->path(), g_editor.Project.ProjectDirectory, scanError).generic_string();
                if (scanError) break;
                auto& selected = g_editor.BuildSettings.ScenesInBuild;
                bool enabled = std::find(selected.begin(), selected.end(), scene) != selected.end();
                const bool startup = g_editor.BuildSettings.StartupScene == scene;
                if (startup) ImGui::BeginDisabled();
                if (ImGui::Checkbox(scene.c_str(), &enabled))
                {
                    if (enabled) selected.push_back(scene);
                    else selected.erase(std::remove(selected.begin(), selected.end(), scene), selected.end());
                }
                if (startup) ImGui::EndDisabled();
                if (enabled)
                {
                    ImGui::SameLine();
                    if (ImGui::RadioButton(("Startup##" + scene).c_str(), startup))
                        g_editor.BuildSettings.StartupScene = scene;
                }
            }
            if (scanError) ImGui::TextUnformatted("Cannot scan scene directory.");
        }

        ImGui::SeparatorText("Target");
        int projectMode = g_projectMode == EditorProjectMode::ThreeD ? 1 : 0;
        if (ImGui::Combo("Project Mode", &projectMode, "2D\0 3D\0"))
        {
            g_projectMode =
                projectMode == 0
                    ? EditorProjectMode::TwoD
                    : EditorProjectMode::ThreeD;
        }

        for (const Jevaing::Internal::BuildTargetInfo& target : Jevaing::Internal::GetBuildTargetInfo())
        {
            const bool selected = g_editor.BuildSettings.Target == target.Target;
            std::string label = target.DisplayName;
            if (target.Experimental)
            {
                label += " [Experimental]";
            }
            if (!target.Available)
            {
                label += " [Unavailable]";
            }

            if (ImGui::RadioButton(label.c_str(), selected))
            {
                g_editor.BuildSettings.Target = target.Target;
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", target.Reason.c_str());
            }
        }

        int config = g_editor.BuildSettings.Configuration == Jevaing::Internal::BuildConfiguration::Debug ? 0 : 1;
        if (ImGui::Combo("Configuration", &config, "Debug\0Release\0"))
        {
            g_editor.BuildSettings.Configuration =
                config == 0
                    ? Jevaing::Internal::BuildConfiguration::Debug
                    : Jevaing::Internal::BuildConfiguration::Release;
        }

        ImGui::InputText("Output", &g_editor.BuildSettings.OutputDirectory);
        ImGui::Checkbox("Trust this project's CMake build scripts", &g_editor.BuildSettings.TrustProjectBuildScripts);

        ImGui::BeginDisabled(g_editor.PlayBuildPending);
        if (ImGui::Button("Build"))
        {
            if (!g_editor.HasProject)
            {
                Jevaing::Internal::Logger::Error("No project open.");
            }
            else if (g_editor.BuildSettings.Target == Jevaing::Internal::BuildTarget::WindowsDesktopX64)
            {
                const Jevaing::Internal::BuildResult result =
                    Jevaing::Internal::BuildWindowsDesktop(
                        g_editor.Project,
                        g_editor.BuildSettings,
                        false
                    );
                const std::string message =
                    result.Message + (result.OutputPath.empty() ? "" : " Output: " + result.OutputPath);
                if (result.Success)
                {
                    Jevaing::Internal::Logger::Info(message);
                }
                else
                {
                    Jevaing::Internal::Logger::Error(message);
                }
            }
            else
            {
                Jevaing::Internal::Logger::Warning("Selected target is not buildable from the editor in this pass.");
            }
        }

        ImGui::SameLine();
        if (ImGui::Button("Build & Run"))
        {
            if (g_editor.HasProject && g_editor.BuildSettings.Target == Jevaing::Internal::BuildTarget::WindowsDesktopX64)
            {
                Jevaing::Internal::BuildWindowsDesktop(g_editor.Project, g_editor.BuildSettings, true);
            }
            else
            {
                Jevaing::Internal::Logger::Warning("Build & Run is implemented only for Windows Desktop x64.");
            }
        }
        ImGui::EndDisabled();

        ImGui::End();
    }

    void RenderMainMenu()
    {
        if (ImGui::BeginMainMenuBar())
        {
            if (ImGui::BeginMenu("File"))
            {
                if (ImGui::MenuItem("Save", "Ctrl+S"))
                {
                    SaveScene();
                }
                if (ImGui::MenuItem("Close Project", nullptr, false, g_editor.HasProject))
                {
                    RequestPendingAction(PendingEditorAction::CloseProject);
                }
                if (ImGui::MenuItem("Stop Play Mode", nullptr, false, g_editor.Playing))
                {
                    StopPlayMode();
                }
                if (ImGui::MenuItem("Exit"))
                {
                    RequestPendingAction(PendingEditorAction::Exit);
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Edit"))
            {
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("GameObject"))
            {
                if (ImGui::MenuItem("Create Empty", nullptr, false, g_editor.HasProject))
                {
                    g_editor.SelectedEntity = EditableScene().CreateEntity("Entity");
                    if (!g_editor.Playing)
                    {
                        MarkSceneChanged();
                    }
                }
                if (ImGui::MenuItem("Camera", nullptr, false, g_editor.HasProject))
                {
                    Jevaing::Scene& scene = EditableScene();
                    const Jevaing::EntityId id = scene.CreateEntity("Camera");
                    Jevaing::SceneEntity* camera = scene.FindEntity(id);
                    if (camera)
                    {
                        bool hasPrimary = false;
                        for (const auto& candidate : scene.GetEntities())
                            if (candidate.Id != id && candidate.Camera &&
                                candidate.Camera->Primary) hasPrimary = true;
                        camera->Camera = Jevaing::CameraComponent{};
                        camera->Camera->Primary = !hasPrimary;
                        const float yaw = g_editor.SceneViewYaw;
                        const float pitch = g_editor.SceneViewPitch;
                        camera->Transform.LocalTransform.Position =
                            g_editor.SceneViewPosition - Jevaing::Vec3{
                                std::sin(yaw) * std::cos(pitch), std::sin(pitch),
                                std::cos(yaw) * std::cos(pitch) } * 8.0f;
                        camera->Transform.LocalTransform.Rotation = { -pitch, yaw, 0.0f };
                        g_editor.SelectedEntity = id;
                        MarkSceneChanged();
                    }
                }
                if (ImGui::BeginMenu("3D Object", g_editor.HasProject))
                {
                    if (ImGui::MenuItem("Cube")) CreatePrimitive(EditorPrimitive::Cube);
                    if (ImGui::MenuItem("Sphere")) CreatePrimitive(EditorPrimitive::Sphere);
                    if (ImGui::MenuItem("Capsule")) CreatePrimitive(EditorPrimitive::Capsule);
                    if (ImGui::MenuItem("Cylinder")) CreatePrimitive(EditorPrimitive::Cylinder);
                    if (ImGui::MenuItem("Plane")) CreatePrimitive(EditorPrimitive::Plane);
                    if (ImGui::MenuItem("Quad")) CreatePrimitive(EditorPrimitive::Quad);
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("2D Object", g_editor.HasProject))
                {
                    if (ImGui::MenuItem("Sprite")) CreatePrimitive(EditorPrimitive::Sprite2D);
                    if (ImGui::MenuItem("Circle")) CreatePrimitive(EditorPrimitive::Circle2D);
                    if (ImGui::MenuItem("Quad")) CreatePrimitive(EditorPrimitive::Sprite2D);
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("UI", g_editor.HasProject))
                {
                    if (ImGui::MenuItem("Canvas")) CreatePrimitive(EditorPrimitive::Canvas);
                    if (ImGui::MenuItem("Image")) CreatePrimitive(EditorPrimitive::UIImage);
                    if (ImGui::MenuItem("Button")) CreatePrimitive(EditorPrimitive::UIButton);
                    if (ImGui::MenuItem("Text")) CreatePrimitive(EditorPrimitive::UIText);
                    ImGui::EndMenu();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Assets"))
            {
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Build"))
            {
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Windows"))
            {
                ImGui::MenuItem("Project Browser", nullptr, &g_editor.ShowProjectBrowser);
                ImGui::MenuItem("Hierarchy", nullptr, &g_editor.ShowHierarchy);
                ImGui::MenuItem("Scene", nullptr, &g_editor.ShowScene);
                ImGui::MenuItem("Game", nullptr, &g_editor.ShowGame);
                ImGui::MenuItem("Inspector", nullptr, &g_editor.ShowInspector);
                ImGui::MenuItem("Project", nullptr, &g_editor.ShowProject);
                ImGui::MenuItem("Console", nullptr, &g_editor.ShowConsole);
                ImGui::MenuItem("Build Settings", nullptr, &g_editor.ShowBuildSettings);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Help"))
            {
                ImGui::EndMenu();
            }

            ImGui::SetCursorPosX(ImGui::GetWindowWidth() * 0.5f - 94.0f);
            if (g_editor.PlayBuildPending)
            {
                ImGui::TextDisabled("Compiling...");
                ImGui::SameLine();
                if (ImGui::Button("Cancel Play"))
                {
                    g_editor.PlayBuildCanceled = true;
                    g_editor.PlayMessage = "Play canceled. Compilation will finish in the background.";
                }
            }
            else if (!g_editor.Playing)
            {
                if (ImGui::Button("Play"))
                {
                    StartPlayMode();
                }
                ImGui::SameLine();
                if (ImGui::Button("Simulate Scene"))
                {
                    StartSceneSimulation();
                }
            }
            else if (g_editor.PlayingExternal)
            {
                if (ImGui::Button("Stop")) StopPlayMode();
            }
            else
            {
                if (ImGui::Button(g_editor.Paused ? "Resume" : "Pause"))
                {
                    g_editor.Paused = !g_editor.Paused;
                }
                ImGui::SameLine();
                if (ImGui::Button("Step"))
                {
                    g_editor.StepRequested = true;
                    g_editor.Paused = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Stop"))
                {
                    StopPlayMode();
                }
            }

            ImGui::EndMainMenuBar();
        }
    }

    void RenderStatusBar()
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - 24.0f));
        ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, 24.0f));
        ImGui::Begin(
            "StatusBar",
            nullptr,
            ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoSavedSettings
        );
        ImGui::Text(
            "%s | %s%s | %s | %s",
            g_editor.HasProject ? g_editor.Project.Name.c_str() : "No Project",
            g_editor.CurrentScenePath.empty() ? "No Scene" : ToRelativeScenePath(g_editor.CurrentScenePath).c_str(),
            g_editor.DirtyScene ? " *" : "",
            g_editor.Playing
                ? (g_editor.Paused ? "PAUSED" : "PLAY")
                : "EDIT",
            Jevaing::Internal::BuildTargetToString(g_editor.BuildSettings.Target)
        );
        ImGui::End();
    }

    void RenderUnsavedChangesModal()
    {
        if (g_editor.RequestUnsavedPopup)
        {
            ImGui::OpenPopup("Unsaved Changes");
            g_editor.RequestUnsavedPopup = false;
        }

        bool executeAction = false;
        if (ImGui::BeginPopupModal(
            "Unsaved Changes",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize
        ))
        {
            ImGui::TextUnformatted("The current scene has unsaved changes.");
            ImGui::Separator();

            if (ImGui::Button("Save"))
            {
                SaveScene();
                if (!g_editor.DirtyScene)
                {
                    executeAction = true;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::SameLine();

            if (ImGui::Button("Discard"))
            {
                g_editor.DirtyScene = false;
                executeAction = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();

            if (ImGui::Button("Cancel"))
            {
                g_pendingAction = PendingEditorAction::None;
                g_editor.PendingPath.clear();
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        if (executeAction)
        {
            ExecutePendingAction();
        }
    }

    void UpdatePlaySimulation(double deltaTime)
    {
        if (!g_editor.Playing)
        {
            return;
        }

        if (g_editor.PlayingExternal)
        {
            if (g_editor.GameProcess &&
                WaitForSingleObject(g_editor.GameProcess, 0) == WAIT_OBJECT_0)
            {
                DWORD exitCode = 0;
                GetExitCodeProcess(g_editor.GameProcess, &exitCode);
                StopPlayMode();
                if (exitCode != 0)
                    Jevaing::Internal::Logger::Warning("Game exited with code " + std::to_string(exitCode));
            }
            return;
        }

        if (!g_editor.Paused || g_editor.StepRequested)
        {
            g_editor.PlayScene.Update(deltaTime);
            g_editor.StepRequested = false;
        }
    }

    void RenderEditor(double deltaTime)
    {
        FinishPlayBuild();
        if (g_editor.HasProject && ImGui::GetIO().KeyCtrl &&
            !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_S))
            SaveScene();
        RenderMainMenu();

        static bool layoutInitialized = false;
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const ImGuiID dockspace = ImHashStr("JevaingWorkspace");
        if (!layoutInitialized)
        {
            ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspace);
            if (!node || !node->IsSplitNode())
            {
                ImGui::DockBuilderRemoveNode(dockspace);
                ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
                ImGui::DockBuilderSetNodeSize(dockspace, viewport->Size);
                ImGuiID center = dockspace, left = 0, right = 0, bottom = 0;
                ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.19f, &left, &center);
                ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.25f, &right, &center);
                ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.26f, &bottom, &center);
                ImGui::DockBuilderDockWindow("Project Browser", center);
                ImGui::DockBuilderDockWindow("Hierarchy", left);
                ImGui::DockBuilderDockWindow("Game", center);
                ImGui::DockBuilderDockWindow("Scene", center);
                ImGui::DockBuilderDockWindow("Build Settings", right);
                ImGui::DockBuilderDockWindow("Inspector", right);
                ImGui::DockBuilderDockWindow("Console", bottom);
                ImGui::DockBuilderDockWindow("Project", bottom);
                ImGui::DockBuilderFinish(dockspace);
            }
            layoutInitialized = true;
        }
        ImGui::DockSpaceOverViewport(dockspace, viewport);
        RenderUnsavedChangesModal();

        if (!g_editor.HasProject)
        {
            if (g_editor.ShowProjectBrowser)
            {
                RenderProjectBrowser();
            }
            if (g_editor.ShowConsole)
            {
                RenderConsole();
            }
            RenderStatusBar();
            return;
        }

        UpdatePlaySimulation(deltaTime);

        if (g_editor.ShowHierarchy)
        {
            RenderHierarchy();
        }
        if (g_editor.ShowScene)
        {
            RenderSceneView();
        }
        if (g_editor.ShowGame)
        {
            RenderGameView();
        }
        else if (g_editor.GameEmbedded && IsWindow(g_editor.GameWindow))
        {
            ShowWindow(g_editor.GameWindow, SW_HIDE);
        }
        if (g_editor.ShowInspector)
        {
            RenderInspector();
        }
        if (g_editor.ShowProject)
        {
            RenderProject();
        }
        if (g_editor.ShowConsole)
        {
            RenderConsole();
        }
        if (g_editor.ShowBuildSettings)
        {
            RenderBuildSettings();
        }
        RenderStatusBar();
    }

    int RunEditor(const std::string& initialProject = {})
    {
        wchar_t documents[MAX_PATH] = {};
        const DWORD profileLength = GetEnvironmentVariableW(
            L"USERPROFILE", documents, MAX_PATH);
        const std::filesystem::path preferred = profileLength > 0 &&
            profileLength < MAX_PATH
            ? std::filesystem::path(documents) / "Documents"
            : std::filesystem::path{};
        g_editor.NewProjectLocation =
            (std::filesystem::is_directory(preferred) ? preferred :
                (profileLength > 0 && profileLength < MAX_PATH
                    ? std::filesystem::path(documents)
                    : std::filesystem::current_path())).string();
        LoadRecentProjects();
        Jevaing::Internal::Logger::SetSink(AddConsoleLog);
        Jevaing::Internal::Logger::Info("JevaingEditor initialized.");

        WNDCLASSEXW wc =
        {
            sizeof(WNDCLASSEXW),
            CS_CLASSDC,
            WndProc,
            0L,
            0L,
            GetModuleHandle(nullptr),
            nullptr,
            nullptr,
            nullptr,
            nullptr,
            L"JevaingEditor",
            nullptr
        };
        RegisterClassExW(&wc);

        HWND hwnd =
            CreateWindowW(
                wc.lpszClassName,
                L"JevaingEditor 0.0.14",
                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                100,
                100,
                1440,
                900,
                nullptr,
                nullptr,
                wc.hInstance,
                nullptr
            );
        g_hwnd = hwnd;

        if (!CreateDeviceD3D(hwnd))
        {
            CleanupDeviceD3D();
            UnregisterClassW(wc.lpszClassName, wc.hInstance);
            return 1;
        }

        ShowWindow(hwnd, SW_SHOWDEFAULT);
        UpdateWindow(hwnd);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = "JevaingEditor-layout-v3.ini";

        ApplyEditorTheme();
        ImGui_ImplWin32_Init(hwnd);
        ImGui_ImplDX11_Init(g_device, g_context);
        if (!initialProject.empty()) LoadProject(initialProject);

        MSG msg = {};
        LARGE_INTEGER frequency = {};
        LARGE_INTEGER previous = {};
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&previous);

        while (msg.message != WM_QUIT)
        {
            while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }

            LARGE_INTEGER current = {};
            QueryPerformanceCounter(&current);
            const double deltaTime =
                static_cast<double>(current.QuadPart - previous.QuadPart) /
                static_cast<double>(frequency.QuadPart);
            previous = current;

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            RenderEditor(deltaTime);
            if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
                g_editor.ProjectDragCandidate.clear();

            ImGui::Render();
            const float clearColor[4] = { 0.08f, 0.09f, 0.11f, 1.0f };
            g_context->OMSetRenderTargets(1, &g_renderTargetView, nullptr);
            g_context->ClearRenderTargetView(g_renderTargetView, clearColor);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            g_swapChain->Present(1, 0);
        }

        StopPlayMode();
        ClearEditorTextureViews();
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();

        CleanupDeviceD3D();
        if (g_hwnd)
        {
            DestroyWindow(hwnd);
            g_hwnd = nullptr;
        }
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 0;
    }

    int RunEditorInfo()
    {
        Jevaing::Internal::Logger::Info("Editor enabled");
        Jevaing::Internal::Logger::Info(std::string("ImGui version: ") + IMGUI_VERSION);
        Jevaing::Internal::Logger::Info("Panels: Project Browser, Hierarchy, Scene, Game, Inspector, Project, Console, Build Settings");
        Jevaing::Internal::Logger::Info("Editor controls: Play, Pause, Step, Stop, Windows menu, mouse Scene editing, unsaved-change prompt");
        Jevaing::Internal::Logger::Info("Editor prototyping: 2D/3D mode, Unity-style GameObject primitives, parallel Scene/Game Play Mode editing");
        for (const Jevaing::Internal::BuildTargetInfo& target : Jevaing::Internal::GetBuildTargetInfo())
        {
            Jevaing::Internal::Logger::Info(
                target.DisplayName +
                ": " +
                (target.Available ? "available" : "unavailable") +
                " - " +
                target.Reason
            );
        }
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--editor-info")
    {
        return RunEditorInfo();
    }

    if (argc == 3 && std::string(argv[1]) == "--project")
        return RunEditor(argv[2]);

    return RunEditor();
}
