#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <tchar.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <lunasvg.h>

#include <Jevaing/Jevaing.h>

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstring>
#include <chrono>
#include <exception>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <future>
#include <sstream>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "misc/cpp/imgui_stdlib.h"
#include "../../Engine/Build/BuildSystem.h"
#include "../../Engine/Build/IconTool.h"
#include "../../Engine/Renderer/DirectX/D3D11Renderer.h"
#include "../../Engine/Core/ComponentValidation.h"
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

    // Which specific collider component is being visually edited. Explicit,
    // not inferred from "the first collider the entity happens to have": an
    // entity can carry more than one collider component even though only
    // one is simulated, and the Inspector's own "Edit Collider" checkbox
    // always names the exact component it belongs to.
    enum class ColliderEditKind { None, Box2D, Circle2D, Box3D, Sphere3D, Capsule3D };

    // One JEVAING_FIELD descriptor learned from a compiled Play build (see
    // RunScriptFieldManifestDump): the editor process never has the
    // project's own scripts compiled in, so it cannot call
    // Jevaing::FindBehaviourFields itself; this is read instead from a
    // manifest the compiled, already-trusted executable wrote out.
    struct ScriptFieldManifestEntry
    {
        std::string ScriptPath;
        std::string FieldName;
        Jevaing::ScriptFieldType Type = Jevaing::ScriptFieldType::Float;
        std::string DefaultValue;
    };

    struct EditorState
    {
        bool HasProject = false;
        bool Playing = false;
        bool PlayingExternal = false;
        HANDLE GameProcess = nullptr;
        // Kill-on-close job: the game cannot outlive the editor, even after a crash.
        HANDLE GameJob = nullptr;
        HWND GameWindow = nullptr;
        bool GameEmbedded = false;
        bool EmbedAttempted = false;
        float GameAspect = 16.0f / 9.0f;
        LONG_PTR GameOriginalStyle = 0;
        LONG_PTR GameOriginalExStyle = 0;
        std::string GameExecutablePath;
        std::string PlayMessage;
        std::future<Jevaing::Internal::BuildResult> PlayBuildFuture;
        std::shared_ptr<Jevaing::Internal::BuildProgress> PlayBuildProgress;
        std::chrono::steady_clock::time_point PlayBuildStarted{};
        std::vector<std::string> PlayBuildLog;
        std::vector<std::string> PlayBuildErrors;
        bool ShowPlayBuildLog = false;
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
        bool ShowProjectSettings = false;
        bool ShowPerformance = false;
        std::string ProjectSettingsMessage;
        bool RequestUnsavedPopup = false;
        bool RequestPlayTrustPopup = false;
        std::string NewProjectName = "MyGame";
        std::string NewProjectLocation;
        std::string OpenProjectPath;
        std::vector<std::string> RecentProjects;
        // Learned from the current project's manifest file (if any); see
        // ScriptFieldManifestEntry. Reloaded on project open and after
        // every successful Play build.
        std::vector<ScriptFieldManifestEntry> ScriptFieldManifest;
        std::string HubMessage;
        std::string CurrentScenePath;
        std::string PendingPath;
        std::string ProjectSelectedDirectory;
        std::string ProjectSelectedAsset;
        std::set<std::string> ProjectSelection;
        std::vector<std::string> ProjectPendingDelete;
        bool OpenProjectDeleteDialog = false;
        std::string ProjectRenameSource;
        std::string ProjectRenameName;
        std::string ProjectRenameError;
        bool OpenProjectRenameDialog = false;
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
        bool ShowColliders = true;
        int SceneTool = 1;
        bool SceneToolLocal = false;
        int TransformGizmoAxis = 0;
        Jevaing::EntityId TransformDragEntity = Jevaing::InvalidEntityId;
        Jevaing::Transform TransformDragStart = {};
        ImVec2 TransformDragMouse = {};
        bool TransformDragChanged = false;
        // Visual collider editor (0.0.15): which collider component of the
        // selected entity is being edited (None = inactive), set explicitly
        // by the Inspector "Edit Collider" checkbox that was clicked.
        ColliderEditKind ColliderEditTarget = ColliderEditKind::None;
        // The entity ColliderEditTarget was turned on for; editing turns
        // off automatically if the selection moves to a different entity.
        Jevaing::EntityId ColliderEditEntityId = Jevaing::InvalidEntityId;
        int ColliderEditHandle = 0;
        Jevaing::EntityId ColliderDragEntity = Jevaing::InvalidEntityId;
        ImVec2 ColliderDragMouse = {};
        Jevaing::BoxCollider2DComponent ColliderDragBox2DStart;
        Jevaing::CircleCollider2DComponent ColliderDragCircle2DStart;
        Jevaing::BoxCollider3DComponent ColliderDragBox3DStart;
        Jevaing::SphereCollider3DComponent ColliderDragSphere3DStart;
        Jevaing::CapsuleCollider3DComponent ColliderDragCapsule3DStart;
        // Visual Canvas/RectTransform editor (0.0.15): shown automatically
        // (no toggle needed) whenever the selected entity resolves a UI
        // rect, in both 2D and 3D Scene View. 0 = none, 1-4 = corners
        // (see RectHandle enum), 5 = move (drag the body).
        int RectEditHandle = 0;
        Jevaing::EntityId RectDragEntity = Jevaing::InvalidEntityId;
        ImVec2 RectDragMouse = {};
        Jevaing::RectTransformComponent RectDragStart;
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
    // Real D3D11 offscreen renderer for the Game panel's Edit/Simulate-mode
    // preview: the exact same Scene::Render() calls the compiled game makes,
    // just targeting a texture instead of a window, so the preview is
    // pixel-for-pixel what Play would show (Play itself already embeds the
    // real game window and does not use this).
    std::unique_ptr<Jevaing::Internal::D3D11Renderer> g_gamePreviewRenderer;
    int g_gamePreviewWidth = 0;
    int g_gamePreviewHeight = 0;
    // Separate offscreen renderer for Scene View, which has its own camera
    // (yaw/pitch/zoom) and can be a different size from the Game panel.
    std::unique_ptr<Jevaing::Internal::D3D11Renderer> g_sceneViewRenderer;
    int g_sceneViewRenderWidth = 0;
    int g_sceneViewRenderHeight = 0;
    // Pixel size of the Scene View canvas this frame; read by ProjectPoint3D
    // (declared far below) to build a real camera matching the real render.
    float g_sceneViewportWidth = 1280.0f;
    float g_sceneViewportHeight = 720.0f;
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
    std::unordered_map<std::string, std::shared_ptr<const Jevaing::Texture2D>> g_projectIconPreviews;
    ID3D11ShaderResourceView* GetEditorTextureView(
        const std::shared_ptr<const Jevaing::Texture2D>& texture);
    EditorState g_editor;
    // Set for automated smoke/passive runs only (parsed from argv further
    // below): those drive known, repository-owned template projects, so Play
    // skips the interactive trust prompt a real user would still see.
    bool g_autoTrustPlayBuilds = false;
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
        g_projectIconPreviews.clear();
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

    // Shows a project's custom icon (Project Settings) in the editor's own
    // UI; decodes it from the .ico Project Settings wrote, independent of
    // stb_image (which cannot read .ico containers).
    ID3D11ShaderResourceView* GetProjectIconPreview(const std::string& icoPath)
    {
        if (icoPath.empty()) return nullptr;
        auto cached = g_projectIconPreviews.find(icoPath);
        if (cached != g_projectIconPreviews.end()) return GetEditorTextureView(cached->second);
        std::vector<unsigned char> rgba;
        int width = 0, height = 0;
        std::string error;
        if (!Jevaing::Internal::ReadIcoPreviewRgba(icoPath, 64, rgba, width, height, error)) return nullptr;
        auto texture = std::make_shared<Jevaing::Texture2D>();
        texture->SourcePath = icoPath;
        texture->Width = width;
        texture->Height = height;
        texture->Channels = 4;
        texture->Format = Jevaing::PixelFormat::Rgba8;
        texture->Pixels = std::move(rgba);
        g_projectIconPreviews.emplace(icoPath, texture);
        return GetEditorTextureView(texture);
    }

    // Call after (re)converting a project's icon so the preview reloads
    // instead of showing the old cached image.
    void InvalidateProjectIconPreview(const std::string& icoPath)
    {
        g_projectIconPreviews.erase(icoPath);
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

    // Unity-inspired dark palette, shared by the theme and custom-drawn widgets.
    namespace EditorPalette
    {
        const ImVec4 Toolbar(0.098f, 0.098f, 0.098f, 1.0f);   // #191919
        const ImVec4 TabStrip(0.157f, 0.157f, 0.157f, 1.0f);  // #282828
        const ImVec4 Panel(0.220f, 0.220f, 0.220f, 1.0f);     // #383838
        const ImVec4 Field(0.165f, 0.165f, 0.165f, 1.0f);     // #2A2A2A
        const ImVec4 Button(0.345f, 0.345f, 0.345f, 1.0f);    // #585858
        const ImVec4 ButtonHover(0.404f, 0.404f, 0.404f, 1.0f);
        const ImVec4 ComponentHeader(0.243f, 0.243f, 0.243f, 1.0f);
        const ImVec4 ComponentHeaderHover(0.290f, 0.290f, 0.290f, 1.0f);
        const ImVec4 Selection(0.173f, 0.365f, 0.529f, 1.0f); // #2C5D87
        const ImVec4 Accent(0.227f, 0.475f, 0.733f, 1.0f);
        const ImVec4 Text(0.824f, 0.824f, 0.824f, 1.0f);
        const ImVec4 TextDim(0.540f, 0.540f, 0.540f, 1.0f);
        const ImVec4 AxisX(0.86f, 0.30f, 0.27f, 1.0f);
        const ImVec4 AxisY(0.45f, 0.76f, 0.27f, 1.0f);
        const ImVec4 AxisZ(0.27f, 0.53f, 0.90f, 1.0f);
    }

    ImFont* g_boldFont = nullptr;

    // Segoe UI ships with every supported Windows version; if it is missing the
    // editor keeps ImGui's built-in font instead of failing.
    void LoadEditorFonts()
    {
        ImGuiIO& io = ImGui::GetIO();
        wchar_t windows[MAX_PATH] = {};
        const UINT length = GetWindowsDirectoryW(windows, MAX_PATH);
        if (length == 0 || length >= MAX_PATH) return;
        const std::filesystem::path fonts = std::filesystem::path(windows) / "Fonts";
        std::error_code error;
        const std::filesystem::path regular = fonts / "segoeui.ttf";
        if (!std::filesystem::is_regular_file(regular, error)) return;
        if (ImFont* font = io.Fonts->AddFontFromFileTTF(regular.string().c_str(), 15.0f))
            io.FontDefault = font;
        const std::filesystem::path bold = fonts / "segoeuib.ttf";
        if (std::filesystem::is_regular_file(bold, error))
            g_boldFont = io.Fonts->AddFontFromFileTTF(bold.string().c_str(), 15.0f);
    }

    void ApplyEditorTheme()
    {
        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 0.0f;
        style.ChildRounding = 0.0f;
        style.PopupRounding = 3.0f;
        style.FrameRounding = 3.0f;
        style.TabRounding = 3.0f;
        style.GrabRounding = 3.0f;
        style.ScrollbarRounding = 6.0f;
        style.ScrollbarSize = 12.0f;
        style.WindowBorderSize = 0.0f;
        style.ChildBorderSize = 0.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.TabBorderSize = 0.0f;
        style.TabBarBorderSize = 1.0f;
        style.TabBarOverlineSize = 2.0f;
        style.DockingSeparatorSize = 2.0f;
        style.ItemSpacing = ImVec2(6.0f, 4.0f);
        style.ItemInnerSpacing = ImVec2(5.0f, 4.0f);
        style.FramePadding = ImVec2(6.0f, 3.0f);
        style.WindowPadding = ImVec2(7.0f, 6.0f);
        style.IndentSpacing = 14.0f;
        style.GrabMinSize = 9.0f;
        style.WindowMenuButtonPosition = ImGuiDir_None;
        style.SeparatorTextBorderSize = 1.0f;
        style.SeparatorTextPadding = ImVec2(10.0f, 2.0f);

        using namespace EditorPalette;
        ImVec4* colors = style.Colors;
        colors[ImGuiCol_Text] = Text;
        colors[ImGuiCol_TextDisabled] = TextDim;
        colors[ImGuiCol_WindowBg] = Panel;
        colors[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
        colors[ImGuiCol_PopupBg] = ImVec4(0.196f, 0.196f, 0.196f, 0.98f);
        colors[ImGuiCol_Border] = ImVec4(0.102f, 0.102f, 0.102f, 1.0f);
        colors[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
        colors[ImGuiCol_FrameBg] = Field;
        colors[ImGuiCol_FrameBgHovered] = ImVec4(0.200f, 0.200f, 0.200f, 1.0f);
        colors[ImGuiCol_FrameBgActive] = ImVec4(0.130f, 0.130f, 0.130f, 1.0f);
        colors[ImGuiCol_TitleBg] = TabStrip;
        colors[ImGuiCol_TitleBgActive] = TabStrip;
        colors[ImGuiCol_TitleBgCollapsed] = TabStrip;
        colors[ImGuiCol_MenuBarBg] = Toolbar;
        colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
        colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.37f, 0.37f, 0.37f, 1.0f);
        colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.45f, 0.45f, 0.45f, 1.0f);
        colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.52f, 0.52f, 0.52f, 1.0f);
        colors[ImGuiCol_CheckMark] = ImVec4(0.86f, 0.86f, 0.86f, 1.0f);
        colors[ImGuiCol_SliderGrab] = ImVec4(0.60f, 0.60f, 0.60f, 1.0f);
        colors[ImGuiCol_SliderGrabActive] = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);
        colors[ImGuiCol_Button] = Button;
        colors[ImGuiCol_ButtonHovered] = ButtonHover;
        colors[ImGuiCol_ButtonActive] = Selection;
        colors[ImGuiCol_Header] = Selection;
        colors[ImGuiCol_HeaderHovered] = ImVec4(0.270f, 0.270f, 0.270f, 1.0f);
        colors[ImGuiCol_HeaderActive] = Selection;
        colors[ImGuiCol_Separator] = ImVec4(0.137f, 0.137f, 0.137f, 1.0f);
        colors[ImGuiCol_SeparatorHovered] = Accent;
        colors[ImGuiCol_SeparatorActive] = Accent;
        colors[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
        colors[ImGuiCol_ResizeGripHovered] = Accent;
        colors[ImGuiCol_ResizeGripActive] = Accent;
        colors[ImGuiCol_InputTextCursor] = Text;
        colors[ImGuiCol_Tab] = TabStrip;
        colors[ImGuiCol_TabHovered] = ImVec4(0.270f, 0.270f, 0.270f, 1.0f);
        colors[ImGuiCol_TabSelected] = Panel;
        colors[ImGuiCol_TabSelectedOverline] = Accent;
        colors[ImGuiCol_TabDimmed] = TabStrip;
        colors[ImGuiCol_TabDimmedSelected] = Panel;
        colors[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(0, 0, 0, 0);
        colors[ImGuiCol_DockingPreview] = ImVec4(Accent.x, Accent.y, Accent.z, 0.55f);
        colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.125f, 0.125f, 0.125f, 1.0f);
        colors[ImGuiCol_TextSelectedBg] = ImVec4(Accent.x, Accent.y, Accent.z, 0.45f);
        colors[ImGuiCol_NavCursor] = Accent;
        colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.45f);
        colors[ImGuiCol_TableHeaderBg] = TabStrip;
        colors[ImGuiCol_TableBorderLight] = ImVec4(0.18f, 0.18f, 0.18f, 1.0f);
        colors[ImGuiCol_TableBorderStrong] = ImVec4(0.10f, 0.10f, 0.10f, 1.0f);
    }

    void RequestPendingAction(PendingEditorAction action, const std::string& path = {});
    void ResetColliderEditDrag();
    void EditColliderToggle(const char* label, ColliderEditKind kind);
    void ResetUndoHistory();
    void UpdateUndoSystem();
    void PerformUndo();
    void PerformRedo();
    ID3D11ShaderResourceView* RenderSceneViewPreview3D(Jevaing::Scene& scene,
        const Jevaing::PerspectiveCamera& camera, int width, int height);
    ID3D11ShaderResourceView* RenderSceneViewPreview2D(Jevaing::Scene& scene,
        const Jevaing::Scene::Camera2DOverride& camera, int width, int height);
    void StopPlayMode();
    void CancelPlayBuild(bool waitForCompletion);
    void RemoveOwnPlayBuild(const std::string& projectDirectory);
    std::string LowerName(const std::string& value);

    // Set by MarkSceneChanged(); the Undo/Redo system (defined further below,
    // after the Transform/Collider gizmo state it depends on) watches this
    // flag to know when to close out a pending undo entry.
    bool g_sceneChangedSinceUndoCheckpoint = false;

    void MarkSceneChanged()
    {
        if (!g_editor.Playing || g_editor.PlayingExternal)
        {
            g_editor.DirtyScene = true;
            g_sceneChangedSinceUndoCheckpoint = true;
        }
    }

    // The Logger sink can be called from background threads (builds, asset
    // loading). Messages are queued here and moved into the Console on the UI
    // thread, so the Console vector is never touched concurrently.
    std::mutex g_consoleQueueMutex;
    std::vector<ConsoleEntry> g_consoleQueue;
    constexpr size_t MaxConsoleEntries = 2000;

    void AddConsoleLog(
        Jevaing::Internal::LogLevel level,
        const std::string& message
    )
    {
        std::lock_guard<std::mutex> lock(g_consoleQueueMutex);
        if (g_consoleQueue.size() < MaxConsoleEntries)
            g_consoleQueue.push_back({ level, message });
    }

    bool g_consoleScrollToBottom = false;

    void DrainConsoleLogs()
    {
        std::vector<ConsoleEntry> pending;
        {
            std::lock_guard<std::mutex> lock(g_consoleQueueMutex);
            pending.swap(g_consoleQueue);
        }
        if (pending.empty()) return;
        for (ConsoleEntry& entry : pending)
            g_editor.Console.push_back(std::move(entry));
        if (g_editor.Console.size() > MaxConsoleEntries)
            g_editor.Console.erase(g_editor.Console.begin(),
                g_editor.Console.begin() + static_cast<std::ptrdiff_t>(
                    g_editor.Console.size() - MaxConsoleEntries));
        g_consoleScrollToBottom = true;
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
        // Must release their borrowed device/context reference before the
        // device itself goes away.
        g_gamePreviewRenderer.reset();
        g_sceneViewRenderer.reset();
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

    // Automated runs (--smoke-*, --passive) must not change the user's recent list.
    bool g_keepRecentProjectsUnchanged = false;

    void SaveRecentProjects()
    {
        if (g_keepRecentProjectsUnchanged) return;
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

    std::optional<std::filesystem::path> BrowseIconImagePath()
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
            dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
            dialog->SetTitle(L"Choose a project icon (PNG or ICO)");
            const COMDLG_FILTERSPEC filter[] = { { L"Icon image", L"*.png;*.ico;*.bmp;*.jpg" } };
            dialog->SetFileTypes(1, filter);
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

    // Where the project's learned script-field manifest lives: a small,
    // project-local text file, not part of Assets/Scenes/Source, so it is
    // never picked up by the project's own build or exports.
    std::filesystem::path ScriptFieldManifestPath(const std::string& projectDirectory)
    {
        return std::filesystem::path(projectDirectory) / ".jevaing-script-fields.manifest";
    }

    std::vector<ScriptFieldManifestEntry> ParseScriptFieldManifest(const std::string& content)
    {
        std::vector<ScriptFieldManifestEntry> entries;
        std::istringstream stream(content);
        std::string line;
        while (std::getline(stream, line))
        {
            if (line.rfind("field=", 0) != 0) continue;
            const std::string value = line.substr(6);
            const std::size_t firstBar = value.find('|');
            const std::size_t secondBar = firstBar == std::string::npos
                ? std::string::npos : value.find('|', firstBar + 1);
            const std::size_t thirdBar = secondBar == std::string::npos
                ? std::string::npos : value.find('|', secondBar + 1);
            if (firstBar == std::string::npos || secondBar == std::string::npos ||
                thirdBar == std::string::npos)
                continue;
            ScriptFieldManifestEntry entry;
            entry.ScriptPath = value.substr(0, firstBar);
            entry.FieldName = value.substr(firstBar + 1, secondBar - firstBar - 1);
            const std::string typeName = value.substr(secondBar + 1, thirdBar - secondBar - 1);
            entry.Type = typeName == "int" ? Jevaing::ScriptFieldType::Int :
                typeName == "bool" ? Jevaing::ScriptFieldType::Bool : Jevaing::ScriptFieldType::Float;
            entry.DefaultValue = value.substr(thirdBar + 1);
            entries.push_back(std::move(entry));
        }
        return entries;
    }

    void LoadScriptFieldManifest()
    {
        g_editor.ScriptFieldManifest.clear();
        const std::filesystem::path path = ScriptFieldManifestPath(g_editor.Project.ProjectDirectory);
        std::ifstream file(path, std::ios::binary);
        if (!file) return;
        const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        g_editor.ScriptFieldManifest = ParseScriptFieldManifest(content);
    }

    void SaveScriptFieldManifest()
    {
        const std::filesystem::path path = ScriptFieldManifestPath(g_editor.Project.ProjectDirectory);
        std::ofstream file(path, std::ios::binary);
        if (!file) return;
        for (const ScriptFieldManifestEntry& entry : g_editor.ScriptFieldManifest)
        {
            const char* typeName = entry.Type == Jevaing::ScriptFieldType::Int ? "int" :
                entry.Type == Jevaing::ScriptFieldType::Bool ? "bool" : "float";
            file << "field=" << entry.ScriptPath << "|" << entry.FieldName << "|" << typeName << "|"
                << entry.DefaultValue << "\n";
        }
    }

    // Runs the just-compiled Play executable once in a special headless
    // mode that writes out its JEVAING_FIELD reflection for the given
    // scripts, then merges the result into the project's persistent
    // manifest. Safe to call here: `executablePath` is already the
    // project's own trusted, freshly compiled build (the same one about to
    // be launched as the real Play session), and the dump mode never
    // creates a window or runs any gameplay code.
    void RunScriptFieldManifestDump(const std::filesystem::path& executablePath)
    {
        std::vector<std::string> scriptPaths;
        for (const Jevaing::SceneEntity& entity : g_editor.EditScene.GetEntities())
            for (const std::string& script : entity.Scripts)
                if (std::find(scriptPaths.begin(), scriptPaths.end(), script) == scriptPaths.end())
                    scriptPaths.push_back(script);
        if (scriptPaths.empty()) return;

        std::string scriptPathList;
        for (const std::string& script : scriptPaths)
        {
            if (!scriptPathList.empty()) scriptPathList += ";";
            scriptPathList += script;
        }

        const std::filesystem::path tempManifest = executablePath.parent_path() / "script-fields.tmp";
        std::error_code removeError;
        std::filesystem::remove(tempManifest, removeError);

        const std::wstring file = executablePath.wstring();
        std::wstring command = L"\"" + file + L"\" --dump-script-fields \"" +
            tempManifest.wstring() + L"\" \"" +
            std::wstring(scriptPathList.begin(), scriptPathList.end()) + L"\"";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(file.c_str(), command.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW, nullptr, executablePath.parent_path().wstring().c_str(), &startup, &process))
        {
            Jevaing::Internal::Logger::Warning(
                "Could not run the script field manifest dump; the Inspector will not show new script fields yet.");
            return;
        }
        CloseHandle(process.hThread);
        // Must never hang Play on a stuck dump: the mode is supposed to
        // exit almost instantly (no window, no gameplay), so a few seconds
        // is already generous; kill it and move on if it somehow doesn't.
        if (WaitForSingleObject(process.hProcess, 5000) != WAIT_OBJECT_0)
            TerminateProcess(process.hProcess, 1);
        CloseHandle(process.hProcess);

        std::ifstream dumped(tempManifest, std::ios::binary);
        if (!dumped)
        {
            std::filesystem::remove(tempManifest, removeError);
            return;
        }
        const std::string content((std::istreambuf_iterator<char>(dumped)), std::istreambuf_iterator<char>());
        dumped.close();
        std::filesystem::remove(tempManifest, removeError);
        const std::vector<ScriptFieldManifestEntry> freshEntries = ParseScriptFieldManifest(content);

        // Merge: replace entries for the scripts just dumped, keep entries
        // for any other script the manifest already knew about.
        std::vector<ScriptFieldManifestEntry> merged;
        for (ScriptFieldManifestEntry& existing : g_editor.ScriptFieldManifest)
            if (std::find(scriptPaths.begin(), scriptPaths.end(), existing.ScriptPath) == scriptPaths.end())
                merged.push_back(std::move(existing));
        for (const ScriptFieldManifestEntry& fresh : freshEntries) merged.push_back(fresh);
        g_editor.ScriptFieldManifest = std::move(merged);
        SaveScriptFieldManifest();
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
        CancelPlayBuild(true);
        if (g_editor.HasProject) RemoveOwnPlayBuild(g_editor.Project.ProjectDirectory);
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
        g_editor.ProjectSelection.clear();
        g_editor.ProjectSearch.clear();
        g_editor.BuildSettings.StartupScene = config.StartupScene;
        // Falls back to just the startup scene only for a project saved
        // before ScenesInBuild was persisted; a real saved list (even one
        // that only contains the startup scene) is trusted as-is.
        g_editor.BuildSettings.ScenesInBuild = !config.ScenesInBuild.empty()
            ? config.ScenesInBuild : std::vector<std::string>{ config.StartupScene };
        g_editor.BuildSettings.TrustProjectBuildScripts = false;
        const std::string recent = std::filesystem::absolute(projectPath).string();
        g_editor.RecentProjects.erase(std::remove(g_editor.RecentProjects.begin(),
            g_editor.RecentProjects.end(), recent), g_editor.RecentProjects.end());
        g_editor.RecentProjects.insert(g_editor.RecentProjects.begin(), recent);
        if (g_editor.RecentProjects.size() > 10) g_editor.RecentProjects.resize(10);
        SaveRecentProjects();
        g_editor.HubMessage.clear();
        LoadScriptFieldManifest();
        ResetUndoHistory();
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
        CancelPlayBuild(false);
        g_editor.EditScene = std::move(scene);
        g_projectMode = DetectProjectMode(g_editor.EditScene, g_editor.Project.Name);
        g_editor.CurrentScenePath = selected.string();
        g_editor.SelectedEntity = Jevaing::InvalidEntityId;
        g_editor.DirtyScene = false;
        ResetUndoHistory();
        Jevaing::Internal::Logger::Info("Loaded scene: " + scenePath);
        return true;
    }

    void CloseProject()
    {
        StopPlayMode();
        CancelPlayBuild(true);
        if (g_editor.HasProject) RemoveOwnPlayBuild(g_editor.Project.ProjectDirectory);
        ClearEditorTextureViews();
        g_editor.HasProject = false;
        g_editor.DirtyScene = false;
        g_editor.CurrentScenePath.clear();
        g_editor.PendingPath.clear();
        g_editor.ProjectSelectedDirectory.clear();
        g_editor.ProjectSelectedAsset.clear();
        g_editor.ProjectSelection.clear();
        g_editor.ProjectSearch.clear();
        g_editor.Project = Jevaing::ProjectConfig{};
        g_editor.PlayMessage.clear();
        g_editor.EditScene = Jevaing::Scene{"Untitled"};
        g_editor.PlayScene = Jevaing::Scene{"Play"};
        g_editor.SelectedEntity = Jevaing::InvalidEntityId;
        g_editor.ShowProjectBrowser = true;
        ResetUndoHistory();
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

    // Baked at a fixed pixel height; DrawText2D scales the atlas to
    // whatever FontSize a UIText component is set to at draw time, same as
    // the built-in bitmap font. Matches AttachEntityAssets' own bake size
    // (Engine/Core/Scene.cpp) so the editor preview and Play use the same
    // cached atlas instead of baking it twice.
    std::shared_ptr<const Jevaing::Font> LoadProjectFont(const std::string& relativePath)
    {
        if (!g_editor.HasProject || relativePath.empty()) return {};
        const std::filesystem::path root =
            std::filesystem::path(g_editor.Project.ProjectDirectory) /
            g_editor.Project.AssetRoot;
        std::string error;
        auto font = Jevaing::Assets::LoadFont((root / relativePath).string(), 48.0f, &error);
        if (!font && !error.empty())
            Jevaing::Internal::Logger::Warning(error);
        return font;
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
                // Creating the canvas can reallocate the entity vector, so keep
                // ids instead of pointers across that call.
                const Jevaing::EntityId entityId = entity->Id;
                Jevaing::EntityId canvasId = Jevaing::InvalidEntityId;
                for (const auto& candidate : scene.GetEntities())
                    if (candidate.Canvas) { canvasId = candidate.Id; break; }
                if (canvasId == Jevaing::InvalidEntityId)
                    if (Jevaing::SceneEntity* created = CreatePrimitive(EditorPrimitive::Canvas))
                        canvasId = created->Id;
                entity = scene.FindEntity(entityId);
                if (!entity) return nullptr;
                entity->RectTransform = Jevaing::RectTransformComponent{};
                if (canvasId != Jevaing::InvalidEntityId)
                {
                    scene.SetParent(entityId, canvasId);
                    entity = scene.FindEntity(entityId);
                    if (!entity) return nullptr;
                }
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

    std::filesystem::path OwnPlayBuildDirectory(const std::string& projectDirectory)
    {
        return std::filesystem::path(projectDirectory) /
            Jevaing::Internal::PlayBuildFolderName() / std::to_string(GetCurrentProcessId());
    }

    void RemoveOwnPlayBuild(const std::string& projectDirectory)
    {
        if (projectDirectory.empty() || g_editor.GameProcess) return;
        std::error_code ec;
        const std::filesystem::path folder = OwnPlayBuildDirectory(projectDirectory);
        if (std::filesystem::is_symlink(folder, ec)) return;
        std::filesystem::remove_all(folder, ec);
        // Remove the parent too when no other editor uses it.
        std::filesystem::remove(folder.parent_path(), ec);
    }

    // Moves build output from the worker into the Game panel log.
    void DrainPlayBuildProgress()
    {
        if (!g_editor.PlayBuildProgress) return;
        std::vector<std::string> lines = g_editor.PlayBuildProgress->TakeLines();
        if (lines.empty()) return;
        for (std::string& line : lines)
            g_editor.PlayBuildLog.push_back(std::move(line));
        constexpr size_t maxLines = 3000;
        if (g_editor.PlayBuildLog.size() > maxLines)
            g_editor.PlayBuildLog.erase(g_editor.PlayBuildLog.begin(),
                g_editor.PlayBuildLog.begin() + static_cast<std::ptrdiff_t>(
                    g_editor.PlayBuildLog.size() - maxLines));
    }

    void CancelPlayBuild(bool waitForCompletion)
    {
        if (!g_editor.PlayBuildPending) return;
        g_editor.PlayBuildCanceled = true;
        if (g_editor.PlayBuildProgress)
            g_editor.PlayBuildProgress->CancelRequested = true;
        g_editor.PlayMessage = "Canceling compilation...";
        if (!waitForCompletion || !g_editor.PlayBuildFuture.valid()) return;
        // Cancel terminates the build's process tree, so this wait is short.
        if (g_editor.PlayBuildFuture.wait_for(std::chrono::seconds(15)) ==
            std::future_status::ready)
        {
            try { (void)g_editor.PlayBuildFuture.get(); }
            catch (const std::exception&) {}
            g_editor.PlayBuildPending = false;
            g_editor.PlayMessage = "Play canceled.";
        }
        else
            Jevaing::Internal::Logger::Warning("The Play compilation is still stopping in the background.");
    }

    // Warn about attached scripts that cannot run before spending time compiling.
    void WarnAboutUnrunnableScripts()
    {
        size_t warnings = 0;
        for (const Jevaing::SceneEntity& entity : g_editor.EditScene.GetEntities())
            for (const std::string& script : entity.Scripts)
            {
                const Jevaing::Internal::ScriptStatus status =
                    Jevaing::Internal::CheckScript(g_editor.Project.ProjectDirectory, script);
                if (status == Jevaing::Internal::ScriptStatus::Ok) continue;
                if (++warnings > 20) return;
                Jevaing::Internal::Logger::Warning(entity.Name + ": " + script + " - " +
                    Jevaing::Internal::ScriptStatusMessage(status));
            }
    }

    // Actually compiles and launches the game. Only call once the project's
    // build scripts are trusted (g_editor.BuildSettings.TrustProjectBuildScripts).
    void BeginPlayBuild()
    {
        if (!g_editor.HasProject || g_editor.Playing || g_editor.PlayBuildPending) return;
        Jevaing::Internal::BuildSettings playSettings = g_editor.BuildSettings;
        playSettings.Target = Jevaing::Internal::BuildTarget::WindowsDesktopX64;
        // Play builds live outside Builds/ so exports never pick them up, and
        // per editor process so two editors never overwrite each other's game.
        playSettings.OutputDirectory = (std::filesystem::path(
            Jevaing::Internal::PlayBuildFolderName()) /
            std::to_string(GetCurrentProcessId())).string();
        playSettings.SmokeTestExport = false;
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
        // Skip scenes that were deleted since they were added to Build Settings;
        // they would otherwise fail the whole Play build.
        std::vector<std::string> scenes;
        for (const std::string& scene : playSettings.ScenesInBuild)
            if (std::filesystem::is_regular_file(
                std::filesystem::path(g_editor.Project.ProjectDirectory) / scene, pathError))
                scenes.push_back(scene);
        if (std::find(scenes.begin(), scenes.end(), playSettings.StartupScene) == scenes.end())
            scenes.push_back(playSettings.StartupScene);
        playSettings.ScenesInBuild = scenes;

        WarnAboutUnrunnableScripts();
        if (g_editor.DirtyScene)
            Jevaing::Internal::Logger::Info(
                "Play uses the unsaved scene through a temporary copy; the scene file is not modified.");
        Jevaing::Internal::Logger::Info("Compiling current C/C++ code for Play...");
        g_editor.PlayBuildProject = g_editor.Project.ProjectDirectory;
        g_editor.PlayBuildScene = sceneRelative;
        g_editor.PlayBuildCanceled = false;
        g_editor.PlayBuildPending = true;
        g_editor.PlayBuildStarted = std::chrono::steady_clock::now();
        g_editor.PlayBuildLog.clear();
        g_editor.PlayBuildErrors.clear();
        g_editor.PlayMessage = "Compiling C/C++ code for Play...";
        g_editor.ShowGame = true;
        auto progress = std::make_shared<Jevaing::Internal::BuildProgress>();
        g_editor.PlayBuildProgress = progress;
        const Jevaing::ProjectConfig project = g_editor.Project;
        // A detached thread + packaged_task: unlike std::async, destroying this
        // future never blocks, so closing the editor cannot hang on a build.
        // If the process exits first, the build's job object kills CMake/MSBuild.
        std::packaged_task<Jevaing::Internal::BuildResult()> task(
            [project, playSettings, progress]()
            {
                Jevaing::Internal::CleanupStalePlayBuilds(project.ProjectDirectory);
                return Jevaing::Internal::BuildWindowsDesktop(
                    project, playSettings, false, progress.get());
            });
        g_editor.PlayBuildFuture = task.get_future();
        try
        {
            std::thread(std::move(task)).detach();
        }
        catch (const std::exception& exception)
        {
            g_editor.PlayBuildPending = false;
            g_editor.PlayMessage = std::string("Could not start the Play build thread: ") + exception.what();
            Jevaing::Internal::Logger::Error(g_editor.PlayMessage);
        }
    }

    // Entry point for the Play button/shortcut. Pressing Play compiles and
    // runs this project's CMake build scripts with the editor's own user
    // permissions, so it must never grant trust silently: the first Play of
    // a session asks for explicit confirmation, and an unchecked "Trust"
    // box in Build Settings is honoured, not overridden.
    void StartPlayMode()
    {
        if (!g_editor.HasProject || g_editor.Playing || g_editor.PlayBuildPending) return;
        if (g_editor.BuildSettings.TrustProjectBuildScripts || g_autoTrustPlayBuilds)
        {
            g_editor.BuildSettings.TrustProjectBuildScripts = true;
            BeginPlayBuild();
            return;
        }
        g_editor.RequestPlayTrustPopup = true;
    }

    void RenderPlayTrustModal()
    {
        if (g_editor.RequestPlayTrustPopup)
        {
            ImGui::OpenPopup("Trust This Project?");
            g_editor.RequestPlayTrustPopup = false;
        }

        if (ImGui::BeginPopupModal("Trust This Project?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextUnformatted("Play compiles and runs this project's CMake/C++ build");
            ImGui::TextUnformatted("scripts with your own user permissions.");
            ImGui::Spacing();
            ImGui::TextUnformatted("Only trust projects whose code you wrote or reviewed.");
            ImGui::Separator();

            if (ImGui::Button("Trust and Play"))
            {
                g_editor.BuildSettings.TrustProjectBuildScripts = true;
                ImGui::CloseCurrentPopup();
                BeginPlayBuild();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    void FinishPlayBuild()
    {
        DrainPlayBuildProgress();
        if (!g_editor.PlayBuildPending || !g_editor.PlayBuildFuture.valid() ||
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
        DrainPlayBuildProgress();
        g_editor.PlayBuildPending = false;
        const double seconds = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - g_editor.PlayBuildStarted).count();
        if (result.Canceled || g_editor.PlayBuildCanceled)
        {
            g_editor.PlayMessage = "Play canceled.";
            Jevaing::Internal::Logger::Info("Play compilation canceled.");
            return;
        }
        if (!g_editor.HasProject || g_editor.PlayBuildProject != g_editor.Project.ProjectDirectory)
            return;
        if (!result.Success)
        {
            g_editor.PlayMessage = result.Message;
            g_editor.PlayBuildErrors = result.ErrorLines;
            size_t shown = 0;
            for (const std::string& line : result.ErrorLines)
            {
                if (++shown > 50) break;
                Jevaing::Internal::Logger::Error(line);
            }
            Jevaing::Internal::Logger::Error(g_editor.PlayMessage);
            g_editor.ShowGame = true;
            return;
        }
        Jevaing::Internal::Logger::Info("Play compilation finished in " +
            std::to_string(static_cast<int>(seconds + 0.5)) + " s.");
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

        RunScriptFieldManifestDump(executable);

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
        if (HANDLE job = CreateJobObjectW(nullptr, nullptr))
        {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
            limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) &&
                AssignProcessToJobObject(job, process.hProcess))
                g_editor.GameJob = job;
            else
                CloseHandle(job);
        }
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
        if (!g_editor.HasProject || g_editor.Playing || g_editor.PlayBuildPending)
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
        Jevaing::Internal::Logger::Info(
            "Simulate Scene started: physics runs in the editor; C++ is not compiled and scripts do not run.");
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
        if (g_editor.GameJob)
        {
            CloseHandle(g_editor.GameJob);
            g_editor.GameJob = nullptr;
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
            ID3D11ShaderResourceView* icon = nullptr;
            if (exists)
            {
                Jevaing::ProjectConfig peeked;
                std::string peekError;
                if (Jevaing::Project::Load(recent, peeked, peekError) && !peeked.IconPath.empty())
                    icon = GetProjectIconPreview(Jevaing::Project::ResolvePath(peeked, peeked.IconPath));
            }
            if (icon)
            {
                ImGui::Image(reinterpret_cast<ImTextureID>(icon), ImVec2(24, 24));
                ImGui::SameLine();
            }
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
        if (!g_editor.HasProject) return;
        if (g_editor.Playing)
        {
            Jevaing::Internal::Logger::Warning("Stop Play/Simulate before attaching scripts.");
            return;
        }
        const std::filesystem::path root(g_editor.Project.ProjectDirectory);
        std::error_code ec;
        const auto file = std::filesystem::weakly_canonical(source, ec);
        const auto codeRoot = std::filesystem::weakly_canonical(root, ec);
        if (ec || !std::filesystem::is_regular_file(file) || std::filesystem::is_symlink(file))
        {
            Jevaing::Internal::Logger::Warning("Cannot attach script: file not found or not a regular file: " + source);
            return;
        }
        if (LowerName(file.extension().string()) != ".cpp")
        {
            Jevaing::Internal::Logger::Warning("Only .cpp files can be attached as scripts. "
                ".c and .h files are still compiled into the game automatically: " +
                file.filename().string());
            return;
        }
        const auto relative = file.lexically_relative(codeRoot);
        if (relative.empty() || *relative.begin() == ".." || relative == ".")
        {
            Jevaing::Internal::Logger::Warning("Cannot attach a script outside the project: " + source);
            return;
        }
        Jevaing::SceneEntity* entity = EditableScene().FindEntity(id);
        if (!entity) return;
        const std::string script = relative.generic_string();
        if (std::find(entity->Scripts.begin(), entity->Scripts.end(), script) ==
            entity->Scripts.end())
        {
            entity->Scripts.push_back(script);
            MarkSceneChanged();
            Jevaing::Internal::Logger::Info("Attached " + script + " to " + entity->Name);
            const Jevaing::Internal::ScriptStatus status =
                Jevaing::Internal::CheckScript(g_editor.Project.ProjectDirectory, script);
            if (status != Jevaing::Internal::ScriptStatus::Ok)
                Jevaing::Internal::Logger::Warning(script + ": " +
                    Jevaing::Internal::ScriptStatusMessage(status));
        }
        else
            Jevaing::Internal::Logger::Info(script + " is already attached to " + entity->Name);
    }

    struct CachedScriptStatus
    {
        Jevaing::Internal::ScriptStatus Status = Jevaing::Internal::ScriptStatus::Ok;
        std::chrono::steady_clock::time_point Checked{};
    };
    std::unordered_map<std::string, CachedScriptStatus> g_scriptStatusCache;

    // The Inspector draws every frame; re-read script files at most once a second.
    Jevaing::Internal::ScriptStatus CachedScriptCheck(const std::string& script)
    {
        const auto now = std::chrono::steady_clock::now();
        auto found = g_scriptStatusCache.find(script);
        if (found != g_scriptStatusCache.end() && now - found->second.Checked < std::chrono::seconds(1))
            return found->second.Status;
        const auto status = Jevaing::Internal::CheckScript(g_editor.Project.ProjectDirectory, script);
        g_scriptStatusCache[script] = { status, now };
        return status;
    }

    void OpenWithDefaultApplication(const std::filesystem::path& path)
    {
        const auto widePath = path.wstring();
        const auto result = reinterpret_cast<intptr_t>(ShellExecuteW(
            g_hwnd, L"open", widePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        if (result <= 32)
            Jevaing::Internal::Logger::Error(
                "Could not open file with its default application (code " +
                std::to_string(result) + "): " + path.string());
    }

    // Small outline icon chosen from the entity's main component, drawn with
    // primitives (no icon files): camera, canvas/UI, sprite, physics-only or cube.
    void DrawEntityIcon(ImDrawList* draw, ImVec2 min, float size, const Jevaing::SceneEntity& entity)
    {
        const ImU32 color = ImGui::GetColorU32(ImVec4(0.72f, 0.75f, 0.80f, 1.0f));
        const ImVec2 max(min.x + size, min.y + size);
        const ImVec2 c((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        const float r = size * 0.5f;
        if (entity.Camera)
        {
            draw->AddRect(ImVec2(min.x, c.y - r * 0.55f), ImVec2(c.x + r * 0.25f, c.y + r * 0.55f), color, 1.5f);
            draw->AddTriangleFilled(ImVec2(c.x + r * 0.35f, c.y), ImVec2(max.x, c.y - r * 0.55f),
                ImVec2(max.x, c.y + r * 0.55f), color);
        }
        else if (entity.Canvas || entity.RectTransform)
        {
            draw->AddRect(ImVec2(min.x, min.y + r * 0.2f), ImVec2(max.x, max.y - r * 0.2f), color, 1.5f);
            if (entity.UIText)
                draw->AddLine(ImVec2(c.x - r * 0.5f, c.y), ImVec2(c.x + r * 0.5f, c.y), color, 1.5f);
            else if (entity.UIButton)
                draw->AddRectFilled(ImVec2(c.x - r * 0.45f, c.y - r * 0.2f), ImVec2(c.x + r * 0.45f, c.y + r * 0.2f), color);
        }
        else if (entity.SpriteRenderer2D)
        {
            draw->AddRect(min, max, color, 1.5f);
            draw->AddTriangleFilled(ImVec2(min.x + 2.0f, max.y - 2.0f), ImVec2(c.x, c.y - r * 0.1f),
                ImVec2(max.x - 2.0f, max.y - 2.0f), color);
        }
        else
        {
            // Isometric cube outline.
            const ImVec2 top(c.x, min.y), left(min.x + 1.0f, c.y - r * 0.45f), right(max.x - 1.0f, c.y - r * 0.45f);
            const ImVec2 mid(c.x, c.y), bottom(c.x, max.y);
            const ImVec2 bottomLeft(min.x + 1.0f, c.y + r * 0.5f), bottomRight(max.x - 1.0f, c.y + r * 0.5f);
            const bool empty = !entity.MeshRenderer && !entity.RigidBody3D && !entity.RigidBody2D;
            const ImU32 lineColor = empty ? ImGui::GetColorU32(EditorPalette::TextDim) : color;
            const ImVec2 outline[6] = { top, right, bottomRight, bottom, bottomLeft, left };
            draw->AddPolyline(outline, 6, lineColor, ImDrawFlags_Closed, 1.2f);
            draw->AddLine(left, mid, lineColor, 1.2f);
            draw->AddLine(right, mid, lineColor, 1.2f);
            draw->AddLine(mid, bottom, lineColor, 1.2f);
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

        // Leave room before the name for the entity icon.
        const float iconSize = std::floor(ImGui::GetFontSize() * 0.8f);
        const float spaceWidth = std::max(1.0f, ImGui::CalcTextSize(" ").x);
        const int iconSpaces = static_cast<int>(std::ceil((iconSize + 5.0f) / spaceWidth));
        const bool open =
            ImGui::TreeNodeEx(
                reinterpret_cast<void*>(static_cast<intptr_t>(entity.Id)),
                flags,
                "%*s%s",
                iconSpaces, "",
                entity.Name.c_str()
            );
        {
            const ImVec2 itemMin = ImGui::GetItemRectMin();
            const ImVec2 itemMax = ImGui::GetItemRectMax();
            DrawEntityIcon(ImGui::GetWindowDrawList(),
                ImVec2(itemMin.x + ImGui::GetTreeNodeToLabelSpacing(),
                    std::floor((itemMin.y + itemMax.y - iconSize) * 0.5f)), iconSize, entity);
        }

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
                // CreateEntity may reallocate the entity vector: 'entity' is
                // invalid afterwards, so finish this node immediately.
                const Jevaing::EntityId parentId = entity.Id;
                Jevaing::Scene& scene = EditableScene();
                const Jevaing::EntityId childId = scene.CreateEntity("Entity");
                scene.SetParent(childId, parentId);
                g_editor.SelectedEntity = childId;
                MarkSceneChanged();
                ImGui::EndPopup();
                if (open)
                {
                    ImGui::TreePop();
                }
                return;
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
        if (ImGui::InputTextWithHint("##HierarchySearch", "Search",
            filter.InputBuf, IM_ARRAYSIZE(filter.InputBuf)))
            filter.Build();
        ImGui::Separator();
        {
            // Scene root row (selecting it shows Scene Settings in the Inspector).
            const std::string sceneName = EditableScene().GetName().empty()
                ? g_editor.Project.Name : EditableScene().GetName();
            const std::string rootLabel = sceneName + (g_editor.DirtyScene ? "*" : "") + "##SceneRoot";
            if (g_boldFont) ImGui::PushFont(g_boldFont, 0.0f);
            if (ImGui::Selectable(rootLabel.c_str(),
                g_editor.SelectedEntity == Jevaing::InvalidEntityId))
                g_editor.SelectedEntity = Jevaing::InvalidEntityId;
            if (g_boldFont) ImGui::PopFont();
        }

        // Nodes can create or delete entities from their context menu, which
        // invalidates iterators into the entity vector: iterate over ids.
        std::vector<Jevaing::EntityId> roots;
        for (const Jevaing::SceneEntity& entity : EditableScene().GetEntities())
            if (entity.Parent == Jevaing::InvalidEntityId)
                roots.push_back(entity.Id);
        for (Jevaing::EntityId rootId : roots)
        {
            if (Jevaing::SceneEntity* entity = EditableScene().FindEntity(rootId))
                RenderEntityNode(*entity, filter);
        }

        ImGui::End();
    }

    // Three drag fields with a red/green/blue axis marker on each, like Unity's
    // Vector3 fields. 'scale' converts the stored value for display (radians -> degrees).
    void EditVec3(const char* label, Jevaing::Vec3& value, float speed = 0.05f, float scale = 1.0f)
    {
        ImGui::PushID(label);
        float values[3] = { value.X * scale, value.Y * scale, value.Z * scale };
        const ImVec4 axes[3] = { EditorPalette::AxisX, EditorPalette::AxisY, EditorPalette::AxisZ };
        const char* ids[3] = { "##x", "##y", "##z" };
        const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
        const float width = (ImGui::CalcItemWidth() - spacing * 2.0f) / 3.0f;
        bool changed = false;
        for (int axis = 0; axis < 3; ++axis)
        {
            if (axis > 0) ImGui::SameLine(0.0f, spacing);
            ImGui::SetNextItemWidth(width);
            changed |= ImGui::DragFloat(ids[axis], &values[axis], speed, 0.0f, 0.0f, "%.2f");
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddRectFilled(min, ImVec2(min.x + 3.0f, max.y),
                ImGui::GetColorU32(axes[axis]), 3.0f, ImDrawFlags_RoundCornersLeft);
        }
        const char* end = std::strstr(label, "##");
        ImGui::SameLine(0.0f, spacing);
        ImGui::TextUnformatted(label, end);
        ImGui::PopID();
        if (changed)
        {
            value = { values[0] / scale, values[1] / scale, values[2] / scale };
            MarkSceneChanged();
        }
    }

    // Unity-style component header: full-width collapsible bar with a "..."
    // menu (also on right click) that removes the component.
    template <typename Component>
    bool ComponentHeader(const char* title, std::optional<Component>* component)
    {
        ImGui::PushID(title);
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Header, EditorPalette::ComponentHeader);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, EditorPalette::ComponentHeaderHover);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, EditorPalette::ComponentHeaderHover);
        if (g_boldFont) ImGui::PushFont(g_boldFont, 0.0f);
        const bool open = ImGui::CollapsingHeader(title,
            ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
        if (g_boldFont) ImGui::PopFont();
        ImGui::PopStyleColor(3);
        bool remove = false;
        if (component)
        {
            if (ImGui::BeginPopupContextItem("ComponentMenu"))
            {
                if (ImGui::MenuItem("Remove Component")) remove = true;
                ImGui::EndPopup();
            }
            const float headerHeight = ImGui::GetItemRectSize().y;
            const float buttonWidth = headerHeight;
            const float headerTop = ImGui::GetItemRectMin().y;
            ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - buttonWidth);
            ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, headerTop));
            if (ImGui::InvisibleButton("##ComponentOptions", ImVec2(buttonWidth, headerHeight)))
                ImGui::OpenPopup("ComponentMenu");
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            const ImVec2 c((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImU32 dots = ImGui::GetColorU32(ImGui::IsItemHovered()
                ? ImVec4(1, 1, 1, 1) : EditorPalette::TextDim);
            for (int dot = -1; dot <= 1; ++dot)
                draw->AddCircleFilled(ImVec2(c.x, c.y + dot * 4.0f), 1.6f, dots);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Component options");
        }
        ImGui::PopID();
        if (remove)
        {
            component->reset();
            MarkSceneChanged();
            return false;
        }
        return open;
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


    template <typename... Args>
    void TextDisabledWrapped(const char* format, Args... args)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        if constexpr (sizeof...(Args) == 0) ImGui::TextWrapped("%s", format);
        else ImGui::TextWrapped(format, args...);
        ImGui::PopStyleColor();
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
        // Fields fill the panel minus a fixed label column, so labels are never cut.
        ImGui::PushItemWidth(-std::floor(ImGui::GetFontSize() * 8.5f));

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
            ImGui::PopItemWidth();
            ImGui::End();
            return;
        }

        {
            // Header row: icon + name, like Unity's GameObject header.
            const float iconSize = ImGui::GetFrameHeight();
            const ImVec2 iconMin = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(iconSize, iconSize));
            DrawEntityIcon(ImGui::GetWindowDrawList(), ImVec2(iconMin.x + 2.0f, iconMin.y + 2.0f),
                iconSize - 4.0f, *entity);
            ImGui::SameLine();
            if (ImGui::Checkbox("##ObjectActive", &entity->Active)) MarkSceneChanged();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Active (GameObject.SetActive)");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputText("##ObjectName", &entity->Name))
            {
                MarkSceneChanged();
            }
            const float half = ImGui::GetContentRegionAvail().x * 0.5f - 4.0f;
            ImGui::SetNextItemWidth(half);
            if (ImGui::InputTextWithHint("##ObjectTag", "Tag", &entity->Tag))
            {
                if (entity->Tag.empty()) entity->Tag = "Untagged";
                MarkSceneChanged();
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Tag (CompareTag / FindWithTag). Common: Player, Enemy, MainCamera");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderInt("##ObjectLayer", &entity->Layer, 0, 31, "Layer %d")) MarkSceneChanged();
            ImGui::TextDisabled("GameObject  ID %llu", static_cast<unsigned long long>(entity->Id));
        }
        if (!entity->RectTransform &&
            ComponentHeader<int>("Transform", nullptr))
        {
            EditVec3("Position", entity->Transform.LocalTransform.Position);
            EditVec3("Rotation", entity->Transform.LocalTransform.Rotation,
                0.5f, 180.0f / Jevaing::Pi);
            EditVec3("Scale", entity->Transform.LocalTransform.Scale);
        }
        if (entity->RectTransform &&
            ComponentHeader("Rect Transform", &entity->RectTransform))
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

        if (entity->Camera && ComponentHeader("Camera", &entity->Camera))
        {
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
        }

        if (entity->MeshRenderer && ComponentHeader("Mesh Renderer", &entity->MeshRenderer))
        {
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
        }

        if (entity->SpriteRenderer2D && ComponentHeader("Sprite Renderer", &entity->SpriteRenderer2D))
        {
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
            if (ImGui::Checkbox("Flip X", &entity->SpriteRenderer2D->FlipX)) MarkSceneChanged();
            ImGui::SameLine();
            if (ImGui::Checkbox("Flip Y", &entity->SpriteRenderer2D->FlipY)) MarkSceneChanged();
        }

        if (entity->Canvas && ComponentHeader("Canvas", &entity->Canvas))
        {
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
        }

        if (entity->UIImage && ComponentHeader("Image", &entity->UIImage))
        {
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
        }

        if (entity->UIText && ComponentHeader("Text", &entity->UIText))
        {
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
            ImGui::InputText("Font (.ttf/.otf)", &entity->UIText->FontPath);
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                entity->UIText->FontAsset = LoadProjectFont(entity->UIText->FontPath);
                MarkSceneChanged();
            }
            ImGui::SameLine();
            TextDisabledWrapped("Empty = built-in 5x7 bitmap font.");
            if (!g_editor.ProjectSelectedAsset.empty())
            {
                const std::string selectedExtension =
                    LowerName(std::filesystem::path(g_editor.ProjectSelectedAsset).extension().string());
                if ((selectedExtension == ".ttf" || selectedExtension == ".otf") &&
                    ImGui::SmallButton("Use selected font"))
                {
                    const std::filesystem::path assetRoot =
                        std::filesystem::path(g_editor.Project.ProjectDirectory) /
                        g_editor.Project.AssetRoot;
                    std::error_code ec;
                    const std::filesystem::path relative = std::filesystem::relative(
                        g_editor.ProjectSelectedAsset, assetRoot, ec);
                    if (!ec)
                    {
                        entity->UIText->FontPath = relative.string();
                        entity->UIText->FontAsset = LoadProjectFont(entity->UIText->FontPath);
                        MarkSceneChanged();
                    }
                }
            }
        }

        if (entity->UIButton && ComponentHeader("Button", &entity->UIButton))
        {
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
        }

        if (entity->RigidBody3D && ComponentHeader("Rigidbody", &entity->RigidBody3D))
        {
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
            if (entity->RigidBody3D->Type == Jevaing::BodyType::Dynamic)
                ImGui::TextDisabled("Estimated mass: %.3f (collider volume x density)",
                    Jevaing::Internal::EstimateMass3D(*entity));
        }

        if (entity->BoxCollider3D && ComponentHeader("Box Collider", &entity->BoxCollider3D))
        {
            EditVec3("Size##box3d", entity->BoxCollider3D->Size);
            EditVec3("Offset##box3d", entity->BoxCollider3D->Offset);
            if (ImGui::Checkbox("Trigger##box3d", &entity->BoxCollider3D->IsTrigger))
            {
                MarkSceneChanged();
            }
            EditPhysicsMaterial("box3d", entity->BoxCollider3D->Material);
            EditColliderToggle("Edit Collider##box3d", ColliderEditKind::Box3D);
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset##box3d"))
            {
                entity->BoxCollider3D->Size = { 1.0f, 1.0f, 1.0f };
                entity->BoxCollider3D->Offset = {};
                MarkSceneChanged();
            }
        }

        if (entity->SphereCollider3D && ComponentHeader("Sphere Collider", &entity->SphereCollider3D))
        {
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
            EditColliderToggle("Edit Collider##sphere3d", ColliderEditKind::Sphere3D);
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset##sphere3d"))
            {
                entity->SphereCollider3D->Radius = 0.5f;
                entity->SphereCollider3D->Offset = {};
                MarkSceneChanged();
            }
        }

        if (entity->CapsuleCollider3D && ComponentHeader("Capsule Collider", &entity->CapsuleCollider3D))
        {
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
            EditColliderToggle("Edit Collider##capsule3d", ColliderEditKind::Capsule3D);
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset##capsule3d"))
            {
                entity->CapsuleCollider3D->Radius = 0.35f;
                entity->CapsuleCollider3D->Height = 1.0f;
                entity->CapsuleCollider3D->Offset = {};
                MarkSceneChanged();
            }
        }

        if (entity->RigidBody2D && ComponentHeader("Rigidbody 2D", &entity->RigidBody2D))
        {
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
            ImGui::SameLine();
            if (ImGui::Checkbox("Freeze Rotation##rb2d", &entity->RigidBody2D->FixedRotation)) MarkSceneChanged();
            if (entity->RigidBody2D->Type == Jevaing::BodyType::Dynamic)
                ImGui::TextDisabled("Estimated mass: %.3f (collider area x density)",
                    Jevaing::Internal::EstimateMass2D(*entity));
        }

        if (entity->BoxCollider2D && ComponentHeader("Box Collider 2D", &entity->BoxCollider2D))
        {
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
            EditColliderToggle("Edit Collider##box2d", ColliderEditKind::Box2D);
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset##box2d"))
            {
                entity->BoxCollider2D->Size = { 1.0f, 1.0f };
                entity->BoxCollider2D->Offset = {};
                MarkSceneChanged();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Fit to Sprite##box2d") && entity->SpriteRenderer2D)
            {
                entity->BoxCollider2D->Size = entity->SpriteRenderer2D->Size;
                entity->BoxCollider2D->Offset = {};
                MarkSceneChanged();
            }
            if (!entity->SpriteRenderer2D)
                ImGui::TextDisabled("Fit to Sprite needs a Sprite Renderer on this entity.");
        }

        if (entity->CircleCollider2D && ComponentHeader("Circle Collider 2D", &entity->CircleCollider2D))
        {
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
            EditColliderToggle("Edit Collider##circle2d", ColliderEditKind::Circle2D);
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset##circle2d"))
            {
                entity->CircleCollider2D->Radius = 0.5f;
                entity->CircleCollider2D->Offset = {};
                MarkSceneChanged();
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Fit to Sprite##circle2d") && entity->SpriteRenderer2D)
            {
                entity->CircleCollider2D->Radius =
                    std::max(entity->SpriteRenderer2D->Size.X, entity->SpriteRenderer2D->Size.Y) * 0.5f;
                entity->CircleCollider2D->Offset = {};
                MarkSceneChanged();
            }
        }

        if (entity->Camera2D && ComponentHeader("Camera 2D", &entity->Camera2D))
        {
            if (ImGui::DragFloat("Orthographic Size", &entity->Camera2D->OrthographicSize, 0.05f, 0.01f, 1000.0f))
                MarkSceneChanged();
            float rgba[] = { entity->Camera2D->Background.R, entity->Camera2D->Background.G,
                entity->Camera2D->Background.B, entity->Camera2D->Background.A };
            if (ImGui::ColorEdit4("Background##camera2d", rgba))
            {
                entity->Camera2D->Background = { rgba[0], rgba[1], rgba[2], rgba[3] };
                MarkSceneChanged();
            }
            if (ImGui::Checkbox("Clear Background", &entity->Camera2D->ClearBackground)) MarkSceneChanged();
            if (ImGui::Checkbox("Primary##camera2d", &entity->Camera2D->Primary)) MarkSceneChanged();
            TextDisabledWrapped("Sprites use world units: the view shows Orthographic Size units above and below the camera.");
        }

        if (entity->Light && ComponentHeader("Light", &entity->Light))
        {
            float rgb[] = { entity->Light->Color.R, entity->Light->Color.G, entity->Light->Color.B };
            if (ImGui::ColorEdit3("Color##light", rgb))
            {
                entity->Light->Color = { rgb[0], rgb[1], rgb[2], 1.0f };
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Intensity##light", &entity->Light->Intensity, 0.05f, 0.0f, 10.0f))
                MarkSceneChanged();
            TextDisabledWrapped("Directional light. Rotate the object to aim it (forward = +Z).");
        }

        if (entity->AudioSource && ComponentHeader("Audio Source", &entity->AudioSource))
        {
            if (ImGui::InputText("Clip (.wav/.ogg)", &entity->AudioSource->ClipPath)) MarkSceneChanged();
            {
                const std::string selectedExtension =
                    LowerName(std::filesystem::path(g_editor.ProjectSelectedAsset).extension().string());
                if ((selectedExtension == ".wav" || selectedExtension == ".ogg") &&
                    ImGui::SmallButton("Use selected clip"))
                {
                    const std::filesystem::path assetRoot =
                        std::filesystem::path(g_editor.Project.ProjectDirectory) / g_editor.Project.AssetRoot;
                    std::error_code ec;
                    const std::filesystem::path relative =
                        std::filesystem::relative(g_editor.ProjectSelectedAsset, assetRoot, ec);
                    if (!ec)
                    {
                        entity->AudioSource->ClipPath = relative.generic_string();
                        MarkSceneChanged();
                    }
                }
            }
            if (ImGui::SliderFloat("Volume##audio", &entity->AudioSource->Volume, 0.0f, 1.0f)) MarkSceneChanged();
            if (ImGui::Checkbox("Loop##audio", &entity->AudioSource->Loop)) MarkSceneChanged();
            if (ImGui::Checkbox("Play On Awake", &entity->AudioSource->PlayOnAwake)) MarkSceneChanged();
        }

        if (entity->SpriteAnimator && ComponentHeader("Sprite Animator", &entity->SpriteAnimator))
        {
            std::string frames;
            for (size_t i = 0; i < entity->SpriteAnimator->FramePaths.size(); ++i)
                frames += (i ? ";" : "") + entity->SpriteAnimator->FramePaths[i];
            if (ImGui::InputText("Frames (a.png;b.png)", &frames))
            {
                entity->SpriteAnimator->FramePaths.clear();
                std::stringstream stream(frames);
                std::string frame;
                while (std::getline(stream, frame, ';'))
                    if (!frame.empty()) entity->SpriteAnimator->FramePaths.push_back(frame);
                MarkSceneChanged();
            }
            if (ImGui::DragFloat("Frames Per Second", &entity->SpriteAnimator->FramesPerSecond, 0.1f, 0.0f, 120.0f))
                MarkSceneChanged();
            if (ImGui::Checkbox("Loop##animator", &entity->SpriteAnimator->Loop)) MarkSceneChanged();
            if (ImGui::Checkbox("Playing##animator", &entity->SpriteAnimator->Playing)) MarkSceneChanged();
            TextDisabledWrapped("Each frame is an image under Assets. Needs a Sprite Renderer.");
        }

        if (ComponentHeader<int>("Scripts", nullptr))
        {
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
            {
                const std::string selectedExtension =
                    LowerName(std::filesystem::path(g_editor.ProjectSelectedAsset).extension().string());
                if (selectedExtension == ".cpp")
                {
                    if (ImGui::Button("Attach selected script"))
                        AttachScriptToEntity(entity->Id, g_editor.ProjectSelectedAsset);
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", std::filesystem::path(
                        g_editor.ProjectSelectedAsset).filename().string().c_str());
                }
                else if (selectedExtension == ".c" || selectedExtension == ".h" ||
                    selectedExtension == ".hpp")
                    TextDisabledWrapped("Selected %s file compiles into the game; only .cpp can be attached.",
                        selectedExtension.c_str());
                else
                    TextDisabledWrapped("Tip: select a .cpp in Project to attach it with a button.");
            }
            TextDisabledWrapped("Scripts run only in Play (compiled C++), not in Simulate Scene.");
            for (size_t index = 0; index < entity->Scripts.size();)
            {
                ImGui::PushID(static_cast<int>(index));
                const Jevaing::Internal::ScriptStatus status = CachedScriptCheck(entity->Scripts[index]);
                const bool ok = status == Jevaing::Internal::ScriptStatus::Ok;
                ImGui::TextColored(ok ? ImVec4(0.55f, 0.85f, 0.55f, 1.0f) : ImVec4(1.0f, 0.75f, 0.30f, 1.0f),
                    "%s", ok ? "[ok]" : "[!]");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", Jevaing::Internal::ScriptStatusMessage(status));
                ImGui::SameLine();
                ImGui::TextUnformatted(entity->Scripts[index].c_str());
                if (!ok)
                    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.30f, 1.0f), "    %s",
                        Jevaing::Internal::ScriptStatusMessage(status));
                ImGui::SameLine();
                if (status != Jevaing::Internal::ScriptStatus::Missing &&
                    status != Jevaing::Internal::ScriptStatus::InvalidPath &&
                    ImGui::SmallButton("Open"))
                    OpenWithDefaultApplication(std::filesystem::path(g_editor.Project.ProjectDirectory) /
                        entity->Scripts[index]);
                ImGui::SameLine();
                const bool remove = ImGui::SmallButton("Remove");

                // Script properties (0.0.15): Unity-style public fields
                // shown in the Inspector, read from the manifest a Play
                // build wrote out (the editor process itself never has
                // this script's JEVAING_FIELD reflection compiled in).
                std::vector<const ScriptFieldManifestEntry*> fields;
                for (const ScriptFieldManifestEntry& field : g_editor.ScriptFieldManifest)
                    if (field.ScriptPath == entity->Scripts[index]) fields.push_back(&field);
                if (fields.empty())
                {
                    TextDisabledWrapped(
                        "No known fields yet. Press Play once with this script attached "
                        "to let the editor learn its JEVAING_FIELD fields.");
                }
                else
                {
                    ImGui::Indent();
                    for (const ScriptFieldManifestEntry* field : fields)
                    {
                        auto overrideIt = std::find_if(entity->ScriptFieldValues.begin(),
                            entity->ScriptFieldValues.end(),
                            [&](const Jevaing::ScriptFieldValue& value)
                            {
                                return value.ScriptPath == entity->Scripts[index] &&
                                    value.FieldName == field->FieldName;
                            });
                        const std::string currentText = overrideIt != entity->ScriptFieldValues.end()
                            ? overrideIt->Value : field->DefaultValue;

                        bool changed = false;
                        std::string newValue = currentText;
                        ImGui::PushID(field->FieldName.c_str());
                        switch (field->Type)
                        {
                            case Jevaing::ScriptFieldType::Float:
                            {
                                float value = std::strtof(currentText.c_str(), nullptr);
                                if (ImGui::DragFloat(field->FieldName.c_str(), &value, 0.05f))
                                {
                                    newValue = std::to_string(value);
                                    changed = true;
                                }
                                break;
                            }
                            case Jevaing::ScriptFieldType::Int:
                            {
                                int value = std::atoi(currentText.c_str());
                                if (ImGui::DragInt(field->FieldName.c_str(), &value))
                                {
                                    newValue = std::to_string(value);
                                    changed = true;
                                }
                                break;
                            }
                            case Jevaing::ScriptFieldType::Bool:
                            {
                                bool value = (currentText == "true" || currentText == "1");
                                if (ImGui::Checkbox(field->FieldName.c_str(), &value))
                                {
                                    newValue = value ? "true" : "false";
                                    changed = true;
                                }
                                break;
                            }
                        }
                        ImGui::PopID();
                        if (changed)
                        {
                            if (overrideIt != entity->ScriptFieldValues.end()) overrideIt->Value = newValue;
                            else entity->ScriptFieldValues.push_back(
                                { entity->Scripts[index], field->FieldName, newValue });
                            MarkSceneChanged();
                        }
                    }
                    ImGui::Unindent();
                }

                ImGui::PopID();
                if (remove)
                {
                    const std::string removedScript = entity->Scripts[index];
                    entity->Scripts.erase(entity->Scripts.begin() + index);
                    entity->ScriptFieldValues.erase(std::remove_if(entity->ScriptFieldValues.begin(),
                        entity->ScriptFieldValues.end(),
                        [&](const Jevaing::ScriptFieldValue& value) { return value.ScriptPath == removedScript; }),
                        entity->ScriptFieldValues.end());
                    MarkSceneChanged();
                }
                else ++index;
            }

        }

        {
            const std::vector<Jevaing::Internal::ValidationIssue> issues =
                Jevaing::Internal::ValidatePhysicsComponents(*entity);
            if (!issues.empty())
            {
                ImGui::SeparatorText("Physics checks");
                for (const auto& issue : issues)
                {
                    const bool error = issue.Severity == Jevaing::Internal::ValidationSeverity::Error;
                    const bool warning = issue.Severity == Jevaing::Internal::ValidationSeverity::Warning;
                    const ImVec4 color = error ? ImVec4(1.0f, 0.42f, 0.38f, 1.0f) :
                        warning ? ImVec4(1.0f, 0.78f, 0.32f, 1.0f) : ImVec4(0.62f, 0.66f, 0.70f, 1.0f);
                    ImGui::PushStyleColor(ImGuiCol_Text, color);
                    ImGui::TextWrapped("%s %s", error ? "Error:" : warning ? "Warning:" : "Note:",
                        issue.Message.c_str());
                    ImGui::PopStyleColor();
                }
            }
        }
        ImGui::Spacing();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Quick physics");
        ImGui::SameLine();
        if (ImGui::Button("2D...")) ImGui::OpenPopup("AddPhysics2DPopup");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Common Rigidbody 2D + collider setups");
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
        if (ImGui::Button("3D...")) ImGui::OpenPopup("AddPhysics3DPopup");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Common Rigidbody + collider setups");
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

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        {
            const float addWidth = std::min(260.0f, ImGui::GetContentRegionAvail().x);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                (ImGui::GetContentRegionAvail().x - addWidth) * 0.5f);
            if (ImGui::Button("Add Component", ImVec2(addWidth, 0.0f)))
                ImGui::OpenPopup("AddComponentPopup");
        }

        if (ImGui::BeginPopup("AddComponentPopup"))
        {
            bool componentAdded = false;
            auto addItem = [&](const char* label, auto& component)
            {
                using ComponentType = typename std::decay_t<decltype(component)>::value_type;
                if (ImGui::MenuItem(label, nullptr, false, !component.has_value()))
                {
                    component = ComponentType{};
                    componentAdded = true;
                }
            };
            ImGui::TextDisabled("Rendering");
            addItem("Camera", entity->Camera);
            addItem("Camera 2D", entity->Camera2D);
            addItem("Light", entity->Light);
            addItem("Mesh Renderer", entity->MeshRenderer);
            addItem("Sprite Renderer", entity->SpriteRenderer2D);
            addItem("Sprite Animator", entity->SpriteAnimator);
            ImGui::Separator();
            ImGui::TextDisabled("Audio");
            addItem("Audio Source", entity->AudioSource);
            ImGui::Separator();
            ImGui::TextDisabled("UI");
            addItem("Canvas", entity->Canvas);
            addItem("Rect Transform", entity->RectTransform);
            addItem("Image", entity->UIImage);
            addItem("Text", entity->UIText);
            addItem("Button", entity->UIButton);
            ImGui::Separator();
            ImGui::TextDisabled("Physics 2D");
            addItem("Rigidbody 2D", entity->RigidBody2D);
            addItem("Box Collider 2D", entity->BoxCollider2D);
            addItem("Circle Collider 2D", entity->CircleCollider2D);
            ImGui::Separator();
            ImGui::TextDisabled("Physics 3D");
            addItem("Rigidbody", entity->RigidBody3D);
            addItem("Box Collider", entity->BoxCollider3D);
            addItem("Sphere Collider", entity->SphereCollider3D);
            addItem("Capsule Collider", entity->CapsuleCollider3D);
            if (componentAdded)
            {
                MarkSceneChanged();
            }
            ImGui::EndPopup();
        }

        ImGui::PopItemWidth();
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

    // A real camera orbiting `offset` (the Scene View focus point), derived
    // from yaw/pitch/zoom so that it matches the old hand-rolled projection
    // below exactly at the focus point (screen == center there) and keeps
    // the same "scale" meaning (pixels per world unit at the focus plane).
    // Used both to drive the real D3D11 preview and, in ProjectPoint3D
    // below, to project gizmos/handles so they line up with it pixel for
    // pixel (both read the identical view*projection matrix).
    Jevaing::PerspectiveCamera BuildSceneViewCamera(const Jevaing::Vec3& focus, float scale)
    {
        const float yaw = g_editor.SceneViewYaw;
        const float pitch = g_editor.SceneViewPitch;
        const Jevaing::Vec3 forward = Jevaing::Normalize(Jevaing::Vec3{
            std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch) });
        const Jevaing::Vec3 up = Jevaing::Normalize(Jevaing::Vec3{
            -std::sin(yaw) * std::sin(pitch), std::cos(pitch), -std::cos(yaw) * std::sin(pitch) });
        Jevaing::PerspectiveCamera camera;
        camera.Target = focus;
        camera.Up = up;
        camera.AspectRatio = g_sceneViewportWidth / std::max(1.0f, g_sceneViewportHeight);

        if (g_editor.SceneViewPerspective)
        {
            constexpr float fov = 0.9f; // ~51.5 degrees
            const float halfViewportHeight = std::max(1.0f, g_sceneViewportHeight) * 0.5f;
            const float distance = std::clamp(
                halfViewportHeight / (std::max(1.0f, scale) * std::tan(fov * 0.5f)), 0.5f, 20000.0f);
            camera.Position = focus - forward * distance;
            camera.VerticalFovRadians = fov;
            camera.NearPlane = std::max(0.01f, distance * 0.01f);
            camera.FarPlane = distance * 10.0f + 1000.0f;
        }
        else
        {
            // Orthographic: "scale" is pixels per world unit at any depth
            // (no perspective divide), so the camera's distance from the
            // focus no longer affects apparent size, only which depth
            // range is in front of it; a generous fixed distance/near/far
            // keeps content visible regardless of zoom.
            constexpr float distance = 1000.0f;
            camera.Position = focus - forward * distance;
            camera.Orthographic = true;
            camera.OrthographicHeight = std::max(1.0f, g_sceneViewportHeight) / std::max(1.0f, scale);
            camera.NearPlane = 0.01f;
            camera.FarPlane = distance * 2.0f + 2000.0f;
        }
        return camera;
    }

    ImVec2 ProjectPoint3D(
        const Jevaing::Vec3& point,
        const ImVec2& center,
        float scale,
        const Jevaing::Vec3& offset
    )
    {
        const Jevaing::PerspectiveCamera camera = BuildSceneViewCamera(offset, scale);
        const Jevaing::Mat4 viewProjection = camera.GetViewMatrix() * camera.GetProjectionMatrix();
        const float clipX = point.X * viewProjection.M[0][0] + point.Y * viewProjection.M[1][0] +
            point.Z * viewProjection.M[2][0] + viewProjection.M[3][0];
        const float clipY = point.X * viewProjection.M[0][1] + point.Y * viewProjection.M[1][1] +
            point.Z * viewProjection.M[2][1] + viewProjection.M[3][1];
        float clipW = point.X * viewProjection.M[0][3] + point.Y * viewProjection.M[1][3] +
            point.Z * viewProjection.M[2][3] + viewProjection.M[3][3];
        if (clipW < 0.0001f) clipW = 0.0001f; // behind the camera: clamp instead of flipping sign
        // A clamped w can still blow the division up to an enormous value;
        // clamp the final pixel position too so one off-screen/behind-camera
        // point never corrupts an entire draw call (a line to it, a filled
        // shape, ...). Still visually wrong for that one point, but confined.
        return ImVec2(
            std::clamp(center.x + (clipX / clipW) * (g_sceneViewportWidth * 0.5f), -32000.0f, 32000.0f),
            std::clamp(center.y - (clipY / clipW) * (g_sceneViewportHeight * 0.5f), -32000.0f, 32000.0f));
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

    Jevaing::Vec3 TransformPointRow(const Jevaing::Mat4& m, const Jevaing::Vec3& p)
    {
        return {
            p.X * m.M[0][0] + p.Y * m.M[1][0] + p.Z * m.M[2][0] + m.M[3][0],
            p.X * m.M[0][1] + p.Y * m.M[1][1] + p.Z * m.M[2][1] + m.M[3][1],
            p.X * m.M[0][2] + p.Y * m.M[1][2] + p.Z * m.M[2][2] + m.M[3][2] };
    }

    // Debug wireframes for colliders. Colour shows the body type: green static,
    // cyan kinematic, orange dynamic, grey disabled; triggers are fainter.
    void DrawColliderDebug(ImDrawList* drawList, const Jevaing::Scene& scene,
        const Jevaing::SceneEntity& entity, const ImVec2& center, float scale,
        const Jevaing::Vec3& offset, bool selected)
    {
        const bool has2D = entity.BoxCollider2D || entity.CircleCollider2D;
        const bool has3D = entity.BoxCollider3D || entity.SphereCollider3D || entity.CapsuleCollider3D;
        if (!has2D && !has3D) return;

        const Jevaing::Transform world = scene.GetWorldTransform(entity.Id);
        Jevaing::Transform rigid = world;
        rigid.Scale = { 1.0f, 1.0f, 1.0f };
        const Jevaing::Mat4 matrix = rigid.ToMatrix();
        const Jevaing::Vec3 s = { std::fabs(world.Scale.X), std::fabs(world.Scale.Y), std::fabs(world.Scale.Z) };
        auto project = [&](const Jevaing::Vec3& local)
        {
            const Jevaing::Vec3 p = TransformPointRow(matrix, local);
            if (g_projectMode == EditorProjectMode::ThreeD)
                return ProjectPoint3D(p, center, scale, offset);
            return ImVec2(center.x + (p.X - offset.X) * scale, center.y - (p.Y - offset.Y) * scale);
        };
        auto bodyColor = [&](bool body2D, bool trigger)
        {
            const bool enabled = body2D
                ? (!entity.RigidBody2D || entity.RigidBody2D->Enabled)
                : (!entity.RigidBody3D || entity.RigidBody3D->Enabled);
            const Jevaing::BodyType type = body2D
                ? (entity.RigidBody2D ? entity.RigidBody2D->Type : Jevaing::BodyType::Static)
                : (entity.RigidBody3D ? entity.RigidBody3D->Type : Jevaing::BodyType::Static);
            const int alpha = trigger ? 120 : 230;
            if (!enabled) return IM_COL32(150, 150, 150, alpha);
            if (type == Jevaing::BodyType::Dynamic) return IM_COL32(255, 160, 60, alpha);
            if (type == Jevaing::BodyType::Kinematic) return IM_COL32(80, 210, 255, alpha);
            return IM_COL32(110, 230, 120, alpha);
        };
        const float thickness = selected ? 2.2f : 1.3f;
        auto ring = [&](const Jevaing::Vec3& c, const Jevaing::Vec3& u, const Jevaing::Vec3& v,
            float radius, ImU32 color, float from = 0.0f, float to = 2.0f * Jevaing::Pi)
        {
            constexpr int segments = 32;
            ImVec2 previous{};
            for (int i = 0; i <= segments; ++i)
            {
                const float a = from + (to - from) * static_cast<float>(i) / segments;
                const Jevaing::Vec3 local = c + u * (std::cos(a) * radius) + v * (std::sin(a) * radius);
                const ImVec2 point = project(local);
                if (i > 0) drawList->AddLine(previous, point, color, thickness);
                previous = point;
            }
        };
        const Jevaing::Vec3 X{ 1.0f, 0.0f, 0.0f }, Y{ 0.0f, 1.0f, 0.0f }, Z{ 0.0f, 0.0f, 1.0f };

        if (entity.BoxCollider2D)
        {
            const auto& box = *entity.BoxCollider2D;
            const ImU32 color = bodyColor(true, box.IsTrigger);
            const float hx = box.Size.X * s.X * 0.5f, hy = box.Size.Y * s.Y * 0.5f;
            const Jevaing::Vec3 o{ box.Offset.X * s.X, box.Offset.Y * s.Y, 0.0f };
            const ImVec2 a = project(o + Jevaing::Vec3{ -hx, -hy, 0.0f });
            const ImVec2 b = project(o + Jevaing::Vec3{ hx, -hy, 0.0f });
            const ImVec2 c = project(o + Jevaing::Vec3{ hx, hy, 0.0f });
            const ImVec2 d = project(o + Jevaing::Vec3{ -hx, hy, 0.0f });
            drawList->AddQuad(a, b, c, d, color, thickness);
        }
        if (entity.CircleCollider2D)
        {
            const auto& circle = *entity.CircleCollider2D;
            const float radius = circle.Radius * std::max(s.X, s.Y);
            ring({ circle.Offset.X * s.X, circle.Offset.Y * s.Y, 0.0f }, X, Y, radius,
                bodyColor(true, circle.IsTrigger));
        }
        // Same priority as the 3D backend: only one collider is simulated.
        if (entity.SphereCollider3D)
        {
            const auto& sphere = *entity.SphereCollider3D;
            const ImU32 color = bodyColor(false, sphere.IsTrigger);
            const float radius = sphere.Radius * std::max({ s.X, s.Y, s.Z });
            const Jevaing::Vec3 o = sphere.Offset;
            ring(o, X, Y, radius, color);
            ring(o, X, Z, radius, color);
            ring(o, Y, Z, radius, color);
        }
        else if (entity.CapsuleCollider3D)
        {
            const auto& capsule = *entity.CapsuleCollider3D;
            const ImU32 color = bodyColor(false, capsule.IsTrigger);
            const float radius = capsule.Radius * std::max({ s.X, s.Y, s.Z });
            const float half = capsule.Height * s.Y * 0.5f;
            const Jevaing::Vec3 o = capsule.Offset;
            const Jevaing::Vec3 top = o + Y * half, bottom = o - Y * half;
            ring(top, X, Z, radius, color);
            ring(bottom, X, Z, radius, color);
            ring(top, X, Y, radius, color, 0.0f, Jevaing::Pi);
            ring(top, Z, Y, radius, color, 0.0f, Jevaing::Pi);
            ring(bottom, X, Y, radius, color, Jevaing::Pi, 2.0f * Jevaing::Pi);
            ring(bottom, Z, Y, radius, color, Jevaing::Pi, 2.0f * Jevaing::Pi);
            for (const Jevaing::Vec3& side : { X, X * -1.0f, Z, Z * -1.0f })
                drawList->AddLine(project(top + side * radius), project(bottom + side * radius),
                    color, thickness);
        }
        else if (entity.BoxCollider3D)
        {
            const auto& box = *entity.BoxCollider3D;
            const ImU32 color = bodyColor(false, box.IsTrigger);
            const Jevaing::Vec3 h{ box.Size.X * s.X * 0.5f, box.Size.Y * s.Y * 0.5f, box.Size.Z * s.Z * 0.5f };
            const Jevaing::Vec3 o = box.Offset;
            ImVec2 corners[8];
            for (int i = 0; i < 8; ++i)
                corners[i] = project(o + Jevaing::Vec3{
                    (i & 1) ? h.X : -h.X, (i & 2) ? h.Y : -h.Y, (i & 4) ? h.Z : -h.Z });
            const int edges[12][2] = { {0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7} };
            for (const auto& edge : edges)
                drawList->AddLine(corners[edge[0]], corners[edge[1]], color, thickness);
        }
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

    // Collider handle ids. Box resize handles move one face/edge while
    // keeping the opposite one fixed (like Unity's 2D/3D box colliders);
    // Radius/Height resize uniformly since circles/spheres/capsules have no
    // single fixed edge. Offset drags the whole shape.
    enum ColliderHandle
    {
        ColliderHandleNone = 0,
        ColliderHandleOffset = 1,
        ColliderHandlePlusX = 2,
        ColliderHandleMinusX = 3,
        ColliderHandlePlusY = 4,
        ColliderHandleMinusY = 5,
        ColliderHandlePlusZ = 6,
        ColliderHandleMinusZ = 7,
        ColliderHandleRadius = 8,
        ColliderHandleHeight = 9
    };

    // Confirms the entity still actually has the component g_editor's
    // explicit ColliderEditTarget names (it may have been removed from the
    // Inspector, or the selection may have changed to a different entity,
    // while the handles were active); returns None otherwise so the caller
    // can turn editing off instead of silently editing a different collider.
    ColliderEditKind ValidatedColliderEditKind(const Jevaing::SceneEntity& entity, ColliderEditKind requested)
    {
        switch (requested)
        {
            case ColliderEditKind::Box2D: return entity.BoxCollider2D ? requested : ColliderEditKind::None;
            case ColliderEditKind::Circle2D: return entity.CircleCollider2D ? requested : ColliderEditKind::None;
            case ColliderEditKind::Box3D: return entity.BoxCollider3D ? requested : ColliderEditKind::None;
            case ColliderEditKind::Sphere3D: return entity.SphereCollider3D ? requested : ColliderEditKind::None;
            case ColliderEditKind::Capsule3D: return entity.CapsuleCollider3D ? requested : ColliderEditKind::None;
            default: return ColliderEditKind::None;
        }
    }

    // World-scaled-local-space projector matching DrawColliderDebug, plus
    // the entity's absolute world scale (collider Size/Offset fields are
    // stored before that scale is applied).
    struct ColliderProjector
    {
        Jevaing::Mat4 Matrix;
        Jevaing::Vec3 Scale;
        ImVec2 Center;
        float ViewScale;
        Jevaing::Vec3 ViewOffset;

        ImVec2 Project(const Jevaing::Vec3& local) const
        {
            const Jevaing::Vec3 p = TransformPointRow(Matrix, local);
            if (g_projectMode == EditorProjectMode::ThreeD)
                return ProjectPoint3D(p, Center, ViewScale, ViewOffset);
            return ImVec2(Center.x + (p.X - ViewOffset.X) * ViewScale,
                Center.y - (p.Y - ViewOffset.Y) * ViewScale);
        }

        // World units moved along localAxisUnit (already includes rotation)
        // for a screen-space mouse delta, measured from originLocal.
        float AxisAmount(const ImVec2& mouseDelta, const Jevaing::Vec3& originLocal,
            const Jevaing::Vec3& localAxisUnit) const
        {
            const ImVec2 pivot = Project(originLocal);
            const ImVec2 tip = Project(originLocal + localAxisUnit);
            const ImVec2 direction(tip.x - pivot.x, tip.y - pivot.y);
            const float lengthSquared = direction.x * direction.x + direction.y * direction.y;
            if (lengthSquared < 0.0001f) return 0.0f;
            return (mouseDelta.x * direction.x + mouseDelta.y * direction.y) / lengthSquared;
        }
    };

    ColliderProjector MakeColliderProjector(const Jevaing::Scene& scene,
        const Jevaing::SceneEntity& entity, const ImVec2& center, float scale,
        const Jevaing::Vec3& offset)
    {
        ColliderProjector projector;
        const Jevaing::Transform world = scene.GetWorldTransform(entity.Id);
        Jevaing::Transform rigid = world;
        rigid.Scale = { 1.0f, 1.0f, 1.0f };
        projector.Matrix = rigid.ToMatrix();
        projector.Scale = { std::fabs(world.Scale.X), std::fabs(world.Scale.Y), std::fabs(world.Scale.Z) };
        projector.Center = center;
        projector.ViewScale = scale;
        projector.ViewOffset = offset;
        return projector;
    }

    // Local (rotation-only, world-scale baked in) axis directions used both
    // to draw handles and to measure drag amounts along them.
    const Jevaing::Vec3 kColliderAxisX{ 1.0f, 0.0f, 0.0f };
    const Jevaing::Vec3 kColliderAxisY{ 0.0f, 1.0f, 0.0f };
    const Jevaing::Vec3 kColliderAxisZ{ 0.0f, 0.0f, 1.0f };

    // Draws and drives one square drag handle; returns true if it is hovered.
    bool ColliderHandleWidget(ImDrawList* drawList, const ImVec2& screenPos,
        int handleId, int hoveredHandle, ImU32 color)
    {
        const bool hovered = handleId == hoveredHandle;
        const float half = hovered ? 7.0f : 5.5f;
        drawList->AddRectFilled({ screenPos.x - half, screenPos.y - half },
            { screenPos.x + half, screenPos.y + half }, color, 1.0f);
        drawList->AddRect({ screenPos.x - half, screenPos.y - half },
            { screenPos.x + half, screenPos.y + half }, IM_COL32(20, 22, 26, 255), 1.0f, 0, 1.5f);
        return hovered;
    }

    constexpr float kMinColliderExtent = 0.02f;

    // Pure box-edge resize: amount is already in the collider's own
    // Size/Offset units (world scale divided out). Moving one edge/face by
    // `amount` while the opposite one stays fixed shifts the centre by half
    // of it and grows (sign=+1) or shrinks (sign=-1) the size by the same
    // amount. Covered directly by --collider-math-test, independent of
    // mouse/camera projection.
    float ApplyColliderAxisOffset(float startOffset, float amount)
    {
        return startOffset + amount * 0.5f;
    }

    float ApplyColliderAxisSize(float startSize, float amount, float sign)
    {
        return std::max(kMinColliderExtent, startSize + amount * sign);
    }

    void ResetColliderEditDrag()
    {
        g_editor.ColliderEditHandle = ColliderHandleNone;
        g_editor.ColliderDragEntity = Jevaing::InvalidEntityId;
    }

    // One "Edit Collider" checkbox per collider component in the Inspector.
    // Explicitly records WHICH component it belongs to, instead of a single
    // shared bool that a later heuristic had to guess the target for.
    void EditColliderToggle(const char* label, ColliderEditKind kind)
    {
        bool editing = g_editor.ColliderEditTarget == kind &&
            g_editor.ColliderEditEntityId == g_editor.SelectedEntity;
        if (ImGui::Checkbox(label, &editing))
        {
            g_editor.ColliderEditTarget = editing ? kind : ColliderEditKind::None;
            g_editor.ColliderEditEntityId = editing ? g_editor.SelectedEntity : Jevaing::InvalidEntityId;
            ResetColliderEditDrag();
        }
    }

    // --- Undo/Redo (0.0.15) -------------------------------------------------
    // Whole-scene snapshot history for g_editor.EditScene only; Play/Simulate
    // run against a separate PlayScene and are restored by Stop exactly as
    // before, so they never interact with this history. One entry is pushed
    // per "activity burst": a single click/toggle closes out immediately,
    // while a held drag (an ImGui widget, the Transform gizmo or a collider
    // handle) keeps accumulating into the SAME entry until it is released, so
    // dragging a slider for several seconds is still one Undo, not hundreds.
    //
    // Snapshots are the in-memory .scene text (Scene::SaveToString /
    // LoadFromString): no temp files, no disk I/O at all. Entries are plain
    // std::string data, so moving the EditScene into/out of them is never
    // needed and stacks are transferred by COPY, not move: an entry must
    // stay fully valid (both Before and After) no matter how many times it
    // is undone and redone, which a prior move-based version violated (a
    // second Undo after an intervening Redo restored an already-moved-from,
    // empty "Before").
    struct UndoEntry
    {
        std::string Before;
        std::string After;
        Jevaing::EntityId SelectionBefore = Jevaing::InvalidEntityId;
        Jevaing::EntityId SelectionAfter = Jevaing::InvalidEntityId;
    };
    // Not constexpr: a future Preferences panel can expose this as a user
    // setting without touching the history logic itself.
    std::size_t g_maxUndoEntries = 100;
    std::vector<UndoEntry> g_undoStack;
    std::vector<UndoEntry> g_redoStack;
    std::string g_undoCheckpointScene;
    Jevaing::EntityId g_undoCheckpointSelection = Jevaing::InvalidEntityId;
    bool g_undoCheckpointValid = false;

    // Restores a snapshot into EditScene. On failure (corrupt/unparseable
    // text, which should not happen for our own snapshots but is defended
    // against anyway) EditScene is left completely untouched, so a bad
    // restore never loses the user's current state.
    bool ApplyUndoSnapshot(const std::string& content, Jevaing::EntityId selection)
    {
        Jevaing::Scene restored{ "Untitled" };
        std::string error;
        if (!Jevaing::Scene::LoadFromString(content,
            Jevaing::Project::ResolvePath(g_editor.Project, g_editor.Project.AssetRoot), restored, error))
        {
            Jevaing::Internal::Logger::Error("Undo/Redo: could not restore scene snapshot: " + error);
            return false;
        }
        g_editor.EditScene = std::move(restored);
        g_editor.SelectedEntity = selection;
        g_editor.DirtyScene = true;
        return true;
    }

    // Call whenever g_editor.EditScene is replaced wholesale (open project,
    // load another scene, close project): previous undo history refers to a
    // scene that no longer exists.
    void ResetUndoHistory()
    {
        g_undoStack.clear();
        g_redoStack.clear();
        g_undoCheckpointScene = g_editor.EditScene.SaveToString();
        g_undoCheckpointSelection = g_editor.SelectedEntity;
        g_undoCheckpointValid = true;
        g_sceneChangedSinceUndoCheckpoint = false;
    }

    void PushUndoEntry(std::string before, std::string after,
        Jevaing::EntityId selectionBefore, Jevaing::EntityId selectionAfter)
    {
        UndoEntry entry;
        entry.Before = std::move(before);
        entry.After = std::move(after);
        entry.SelectionBefore = selectionBefore;
        entry.SelectionAfter = selectionAfter;
        g_undoStack.push_back(std::move(entry));
        if (g_undoStack.size() > g_maxUndoEntries)
            g_undoStack.erase(g_undoStack.begin());
        g_redoStack.clear();
    }

    // True while the user is mid-interaction (typing, dragging a slider, the
    // Scene View Transform gizmo or a collider edit handle): UpdateUndoSystem
    // waits for this to go false before closing out the current undo entry.
    bool IsEditingSceneRightNow()
    {
        return ImGui::IsAnyItemActive() ||
            g_editor.TransformGizmoAxis != GizmoAxisNone ||
            g_editor.ColliderEditHandle != ColliderHandleNone;
    }

    // Runs once per frame. Does nothing at all (no serialization, no
    // allocation beyond the flag check) unless something actually changed
    // since the last checkpoint and the user just finished editing it.
    void UpdateUndoSystem()
    {
        if (!g_editor.HasProject || g_editor.Playing || !g_undoCheckpointValid) return;
        if (IsEditingSceneRightNow()) return;
        if (!g_sceneChangedSinceUndoCheckpoint) return;
        std::string currentState = g_editor.EditScene.SaveToString();
        PushUndoEntry(g_undoCheckpointScene, currentState,
            g_undoCheckpointSelection, g_editor.SelectedEntity);
        g_undoCheckpointScene = std::move(currentState);
        g_undoCheckpointSelection = g_editor.SelectedEntity;
        g_sceneChangedSinceUndoCheckpoint = false;
    }

    void PerformUndo()
    {
        if (g_editor.Playing || g_undoStack.empty()) return;
        const UndoEntry& entry = g_undoStack.back();
        if (!ApplyUndoSnapshot(entry.Before, entry.SelectionBefore)) return;
        g_undoCheckpointScene = entry.Before;
        g_undoCheckpointSelection = entry.SelectionBefore;
        g_sceneChangedSinceUndoCheckpoint = false;
        // Copy (not move) the entry onto the other stack: it must remain
        // valid in both places so repeated Undo/Redo cycles over the same
        // entry keep working indefinitely.
        g_redoStack.push_back(entry);
        g_undoStack.pop_back();
    }

    void PerformRedo()
    {
        if (g_editor.Playing || g_redoStack.empty()) return;
        const UndoEntry& entry = g_redoStack.back();
        if (!ApplyUndoSnapshot(entry.After, entry.SelectionAfter)) return;
        g_undoCheckpointScene = entry.After;
        g_undoCheckpointSelection = entry.SelectionAfter;
        g_sceneChangedSinceUndoCheckpoint = false;
        g_undoStack.push_back(entry);
        g_redoStack.pop_back();
    }

    // Renders the active collider's handles for the selected entity and
    // applies drags directly to its component fields. Mirrors the existing
    // Transform gizmo's input pattern (click to grab, drag while held,
    // Escape to cancel, release to commit).
    void RenderColliderEditHandles(ImDrawList* drawList, const ImVec2& mouse,
        const ImVec2& center, float scale, const Jevaing::Vec3& offset, bool allowInput)
    {
        if (g_editor.ColliderEditTarget == ColliderEditKind::None) return;
        if (g_editor.ColliderEditEntityId != g_editor.SelectedEntity)
        {
            // Selection moved to a different entity: exit collider editing
            // rather than silently continuing to edit whatever the newly
            // selected entity happens to have.
            g_editor.ColliderEditTarget = ColliderEditKind::None;
            return;
        }
        Jevaing::Scene& editScene = EditableScene();
        Jevaing::SceneEntity* entity = editScene.FindEntity(g_editor.SelectedEntity);
        const ColliderEditKind kind = entity
            ? ValidatedColliderEditKind(*entity, g_editor.ColliderEditTarget)
            : ColliderEditKind::None;
        if (!entity || kind == ColliderEditKind::None)
        {
            // The targeted component was removed from the Inspector (or the
            // entity itself was deleted) while editing: turn editing off
            // instead of silently falling back to a different collider.
            g_editor.ColliderEditTarget = ColliderEditKind::None;
            return;
        }

        const ColliderProjector projector = MakeColliderProjector(editScene, *entity, center, scale, offset);
        const ImU32 handleColor = IM_COL32(255, 210, 70, 255);
        const ImU32 offsetColor = IM_COL32(255, 255, 255, 255);

        struct Handle { int Id; Jevaing::Vec3 Position; };
        std::vector<Handle> handles;

        Jevaing::Vec3 offsetWorld{};
        if (kind == ColliderEditKind::Box2D)
        {
            const auto& box = *entity->BoxCollider2D;
            offsetWorld = { box.Offset.X * projector.Scale.X, box.Offset.Y * projector.Scale.Y, 0.0f };
            const float hx = box.Size.X * projector.Scale.X * 0.5f, hy = box.Size.Y * projector.Scale.Y * 0.5f;
            handles = {
                { ColliderHandlePlusX, offsetWorld + kColliderAxisX * hx },
                { ColliderHandleMinusX, offsetWorld - kColliderAxisX * hx },
                { ColliderHandlePlusY, offsetWorld + kColliderAxisY * hy },
                { ColliderHandleMinusY, offsetWorld - kColliderAxisY * hy },
            };
        }
        else if (kind == ColliderEditKind::Circle2D)
        {
            const auto& circle = *entity->CircleCollider2D;
            offsetWorld = { circle.Offset.X * projector.Scale.X, circle.Offset.Y * projector.Scale.Y, 0.0f };
            const float radius = circle.Radius * std::max(projector.Scale.X, projector.Scale.Y);
            handles = { { ColliderHandleRadius, offsetWorld + kColliderAxisX * radius } };
        }
        else if (kind == ColliderEditKind::Box3D)
        {
            const auto& box = *entity->BoxCollider3D;
            offsetWorld = box.Offset;
            const Jevaing::Vec3 half{ box.Size.X * projector.Scale.X * 0.5f,
                box.Size.Y * projector.Scale.Y * 0.5f, box.Size.Z * projector.Scale.Z * 0.5f };
            handles = {
                { ColliderHandlePlusX, offsetWorld + kColliderAxisX * half.X },
                { ColliderHandleMinusX, offsetWorld - kColliderAxisX * half.X },
                { ColliderHandlePlusY, offsetWorld + kColliderAxisY * half.Y },
                { ColliderHandleMinusY, offsetWorld - kColliderAxisY * half.Y },
                { ColliderHandlePlusZ, offsetWorld + kColliderAxisZ * half.Z },
                { ColliderHandleMinusZ, offsetWorld - kColliderAxisZ * half.Z },
            };
        }
        else if (kind == ColliderEditKind::Sphere3D)
        {
            const auto& sphere = *entity->SphereCollider3D;
            offsetWorld = sphere.Offset;
            const float radius = sphere.Radius * std::max({ projector.Scale.X, projector.Scale.Y, projector.Scale.Z });
            handles = { { ColliderHandleRadius, offsetWorld + kColliderAxisX * radius } };
        }
        else // Capsule3D
        {
            const auto& capsule = *entity->CapsuleCollider3D;
            offsetWorld = capsule.Offset;
            const float radius = capsule.Radius * std::max({ projector.Scale.X, projector.Scale.Y, projector.Scale.Z });
            const float half = capsule.Height * projector.Scale.Y * 0.5f;
            handles = {
                { ColliderHandleRadius, offsetWorld + kColliderAxisX * radius },
                { ColliderHandleHeight, offsetWorld + kColliderAxisY * half },
            };
        }

        int hoveredHandle = ColliderHandleNone;
        if (g_editor.ColliderEditHandle != ColliderHandleNone)
        {
            hoveredHandle = g_editor.ColliderEditHandle;
        }
        else if (allowInput)
        {
            float bestDistance = 10.0f;
            const ImVec2 offsetScreen = projector.Project(offsetWorld);
            if (std::hypot(mouse.x - offsetScreen.x, mouse.y - offsetScreen.y) <= bestDistance)
                hoveredHandle = ColliderHandleOffset;
            for (const Handle& handle : handles)
            {
                const ImVec2 screen = projector.Project(handle.Position);
                const float distance = std::hypot(mouse.x - screen.x, mouse.y - screen.y);
                if (distance <= bestDistance) { bestDistance = distance; hoveredHandle = handle.Id; }
            }
        }

        if (allowInput && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hoveredHandle != ColliderHandleNone)
        {
            g_editor.ColliderEditHandle = hoveredHandle;
            g_editor.ColliderDragEntity = entity->Id;
            g_editor.ColliderDragMouse = mouse;
            if (entity->BoxCollider2D) g_editor.ColliderDragBox2DStart = *entity->BoxCollider2D;
            if (entity->CircleCollider2D) g_editor.ColliderDragCircle2DStart = *entity->CircleCollider2D;
            if (entity->BoxCollider3D) g_editor.ColliderDragBox3DStart = *entity->BoxCollider3D;
            if (entity->SphereCollider3D) g_editor.ColliderDragSphere3DStart = *entity->SphereCollider3D;
            if (entity->CapsuleCollider3D) g_editor.ColliderDragCapsule3DStart = *entity->CapsuleCollider3D;
        }

        Jevaing::SceneEntity* dragged = editScene.FindEntity(g_editor.ColliderDragEntity);
        if (dragged && g_editor.ColliderEditHandle != ColliderHandleNone)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                g_editor.ColliderEditHandle = ColliderHandleNone;
                g_editor.ColliderDragEntity = Jevaing::InvalidEntityId;
            }
            else if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                const ImVec2 delta(mouse.x - g_editor.ColliderDragMouse.x, mouse.y - g_editor.ColliderDragMouse.y);
                const int handle = g_editor.ColliderEditHandle;
                const Jevaing::Vec3 originLocal = offsetWorld;

                // amount is measured along the positive axis direction
                // regardless of which handle (+ or -) is being dragged;
                // the centre always shifts by half of it, while the size
                // grows with it for the + handle and shrinks for the -
                // handle (the opposite face/edge stays fixed in place).
                auto resizeAxis = [&](const Jevaing::Vec3& axisUnit, float& offsetField,
                    float& sizeField, float startOffset, float startSize, float sign, float axisScale)
                {
                    // AxisAmount is in scaled-local units (same space as the
                    // rendered handles); divide by the entity's world scale
                    // on this axis to get the amount in the component's own,
                    // pre-scale Size/Offset units.
                    const float scaleGuard = std::fabs(axisScale) < 0.0001f ? 1.0f : axisScale;
                    const float amount = projector.AxisAmount(delta, originLocal, axisUnit) / scaleGuard;
                    offsetField = ApplyColliderAxisOffset(startOffset, amount);
                    sizeField = ApplyColliderAxisSize(startSize, amount, sign);
                };

                if (handle == ColliderHandleOffset)
                {
                    const float amountX = projector.AxisAmount(delta, originLocal, kColliderAxisX);
                    const float amountY = projector.AxisAmount(delta, originLocal, kColliderAxisY);
                    const float amountZ = g_projectMode == EditorProjectMode::ThreeD
                        ? projector.AxisAmount(delta, originLocal, kColliderAxisZ) : 0.0f;
                    if (kind == ColliderEditKind::Box2D)
                        entity->BoxCollider2D->Offset = { g_editor.ColliderDragBox2DStart.Offset.X + amountX / projector.Scale.X,
                            g_editor.ColliderDragBox2DStart.Offset.Y + amountY / projector.Scale.Y };
                    else if (kind == ColliderEditKind::Circle2D)
                        entity->CircleCollider2D->Offset = { g_editor.ColliderDragCircle2DStart.Offset.X + amountX / projector.Scale.X,
                            g_editor.ColliderDragCircle2DStart.Offset.Y + amountY / projector.Scale.Y };
                    else if (kind == ColliderEditKind::Box3D)
                        entity->BoxCollider3D->Offset = g_editor.ColliderDragBox3DStart.Offset +
                            Jevaing::Vec3{ amountX, amountY, amountZ };
                    else if (kind == ColliderEditKind::Sphere3D)
                        entity->SphereCollider3D->Offset = g_editor.ColliderDragSphere3DStart.Offset +
                            Jevaing::Vec3{ amountX, amountY, amountZ };
                    else if (kind == ColliderEditKind::Capsule3D)
                        entity->CapsuleCollider3D->Offset = g_editor.ColliderDragCapsule3DStart.Offset +
                            Jevaing::Vec3{ amountX, amountY, amountZ };
                }
                else if (handle == ColliderHandleRadius)
                {
                    const float amount = projector.AxisAmount(delta, originLocal, kColliderAxisX);
                    if (kind == ColliderEditKind::Circle2D)
                        entity->CircleCollider2D->Radius = std::max(kMinColliderExtent,
                            g_editor.ColliderDragCircle2DStart.Radius + amount / std::max(projector.Scale.X, projector.Scale.Y));
                    else if (kind == ColliderEditKind::Sphere3D)
                        entity->SphereCollider3D->Radius = std::max(kMinColliderExtent,
                            g_editor.ColliderDragSphere3DStart.Radius +
                            amount / std::max({ projector.Scale.X, projector.Scale.Y, projector.Scale.Z }));
                    else if (kind == ColliderEditKind::Capsule3D)
                        entity->CapsuleCollider3D->Radius = std::max(kMinColliderExtent,
                            g_editor.ColliderDragCapsule3DStart.Radius +
                            amount / std::max({ projector.Scale.X, projector.Scale.Y, projector.Scale.Z }));
                }
                else if (handle == ColliderHandleHeight && kind == ColliderEditKind::Capsule3D)
                {
                    const float amount = projector.AxisAmount(delta, originLocal, kColliderAxisY);
                    entity->CapsuleCollider3D->Height = std::max(kMinColliderExtent,
                        g_editor.ColliderDragCapsule3DStart.Height + amount * 2.0f / projector.Scale.Y);
                }
                else if (kind == ColliderEditKind::Box2D)
                {
                    auto& box = *entity->BoxCollider2D;
                    const auto& start = g_editor.ColliderDragBox2DStart;
                    if (handle == ColliderHandlePlusX) resizeAxis(kColliderAxisX, box.Offset.X, box.Size.X, start.Offset.X, start.Size.X, 1.0f, projector.Scale.X);
                    else if (handle == ColliderHandleMinusX) resizeAxis(kColliderAxisX, box.Offset.X, box.Size.X, start.Offset.X, start.Size.X, -1.0f, projector.Scale.X);
                    else if (handle == ColliderHandlePlusY) resizeAxis(kColliderAxisY, box.Offset.Y, box.Size.Y, start.Offset.Y, start.Size.Y, 1.0f, projector.Scale.Y);
                    else if (handle == ColliderHandleMinusY) resizeAxis(kColliderAxisY, box.Offset.Y, box.Size.Y, start.Offset.Y, start.Size.Y, -1.0f, projector.Scale.Y);
                }
                else if (kind == ColliderEditKind::Box3D)
                {
                    auto& box = *entity->BoxCollider3D;
                    const auto& start = g_editor.ColliderDragBox3DStart;
                    if (handle == ColliderHandlePlusX) resizeAxis(kColliderAxisX, box.Offset.X, box.Size.X, start.Offset.X, start.Size.X, 1.0f, projector.Scale.X);
                    else if (handle == ColliderHandleMinusX) resizeAxis(kColliderAxisX, box.Offset.X, box.Size.X, start.Offset.X, start.Size.X, -1.0f, projector.Scale.X);
                    else if (handle == ColliderHandlePlusY) resizeAxis(kColliderAxisY, box.Offset.Y, box.Size.Y, start.Offset.Y, start.Size.Y, 1.0f, projector.Scale.Y);
                    else if (handle == ColliderHandleMinusY) resizeAxis(kColliderAxisY, box.Offset.Y, box.Size.Y, start.Offset.Y, start.Size.Y, -1.0f, projector.Scale.Y);
                    else if (handle == ColliderHandlePlusZ) resizeAxis(kColliderAxisZ, box.Offset.Z, box.Size.Z, start.Offset.Z, start.Size.Z, 1.0f, projector.Scale.Z);
                    else if (handle == ColliderHandleMinusZ) resizeAxis(kColliderAxisZ, box.Offset.Z, box.Size.Z, start.Offset.Z, start.Size.Z, -1.0f, projector.Scale.Z);
                }
                MarkSceneChanged();
            }
            else
            {
                g_editor.ColliderEditHandle = ColliderHandleNone;
                g_editor.ColliderDragEntity = Jevaing::InvalidEntityId;
            }
        }

        drawList->AddCircleFilled(projector.Project(offsetWorld), hoveredHandle == ColliderHandleOffset ? 7.0f : 5.0f,
            offsetColor, 16);
        for (const Handle& handle : handles)
            ColliderHandleWidget(drawList, projector.Project(handle.Position), handle.Id, hoveredHandle, handleColor);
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

    // --- Visual Canvas/RectTransform editor (0.0.15) ------------------------
    // Shown automatically whenever the selected entity resolves a UI rect
    // (Scene::ComputeUIRect), in both 2D and 3D Scene View, instead of the
    // normal move/rotate/scale gizmo: a RectTransform has no meaningful 3D
    // position to show a world gizmo for, and Unity's own Scene View shows
    // rect handles for UI elements the same way.
    enum RectHandle
    {
        RectHandleNone = 0,
        RectHandleTopLeft = 1,
        RectHandleTopRight = 2,
        RectHandleBottomRight = 3,
        RectHandleBottomLeft = 4,
        RectHandleMove = 5
    };

    // NDC (-1..1, +Y up) to Scene View screen pixels, over the full
    // render-target rect (origin..origin+size): matches exactly how
    // Scene::Render(Graphics2D&, ...) places UI (screen-space, independent
    // of the 3D/2D world camera), so the gizmo always lines up with the
    // real render.
    ImVec2 UIRectPointToScreen(const Jevaing::Vec2& ndc, const ImVec2& origin, const ImVec2& size)
    {
        return { origin.x + (ndc.X * 0.5f + 0.5f) * size.x,
                 origin.y + (1.0f - (ndc.Y * 0.5f + 0.5f)) * size.y };
    }

    // Screen-pixel delta to the UI pixel units AnchoredPosition/SizeDelta
    // are stored in, for a given Canvas's reference resolution: the inverse
    // of Scene::ComputeUIRect's own NDC conversion (Center/Size scale by
    // 2/resolution per axis), verified by --ui-rect-math-test.
    Jevaing::Vec2 ScreenDeltaToUIPixels(const ImVec2& delta, const ImVec2& size,
        const Jevaing::Vec2& referenceResolution)
    {
        return {
            (delta.x / size.x) * referenceResolution.X,
            -(delta.y / size.y) * referenceResolution.Y
        };
    }

    bool SelectUIEntityAtPoint(const ImVec2& point, const ImVec2& origin, const ImVec2& size)
    {
        Jevaing::Scene& scene = EditableScene();
        const std::vector<Jevaing::SceneEntity>& entities = scene.GetEntities();
        // Reverse order: later entities draw on top (matches the sorting-
        // order-independent fallback used everywhere else for click-to-select).
        for (auto it = entities.rbegin(); it != entities.rend(); ++it)
        {
            if (!it->RectTransform || (!it->UIImage && !it->UIText && !it->UIButton)) continue;
            const auto rect = scene.ComputeUIRect(it->Id);
            if (!rect) continue;
            const Jevaing::Vec2 halfSize = { rect->Size.X * 0.5f, rect->Size.Y * 0.5f };
            const ImVec2 topLeft = UIRectPointToScreen(
                { rect->Center.X - halfSize.X, rect->Center.Y + halfSize.Y }, origin, size);
            const ImVec2 bottomRight = UIRectPointToScreen(
                { rect->Center.X + halfSize.X, rect->Center.Y - halfSize.Y }, origin, size);
            if (point.x >= topLeft.x && point.x <= bottomRight.x &&
                point.y >= topLeft.y && point.y <= bottomRight.y)
            {
                g_editor.SelectedEntity = it->Id;
                return true;
            }
        }
        return false;
    }

    // True when the mouse is over one of the currently selected entity's own
    // RectTransform handles: those sit exactly on the rect's boundary, so
    // without this check a click there would also match the plain
    // click-to-select hit test (SelectUIEntityAtPoint) and immediately
    // re-process the selection in the same frame, suppressing the drag
    // before it starts — the same conflict HitTransformGizmo/
    // overTransformGizmo already guards against for the move/rotate/scale
    // gizmo.
    bool HitRectTransformHandle(const ImVec2& mouse, const ImVec2& origin, const ImVec2& size)
    {
        const auto rect = EditableScene().ComputeUIRect(g_editor.SelectedEntity);
        if (!rect) return false;
        const Jevaing::Vec2 halfSize = { rect->Size.X * 0.5f, rect->Size.Y * 0.5f };
        const ImVec2 corners[4] = {
            UIRectPointToScreen({ rect->Center.X - halfSize.X, rect->Center.Y + halfSize.Y }, origin, size),
            UIRectPointToScreen({ rect->Center.X + halfSize.X, rect->Center.Y + halfSize.Y }, origin, size),
            UIRectPointToScreen({ rect->Center.X + halfSize.X, rect->Center.Y - halfSize.Y }, origin, size),
            UIRectPointToScreen({ rect->Center.X - halfSize.X, rect->Center.Y - halfSize.Y }, origin, size)
        };
        for (const ImVec2& corner : corners)
            if (PointNear(mouse, corner, 8.0f)) return true;
        return false;
    }

    void RenderRectTransformEditHandles(ImDrawList* drawList, const ImVec2& mouse,
        const ImVec2& origin, const ImVec2& size, bool allowInput)
    {
        Jevaing::Scene& editScene = EditableScene();
        const Jevaing::SceneEntity* entity = editScene.FindEntity(g_editor.SelectedEntity);
        if (!entity || !entity->RectTransform) return;
        const auto rect = editScene.ComputeUIRect(entity->Id);
        if (!rect) return;

        const Jevaing::Vec2 halfSize = { rect->Size.X * 0.5f, rect->Size.Y * 0.5f };
        const ImVec2 topLeft = UIRectPointToScreen(
            { rect->Center.X - halfSize.X, rect->Center.Y + halfSize.Y }, origin, size);
        const ImVec2 topRight = UIRectPointToScreen(
            { rect->Center.X + halfSize.X, rect->Center.Y + halfSize.Y }, origin, size);
        const ImVec2 bottomRight = UIRectPointToScreen(
            { rect->Center.X + halfSize.X, rect->Center.Y - halfSize.Y }, origin, size);
        const ImVec2 bottomLeft = UIRectPointToScreen(
            { rect->Center.X - halfSize.X, rect->Center.Y - halfSize.Y }, origin, size);

        const ImU32 outline = IM_COL32(120, 200, 255, 255);
        drawList->AddQuad(topLeft, topRight, bottomRight, bottomLeft, outline, 1.5f);

        int hoveredHandle = RectHandleNone;
        if (g_editor.RectDragEntity == entity->Id && g_editor.RectEditHandle != RectHandleNone)
        {
            hoveredHandle = g_editor.RectEditHandle;
        }
        else if (allowInput)
        {
            if (PointNear(mouse, topLeft, 8.0f)) hoveredHandle = RectHandleTopLeft;
            else if (PointNear(mouse, topRight, 8.0f)) hoveredHandle = RectHandleTopRight;
            else if (PointNear(mouse, bottomRight, 8.0f)) hoveredHandle = RectHandleBottomRight;
            else if (PointNear(mouse, bottomLeft, 8.0f)) hoveredHandle = RectHandleBottomLeft;
            else if (mouse.x >= topLeft.x && mouse.x <= bottomRight.x &&
                mouse.y >= topLeft.y && mouse.y <= bottomRight.y)
                hoveredHandle = RectHandleMove;
        }

        if (allowInput && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hoveredHandle != RectHandleNone)
        {
            g_editor.RectEditHandle = hoveredHandle;
            g_editor.RectDragEntity = entity->Id;
            g_editor.RectDragMouse = mouse;
            g_editor.RectDragStart = *entity->RectTransform;
        }

        Jevaing::SceneEntity* dragged = editScene.FindEntity(g_editor.RectDragEntity);
        if (dragged && dragged->RectTransform && g_editor.RectEditHandle != RectHandleNone)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                *dragged->RectTransform = g_editor.RectDragStart;
                g_editor.RectEditHandle = RectHandleNone;
                g_editor.RectDragEntity = Jevaing::InvalidEntityId;
                MarkSceneChanged();
            }
            else if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                const ImVec2 screenDelta(mouse.x - g_editor.RectDragMouse.x, mouse.y - g_editor.RectDragMouse.y);
                const Jevaing::Vec2 uiDelta =
                    ScreenDeltaToUIPixels(screenDelta, size, rect->ReferenceResolution);
                const int handle = g_editor.RectEditHandle;
                const Jevaing::RectTransformComponent& start = g_editor.RectDragStart;
                if (handle == RectHandleMove)
                {
                    dragged->RectTransform->AnchoredPosition = {
                        start.AnchoredPosition.X + uiDelta.X,
                        start.AnchoredPosition.Y + uiDelta.Y
                    };
                }
                else
                {
                    const float signX = (handle == RectHandleTopRight || handle == RectHandleBottomRight) ? 1.0f : -1.0f;
                    const float signY = (handle == RectHandleTopLeft || handle == RectHandleTopRight) ? 1.0f : -1.0f;
                    dragged->RectTransform->AnchoredPosition.X =
                        ApplyColliderAxisOffset(start.AnchoredPosition.X, uiDelta.X);
                    dragged->RectTransform->SizeDelta.X =
                        ApplyColliderAxisSize(start.SizeDelta.X, uiDelta.X, signX);
                    dragged->RectTransform->AnchoredPosition.Y =
                        ApplyColliderAxisOffset(start.AnchoredPosition.Y, uiDelta.Y);
                    dragged->RectTransform->SizeDelta.Y =
                        ApplyColliderAxisSize(start.SizeDelta.Y, uiDelta.Y, signY);
                }
                MarkSceneChanged();
            }
            else
            {
                g_editor.RectEditHandle = RectHandleNone;
                g_editor.RectDragEntity = Jevaing::InvalidEntityId;
            }
        }

        const ImU32 handleColor = IM_COL32(255, 210, 70, 255);
        auto drawHandle = [&](const ImVec2& point, int id)
        {
            const bool isHovered = id == hoveredHandle;
            const float half = isHovered ? 7.0f : 5.5f;
            drawList->AddRectFilled({ point.x - half, point.y - half }, { point.x + half, point.y + half },
                handleColor, 1.0f);
            drawList->AddRect({ point.x - half, point.y - half }, { point.x + half, point.y + half },
                IM_COL32(40, 30, 10, 255), 1.0f);
        };
        drawHandle(topLeft, RectHandleTopLeft);
        drawHandle(topRight, RectHandleTopRight);
        drawHandle(bottomRight, RectHandleBottomRight);
        drawHandle(bottomLeft, RectHandleBottomLeft);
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
        ImGui::SameLine();
        ImGui::Checkbox("Colliders", &g_editor.ShowColliders);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Physics debug: green static, cyan kinematic, orange dynamic,\n"
                "grey disabled; triggers are drawn fainter.");
        if (g_projectMode == EditorProjectMode::ThreeD)
            ImGui::TextDisabled("Alt+LMB/RMB: orbit | RMB+WASD/QE: fly | MMB: pan | F: focus | Ctrl: snap");
        else
            ImGui::TextDisabled("MMB: pan | wheel: zoom | F: focus | Ctrl: snap");

        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 size = ImGui::GetContentRegionAvail();
        g_sceneViewportWidth = std::max(1.0f, size.x);
        g_sceneViewportHeight = std::max(1.0f, size.y);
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

        // Real DirectX render of the scene through the editor's own free
        // camera (perspective or orthographic), same technique as the Game
        // panel; falls back to the old ImDrawList approximation (skybox
        // gradient / solid fill, and the per-entity shape icons further
        // below) only when the offscreen renderer itself is unavailable.
        ID3D11ShaderResourceView* renderedPreview = nullptr;
        if (g_projectMode == EditorProjectMode::ThreeD)
        {
            const Jevaing::PerspectiveCamera sceneCamera = BuildSceneViewCamera(offset, scale);
            renderedPreview = RenderSceneViewPreview3D(EditableScene(), sceneCamera,
                static_cast<int>(size.x), static_cast<int>(size.y));
        }
        else if (g_projectMode == EditorProjectMode::TwoD)
        {
            Jevaing::Scene::Camera2DOverride camera2D;
            camera2D.Position = { offset.X, offset.Y };
            camera2D.OrthographicSize = (size.y * 0.5f) / scale;
            camera2D.ClearBackground = true;
            camera2D.Background = { 22.0f / 255.0f, 24.0f / 255.0f, 28.0f / 255.0f, 1.0f };
            renderedPreview = RenderSceneViewPreview2D(EditableScene(), camera2D,
                static_cast<int>(size.x), static_cast<int>(size.y));
        }

        if (renderedPreview)
        {
            drawList->AddImage(reinterpret_cast<ImTextureID>(renderedPreview), origin, canvasMax);
        }
        else if (g_projectMode == EditorProjectMode::ThreeD && EditableScene().GetSkybox())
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

        const int verticalLineCount = static_cast<int>(size.x / scale) + 4;
        const int horizontalLineCount = static_cast<int>(size.y / scale) + 4;
        if (g_projectMode == EditorProjectMode::ThreeD && !renderedPreview)
        {
            // This fixed +/-20 grid has no notion of camera distance/frustum,
            // which is fine for the old direction-only fake projection but
            // would draw wild, mostly-behind-camera lines through a real
            // perspective camera at typical zoom levels; the real-rendered
            // ground plane already gives spatial context in that case.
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
        else if (g_projectMode == EditorProjectMode::TwoD)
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
        const bool overRectHandle = HitRectTransformHandle(mouse, origin, size);
        bool selectedThisFrame = false;
        if (hovered && !overOrientationGizmo && !overTransformGizmo && !overRectHandle &&
            !io.KeyAlt && g_editor.SceneTool != 0 &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            g_editor.SelectedEntity = Jevaing::InvalidEntityId;
            // UI (Canvas) elements are screen-space overlays drawn on top of
            // everything else, so clicking one takes priority over whatever
            // world object happens to be behind it.
            if (SelectUIEntityAtPoint(mouse, origin, size))
            {
                selectedThisFrame = true;
            }
            else
            {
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
        }

        // Keep objects that project outside the viewport from painting over the
        // Scene toolbar and neighbouring panels.
        drawList->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
        if (!renderedPreview)
        {
            // Real rendering already drew every mesh/sprite; this fake
            // per-entity shape approximation is only needed as a fallback.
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
        }
        if (g_editor.ShowColliders)
        {
            const Jevaing::Scene& debugScene = EditableScene();
            for (const Jevaing::SceneEntity& entity : debugScene.GetEntities())
                DrawColliderDebug(drawList, debugScene, entity, center, scale, offset,
                    entity.Id == g_editor.SelectedEntity);
        }

        const bool allowGizmoInput = hovered && !overOrientationGizmo && !io.KeyAlt && !selectedThisFrame;
        if (g_editor.ColliderEditTarget != ColliderEditKind::None)
            RenderColliderEditHandles(drawList, mouse, center, scale, offset, allowGizmoInput);
        else if (EditableScene().ComputeUIRect(g_editor.SelectedEntity))
            RenderRectTransformEditHandles(drawList, mouse, origin, size, allowGizmoInput);
        else
            RenderTransformGizmo(drawList, mouse, center, scale, offset, allowGizmoInput);
        drawList->PopClipRect();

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

    // Renders into one of the shared offscreen preview renderers (lazily
    // created/resized as needed) and returns its colour texture view, or
    // nullptr if it could not be created/sized (callers fall back to the old
    // ImDrawList-based preview in that case).
    template <typename RenderCallback>
    ID3D11ShaderResourceView* RenderOffscreenPreview(
        std::unique_ptr<Jevaing::Internal::D3D11Renderer>& rendererSlot,
        int& trackedWidth, int& trackedHeight,
        int width, int height, RenderCallback&& renderCallback)
    {
        if (!g_device || !g_context || width <= 0 || height <= 0) return nullptr;
        if (!rendererSlot)
        {
            rendererSlot = std::make_unique<Jevaing::Internal::D3D11Renderer>(
                Jevaing::Internal::RendererConfig{});
            if (!rendererSlot->InitializeOffscreen(g_device, g_context, width, height))
            {
                rendererSlot.reset();
                return nullptr;
            }
            trackedWidth = width;
            trackedHeight = height;
        }
        else if (width != trackedWidth || height != trackedHeight)
        {
            if (!rendererSlot->ResizeOffscreen(width, height)) return nullptr;
            trackedWidth = width;
            trackedHeight = height;
        }

        rendererSlot->BeginFrame();
        renderCallback(*rendererSlot);
        rendererSlot->EndFrame();
        return rendererSlot->GetColorTextureView();
    }

    // Game panel preview: the scene's own camera, exactly like the compiled game.
    ID3D11ShaderResourceView* RenderScenePreview(Jevaing::Scene& scene, int width, int height)
    {
        return RenderOffscreenPreview(g_gamePreviewRenderer, g_gamePreviewWidth, g_gamePreviewHeight,
            width, height,
            [&](Jevaing::Internal::D3D11Renderer& renderer)
            {
                scene.Render(static_cast<Jevaing::Graphics3D&>(renderer));
                scene.Render(static_cast<Jevaing::Graphics2D&>(renderer));
            });
    }

    // Scene View preview: the editor's own free camera, not the scene's.
    ID3D11ShaderResourceView* RenderSceneViewPreview3D(Jevaing::Scene& scene,
        const Jevaing::PerspectiveCamera& camera, int width, int height)
    {
        return RenderOffscreenPreview(g_sceneViewRenderer, g_sceneViewRenderWidth, g_sceneViewRenderHeight,
            width, height,
            [&](Jevaing::Internal::D3D11Renderer& renderer)
            {
                scene.Render(static_cast<Jevaing::Graphics3D&>(renderer), &camera);
                // Canvas/UI is screen-space overlay, independent of the 3D
                // camera, same as the Game panel; this is what lets Canvas
                // elements be seen and visually edited in 3D Scene View too.
                scene.Render(static_cast<Jevaing::Graphics2D&>(renderer));
            });
    }

    ID3D11ShaderResourceView* RenderSceneViewPreview2D(Jevaing::Scene& scene,
        const Jevaing::Scene::Camera2DOverride& camera, int width, int height)
    {
        return RenderOffscreenPreview(g_sceneViewRenderer, g_sceneViewRenderWidth, g_sceneViewRenderHeight,
            width, height,
            [&](Jevaing::Internal::D3D11Renderer& renderer)
            {
                scene.Render(static_cast<Jevaing::Graphics2D&>(renderer), &camera);
            });
    }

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
        if (g_editor.PlayBuildPending || !g_editor.PlayMessage.empty())
        {
            if (g_editor.PlayBuildPending)
            {
                const double seconds = std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - g_editor.PlayBuildStarted).count();
                const char* phase = g_editor.PlayBuildProgress
                    ? Jevaing::Internal::BuildPhaseToString(g_editor.PlayBuildProgress->Phase.load())
                    : "Compiling";
                ImGui::Text("%s  (%.0f s)", phase, seconds);
                // Indeterminate progress: compilers do not report a percentage.
                ImGui::ProgressBar(-1.0f * static_cast<float>(ImGui::GetTime()), ImVec2(-1.0f, 0.0f),
                    g_editor.PlayBuildCanceled ? "Canceling..." : "Compiling C/C++ for Play");
                ImGui::TextWrapped("%s", g_editor.PlayBuildLog.empty()
                    ? "Starting CMake..." : g_editor.PlayBuildLog.back().c_str());
                ImGui::BeginDisabled(g_editor.PlayBuildCanceled);
                if (ImGui::Button("Cancel")) CancelPlayBuild(false);
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::TextDisabled("The editor stays usable while compiling.");
            }
            else
            {
                ImGui::TextWrapped("%s", g_editor.PlayMessage.c_str());
                if (!g_editor.PlayBuildErrors.empty())
                {
                    ImGui::SeparatorText("Errors");
                    const size_t count = std::min<size_t>(g_editor.PlayBuildErrors.size(), 12);
                    for (size_t index = 0; index < count; ++index)
                        ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.38f, 1.0f), "%s",
                            g_editor.PlayBuildErrors[index].c_str());
                    if (g_editor.PlayBuildErrors.size() > count)
                        ImGui::TextDisabled("... %zu more in Console.",
                            g_editor.PlayBuildErrors.size() - count);
                }
                if (ImGui::Button("Back to preview"))
                {
                    g_editor.PlayMessage.clear();
                    g_editor.PlayBuildErrors.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Retry Play")) StartPlayMode();
            }
            if (!g_editor.PlayBuildLog.empty())
            {
                ImGui::Checkbox("Show build log", &g_editor.ShowPlayBuildLog);
                if (g_editor.ShowPlayBuildLog &&
                    ImGui::BeginChild("PlayBuildLog", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders,
                        ImGuiWindowFlags_HorizontalScrollbar))
                {
                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(g_editor.PlayBuildLog.size()));
                    while (clipper.Step())
                        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line)
                            ImGui::TextUnformatted(g_editor.PlayBuildLog[static_cast<size_t>(line)].c_str());
                    if (g_editor.PlayBuildPending &&
                        ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20.0f)
                        ImGui::SetScrollHereY(1.0f);
                    ImGui::EndChild();
                }
                else if (g_editor.ShowPlayBuildLog)
                    ImGui::EndChild();
            }
            ImGui::End();
            return;
        }
        ImGui::TextDisabled(g_editor.Playing
            ? (g_editor.Paused ? "Simulate Scene - paused (Step: F10)" : "Simulate Scene - physics only, C++ not compiled")
            : "Scene preview - Play compiles C++ and runs the real game here");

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
        ID3D11ShaderResourceView* rendered = RenderScenePreview(scene,
            static_cast<int>(width), static_cast<int>(height));
        if (rendered)
        {
            drawList->AddImage(reinterpret_cast<ImTextureID>(rendered), frameMin, frameMax);
        }
        else
        {
            // Offscreen rendering unavailable (e.g. device not ready yet):
            // fall back to the old ImDrawList-based preview instead of a
            // blank panel.
            drawList->PushClipRect(frameMin, frameMax, true);
            if (g_projectMode == EditorProjectMode::TwoD)
            {
                GamePreview2D preview(drawList, frameMin, frameMax);
                scene.Render(preview);
            }
            else
            {
                GamePreview3D preview(drawList, frameMin, frameMax);
                scene.Render(preview);
                preview.Flush();
                GamePreview2D overlayPreview(drawList, frameMin, frameMax);
                scene.Render(overlayPreview);
            }
            drawList->PopClipRect();
        }
        if (scene.GetEntities().empty())
            drawList->AddText(ImVec2(frameMin.x + 12.0f, frameMin.y + 12.0f),
                IM_COL32(215, 220, 230, 255), "Press Play to run the game's C++ visuals.");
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

    void CreateProjectAssetFromMenu(const std::filesystem::path& directory);
    void InvalidateProjectListings();

    bool WriteProjectTextFile(const std::filesystem::path& path, const std::string& text)
    {
        if (std::filesystem::exists(path))
        {
            Jevaing::Internal::Logger::Warning("File already exists: " + path.string());
            return false;
        }

        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec)
        {
            Jevaing::Internal::Logger::Error("Cannot create folder " + path.parent_path().string() +
                ": " + ec.message());
            return false;
        }
        std::ofstream file(path);
        if (!file)
        {
            Jevaing::Internal::Logger::Error("Failed to create file: " + path.string());
            return false;
        }

        file << text;
        if (!file)
        {
            Jevaing::Internal::Logger::Error("Failed to write file (disk full or read-only?): " + path.string());
            return false;
        }
        InvalidateProjectListings();
        Jevaing::Internal::Logger::Info("Created file: " + path.string());
        return true;
    }

    // Only plain files and folders are shown. Symbolic links, junctions and
    // other reparse points could point outside the project root.
    bool IsPlainProjectEntry(const std::filesystem::directory_entry& entry)
    {
        std::error_code ec;
        const auto type = entry.symlink_status(ec).type();
        if (ec) return false;
        if (type != std::filesystem::file_type::regular &&
            type != std::filesystem::file_type::directory) return false;
        const DWORD attributes = GetFileAttributesW(entry.path().c_str());
        return attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
    }

    struct CachedDirectoryListing
    {
        std::vector<std::filesystem::directory_entry> Entries;
        std::chrono::steady_clock::time_point Listed{};
    };
    std::unordered_map<std::string, CachedDirectoryListing> g_projectListingCache;

    void InvalidateProjectListings()
    {
        g_projectListingCache.clear();
        g_scriptStatusCache.clear();
    }

    // Folder tree and asset grid redraw every frame; listing a directory each
    // frame is wasteful on large projects, so listings are reused briefly.
    std::vector<std::filesystem::directory_entry> ProjectEntries(
        const std::filesystem::path& directory)
    {
        const auto now = std::chrono::steady_clock::now();
        const std::string key = directory.string();
        auto cached = g_projectListingCache.find(key);
        if (cached != g_projectListingCache.end() &&
            now - cached->second.Listed < std::chrono::milliseconds(750))
            return cached->second.Entries;

        std::vector<std::filesystem::directory_entry> entries;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(directory, ec), end;
             !ec && it != end; it.increment(ec))
        {
            if (!IsPlainProjectEntry(*it)) continue;
            const std::string name = it->path().filename().string();
            // Hide placeholders and editor/VCS internals (build caches, Play staging).
            if (name == ".keep" || name == ".git" || name.rfind(".jevaing-", 0) == 0) continue;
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
        if (g_projectListingCache.size() > 256) g_projectListingCache.clear();
        g_projectListingCache[key] = { entries, now };
        return entries;
    }

    // Resolves symlinks/junctions/".." and checks the result stays inside the
    // project directory. Every Project-panel write goes through this.
    bool ResolveInsideProject(const std::filesystem::path& path,
        std::filesystem::path& resolved, std::string& error)
    {
        std::error_code ec;
        const auto root = std::filesystem::weakly_canonical(g_editor.Project.ProjectDirectory, ec);
        if (!ec) resolved = std::filesystem::weakly_canonical(path, ec);
        if (ec)
        {
            error = "Invalid path: " + path.string() + " (" + ec.message() + ")";
            return false;
        }
        const auto relative = resolved.lexically_relative(root);
        if (relative.empty() || *relative.begin() == "..")
        {
            error = "Path is outside the project root: " + path.string();
            return false;
        }
        return true;
    }

    bool PathIsWithin(const std::filesystem::path& root, const std::filesystem::path& path)
    {
        const auto relative = path.lexically_relative(root);
        return !relative.empty() && *relative.begin() != "..";
    }

    std::filesystem::path CanonicalCurrentScene()
    {
        std::error_code ec;
        if (g_editor.CurrentScenePath.empty()) return {};
        const auto scene = std::filesystem::weakly_canonical(g_editor.CurrentScenePath, ec);
        return ec ? std::filesystem::path{} : scene;
    }

    bool IsProtectedProjectPath(const std::filesystem::path& resolved)
    {
        // The open scene and every folder containing it must stay in place.
        const std::filesystem::path scene = CanonicalCurrentScene();
        if (!scene.empty() && PathIsWithin(resolved, scene)) return true;
        std::error_code ec;
        const std::filesystem::path project(g_editor.Project.ProjectDirectory);
        const std::filesystem::path protectedPaths[] = {
            project,
            project / g_editor.Project.AssetRoot,
            project / g_editor.Project.SceneRoot,
            project / "Source",
            project / "jevaing.project",
            project / "CMakeLists.txt",
            g_editor.CurrentScenePath
        };
        for (const auto& candidate : protectedPaths)
        {
            if (candidate.empty()) continue;
            if (std::filesystem::weakly_canonical(candidate, ec) == resolved && !ec) return true;
        }
        return false;
    }

    bool ValidProjectFileName(const std::string& name)
    {
        const std::filesystem::path path(name);
        if (name.empty() || name.size() > 200 || path.has_parent_path() ||
            name == "." || name == ".." || name.back() == '.' || name.back() == ' ' ||
            name.find_first_of("<>:\"/\\|?*") != std::string::npos)
            return false;
        for (unsigned char c : name) if (c < 32) return false;
        return true;
    }

    std::string ProjectRelative(const std::filesystem::path& path)
    {
        std::error_code ec;
        const auto root = std::filesystem::weakly_canonical(g_editor.Project.ProjectDirectory, ec);
        const auto resolved = std::filesystem::weakly_canonical(path, ec);
        return ec ? std::string{} : resolved.lexically_relative(root).generic_string();
    }

    // Keeps a script's RegisterScript("path") string in step with its file name.
    void RewriteScriptRegistrationPath(const std::filesystem::path& file,
        const std::string& oldRelative, const std::string& newRelative)
    {
        if (LowerName(file.extension().string()) != ".cpp" || oldRelative == newRelative) return;
        std::string text;
        {
            std::ifstream input(file, std::ios::binary);
            if (!input) return;
            text.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
        }
        const std::string from = "\"" + oldRelative + "\"";
        const std::string to = "\"" + newRelative + "\"";
        size_t replaced = 0;
        for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
        {
            text.replace(at, from.size(), to);
            ++replaced;
        }
        if (replaced == 0) return;
        const std::filesystem::path temporary = file.string() + ".jevaing-tmp";
        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            if (!(output << text))
            {
                Jevaing::Internal::Logger::Warning("Could not update RegisterScript path in " + file.string());
                return;
            }
        }
        std::error_code ec;
        std::filesystem::rename(temporary, file, ec);
        if (ec)
        {
            std::filesystem::remove(temporary, ec);
            Jevaing::Internal::Logger::Warning("Could not update RegisterScript path in " + file.string());
            return;
        }
        Jevaing::Internal::Logger::Info("Updated RegisterScript path in " + newRelative);
    }

    // After a rename/move, scene references and editor paths must follow.
    void ReplacePathPrefix(std::string& value, const std::string& from, const std::string& to)
    {
        if (value == from) { value = to; return; }
        if (value.size() > from.size() && value.compare(0, from.size(), from) == 0 &&
            (value[from.size()] == '/' || value[from.size()] == '\\'))
            value = to + value.substr(from.size());
    }

    void UpdateReferencesAfterMove(const std::filesystem::path& from, const std::filesystem::path& to)
    {
        const std::string oldRelative = ProjectRelative(from);
        const std::string newRelative = ProjectRelative(to);
        size_t updated = 0;
        if (!oldRelative.empty() && !newRelative.empty())
            for (Jevaing::SceneEntity& entity : g_editor.EditScene.GetEntities())
                for (std::string& script : entity.Scripts)
                {
                    const std::string before = script;
                    ReplacePathPrefix(script, oldRelative, newRelative);
                    if (script != before) ++updated;
                }
        if (updated > 0)
        {
            MarkSceneChanged();
            Jevaing::Internal::Logger::Info("Updated " + std::to_string(updated) +
                " script reference(s) in the open scene. Save the scene to keep them; "
                "other scenes are not modified.");
        }
        ReplacePathPrefix(g_editor.CurrentScenePath, from.string(), to.string());
        ReplacePathPrefix(g_editor.ProjectSelectedDirectory, from.string(), to.string());
        ReplacePathPrefix(g_editor.ProjectSelectedAsset, from.string(), to.string());
    }

    bool RenameProjectItem(const std::filesystem::path& source, const std::string& newName,
        std::string& error)
    {
        if (!ValidProjectFileName(newName))
        {
            error = "Invalid name. Avoid < > : \" / \\ | ? * and trailing dots or spaces.";
            return false;
        }
        std::filesystem::path resolved;
        if (!ResolveInsideProject(source, resolved, error)) return false;
        if (IsProtectedProjectPath(resolved))
        {
            error = "This item is required by the project or open scene and cannot be renamed here.";
            return false;
        }
        const std::filesystem::path target = source.parent_path() / newName;
        std::error_code ec;
        if (std::filesystem::exists(target, ec) &&
            LowerName(target.filename().string()) != LowerName(source.filename().string()))
        {
            error = "An item named " + newName + " already exists.";
            return false;
        }
        const std::string oldRelative = ProjectRelative(source);
        const std::string selectedDirectory = g_editor.ProjectSelectedDirectory;
        std::filesystem::rename(source, target, ec);
        if (ec)
        {
            error = "Rename failed: " + ec.message() + " (is the file open in another program?)";
            return false;
        }
        const std::string newRelative = ProjectRelative(target);
        RewriteScriptRegistrationPath(target, oldRelative, newRelative);
        UpdateReferencesAfterMove(source, target);
        // Keep browsing inside a renamed folder even if path spellings differ.
        const auto oldSelected = std::filesystem::weakly_canonical(selectedDirectory, ec);
        if (!ec && PathIsWithin(resolved, oldSelected))
        {
            const auto inside = oldSelected.lexically_relative(resolved);
            g_editor.ProjectSelectedDirectory = inside == "." ? target.string() : (target / inside).string();
        }
        InvalidateProjectListings();
        Jevaing::Internal::Logger::Info("Renamed " + oldRelative + " to " + newRelative);
        return true;
    }

    bool DuplicateProjectItem(const std::filesystem::path& source, std::string& error)
    {
        std::filesystem::path resolved;
        if (!ResolveInsideProject(source, resolved, error)) return false;
        std::error_code ec;
        const bool folder = std::filesystem::is_directory(source, ec);
        if (folder)
            for (std::filesystem::recursive_directory_iterator it(source, ec), end;
                !ec && it != end; it.increment(ec))
                if (!IsPlainProjectEntry(*it))
                {
                    error = "Folder contains a link or special file and was not duplicated: " +
                        it->path().string();
                    return false;
                }
        const std::string stem = folder ? source.filename().string() : source.stem().string();
        const std::string extension = folder ? std::string{} : source.extension().string();
        std::filesystem::path target;
        for (int index = 1; index < 1000; ++index)
        {
            const std::string suffix = index == 1 ? " copy" : " copy " + std::to_string(index);
            target = source.parent_path() / (stem + suffix + extension);
            if (!std::filesystem::exists(target, ec)) break;
        }
        if (std::filesystem::exists(target, ec))
        {
            error = "Could not find a free name for the duplicate.";
            return false;
        }
        if (folder)
            std::filesystem::copy(source, target, std::filesystem::copy_options::recursive, ec);
        else
            std::filesystem::copy_file(source, target, ec);
        if (ec)
        {
            error = "Duplicate failed: " + ec.message();
            return false;
        }
        RewriteScriptRegistrationPath(target, ProjectRelative(source), ProjectRelative(target));
        InvalidateProjectListings();
        g_editor.ProjectSelectedAsset = target.string();
        g_editor.ProjectSelection = { target.string() };
        Jevaing::Internal::Logger::Info("Duplicated to " + ProjectRelative(target));
        return true;
    }

    // Deleted items go to the Recycle Bin so a mistake can be undone.
    bool DeleteProjectItems(const std::vector<std::string>& paths, std::string& error)
    {
        std::wstring list;
        std::vector<std::filesystem::path> accepted;
        for (const std::string& path : paths)
        {
            std::filesystem::path resolved;
            if (!ResolveInsideProject(path, resolved, error)) return false;
            if (IsProtectedProjectPath(resolved))
            {
                error = "Cannot delete " + std::filesystem::path(path).filename().string() +
                    ": it is required by the project or is the open scene.";
                return false;
            }
            const std::filesystem::directory_entry entry(path);
            if (!IsPlainProjectEntry(entry))
            {
                error = "Cannot delete a link or special file from the editor: " + path;
                return false;
            }
            accepted.push_back(path);
            list += std::filesystem::absolute(path).wstring();
            list.push_back(L'\0');
        }
        if (accepted.empty()) return true;
        list.push_back(L'\0');
        SHFILEOPSTRUCTW operation{};
        operation.hwnd = g_hwnd;
        operation.wFunc = FO_DELETE;
        operation.pFrom = list.c_str();
        operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        const int result = SHFileOperationW(&operation);
        InvalidateProjectListings();
        if (result != 0 || operation.fAnyOperationsAborted)
        {
            error = "Delete failed (Windows code " + std::to_string(result) +
                "). A file may be open in another program.";
            return false;
        }
        for (const auto& path : accepted)
        {
            g_editor.ProjectSelection.erase(path.string());
            if (g_editor.ProjectSelectedAsset == path.string()) g_editor.ProjectSelectedAsset.clear();
            std::string directory = g_editor.ProjectSelectedDirectory;
            ReplacePathPrefix(directory, path.string(), "");
            if (directory != g_editor.ProjectSelectedDirectory)
                g_editor.ProjectSelectedDirectory = path.parent_path().string();
            Jevaing::Internal::Logger::Info("Moved to Recycle Bin: " + ProjectRelative(path.parent_path()) +
                "/" + path.filename().string());
        }
        return true;
    }

    void ShowInExplorer(const std::filesystem::path& path)
    {
        const std::wstring arguments = L"/select,\"" + path.wstring() + L"\"";
        const auto result = reinterpret_cast<intptr_t>(ShellExecuteW(
            g_hwnd, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL));
        if (result <= 32)
            Jevaing::Internal::Logger::Error("Could not open Explorer for " + path.string());
    }

    void RequestRenameProjectItem(const std::string& path)
    {
        g_editor.ProjectRenameSource = path;
        g_editor.ProjectRenameName = std::filesystem::path(path).filename().string();
        g_editor.ProjectRenameError.clear();
        g_editor.OpenProjectRenameDialog = true;
    }

    void RequestDeleteProjectSelection()
    {
        g_editor.ProjectPendingDelete.assign(g_editor.ProjectSelection.begin(),
            g_editor.ProjectSelection.end());
        if (g_editor.ProjectPendingDelete.empty() && !g_editor.ProjectSelectedAsset.empty())
            g_editor.ProjectPendingDelete.push_back(g_editor.ProjectSelectedAsset);
        if (!g_editor.ProjectPendingDelete.empty()) g_editor.OpenProjectDeleteDialog = true;
    }

    void RenderProjectFileDialogs()
    {
        if (g_editor.OpenProjectRenameDialog)
        {
            ImGui::OpenPopup("Rename asset");
            g_editor.OpenProjectRenameDialog = false;
        }
        if (ImGui::BeginPopupModal("Rename asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::TextDisabled("%s", ProjectRelative(g_editor.ProjectRenameSource).c_str());
            if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
            ImGui::SetNextItemWidth(320.0f);
            const bool enter = ImGui::InputText("##RenameAsset", &g_editor.ProjectRenameName,
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            if (LowerName(std::filesystem::path(g_editor.ProjectRenameSource).extension().string()) == ".cpp")
                ImGui::TextDisabled("Script references in the open scene and its RegisterScript path are updated.");
            if (!g_editor.ProjectRenameError.empty())
                ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.38f, 1.0f), "%s",
                    g_editor.ProjectRenameError.c_str());
            if (ImGui::Button("Rename") || enter)
            {
                if (RenameProjectItem(g_editor.ProjectRenameSource, g_editor.ProjectRenameName,
                    g_editor.ProjectRenameError))
                    ImGui::CloseCurrentPopup();
                else
                    Jevaing::Internal::Logger::Error(g_editor.ProjectRenameError);
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        if (g_editor.OpenProjectDeleteDialog)
        {
            ImGui::OpenPopup("Delete assets?");
            g_editor.OpenProjectDeleteDialog = false;
        }
        if (ImGui::BeginPopupModal("Delete assets?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Move %zu item(s) to the Recycle Bin?", g_editor.ProjectPendingDelete.size());
            const size_t shown = std::min<size_t>(g_editor.ProjectPendingDelete.size(), 10);
            for (size_t index = 0; index < shown; ++index)
                ImGui::BulletText("%s", ProjectRelative(g_editor.ProjectPendingDelete[index]).c_str());
            if (g_editor.ProjectPendingDelete.size() > shown)
                ImGui::TextDisabled("... and %zu more", g_editor.ProjectPendingDelete.size() - shown);
            ImGui::TextDisabled("Scenes that reference deleted scripts or textures will report them.");
            if (ImGui::Button("Delete"))
            {
                std::string error;
                if (!DeleteProjectItems(g_editor.ProjectPendingDelete, error))
                    Jevaing::Internal::Logger::Error(error);
                g_editor.ProjectPendingDelete.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                g_editor.ProjectPendingDelete.clear();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

    void RenderProjectItemContextMenu(const std::filesystem::directory_entry& entry, bool folder)
    {
        if (!ImGui::BeginPopup("AssetContext")) return;
        const std::string path = entry.path().string();
        if (ImGui::MenuItem(folder ? "Open Folder" : "Open"))
        {
            if (folder)
            {
                g_editor.ProjectSelectedDirectory = path;
                g_editor.ProjectSelectedAsset.clear();
                g_editor.ProjectSelection.clear();
            }
            else if (LowerExtension(entry.path()) == ".scene")
                RequestPendingAction(PendingEditorAction::LoadScene, path);
            else
                OpenWithDefaultApplication(entry.path());
        }
        if (ImGui::MenuItem("Show in Explorer")) ShowInExplorer(entry.path());
        if (ImGui::MenuItem("Copy Relative Path"))
            ImGui::SetClipboardText(ProjectRelative(entry.path()).c_str());
        if (folder && ImGui::BeginMenu("Create"))
        {
            CreateProjectAssetFromMenu(entry.path());
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Rename...", "F2", false, g_editor.ProjectSelection.size() <= 1))
            RequestRenameProjectItem(path);
        if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
        {
            std::string error;
            if (!DuplicateProjectItem(entry.path(), error))
                Jevaing::Internal::Logger::Error(error);
        }
        const size_t count = std::max<size_t>(1, g_editor.ProjectSelection.size());
        const std::string deleteLabel = count > 1
            ? "Delete " + std::to_string(count) + " items..." : std::string("Delete...");
        if (ImGui::MenuItem(deleteLabel.c_str(), "Del")) RequestDeleteProjectSelection();
        ImGui::EndPopup();
    }

    // Short type label drawn on generic file tiles.
    const char* FileTypeLabel(const std::string& extension)
    {
        if (extension == ".cpp" || extension == ".cc" || extension == ".cxx") return "C++";
        if (extension == ".c") return "C";
        if (extension == ".h" || extension == ".hpp") return "H";
        if (extension == ".scene") return "SCENE";
        if (extension == ".glb" || extension == ".gltf") return "GLTF";
        if (extension == ".fbx") return "FBX";
        if (extension == ".obj") return "OBJ";
        if (extension == ".hlsl" || extension == ".fx") return "HLSL";
        if (extension == ".txt" || extension == ".md") return "TXT";
        if (extension == ".project") return "PROJ";
        if (extension == ".wav" || extension == ".ogg" || extension == ".mp3") return "AUDIO";
        return nullptr;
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
            g_editor.ProjectSelection.clear();
            g_editor.ProjectSelectedAsset.clear();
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
            if (!ValidProjectFileName(g_editor.NewAssetName) || filename != g_editor.NewAssetName ||
                (g_editor.NewAssetKind != 3 && name.extension() != extensions[g_editor.NewAssetKind]))
                g_editor.NewAssetError = "Use a valid name with the expected extension.";
            else
            {
                const std::filesystem::path path =
                    std::filesystem::path(g_editor.NewAssetDirectory) / name;
                std::error_code ec;
                std::filesystem::path resolvedParent;
                std::string resolveError;
                if (!ResolveInsideProject(path.parent_path(), resolvedParent, resolveError) ||
                    !std::filesystem::is_directory(resolvedParent, ec))
                    g_editor.NewAssetError = "Select an existing folder inside the project.";
                else if (std::filesystem::exists(path))
                    g_editor.NewAssetError = "An asset with that name already exists.";
                else
                {
                    bool created = false;
                    if (g_editor.NewAssetKind == 3)
                        created = std::filesystem::create_directory(path, ec) && !ec;
                    else if (g_editor.NewAssetKind == 0)
                    {
                        // Unity-style template: one Behaviour class named after the file.
                        std::string className;
                        for (char c : path.stem().string())
                            if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') className += c;
                        if (className.empty() || std::isdigit(static_cast<unsigned char>(className.front())))
                            className = "Script" + className;
                        created = WriteProjectTextFile(path,
                            "#include <Jevaing/Jevaing.h>\n\n"
                            "using namespace Jevaing;\n\n"
                            "// Attach this file to an entity (drag it onto the Hierarchy or use the\n"
                            "// Inspector). The engine creates one " + className + " per entity.\n"
                            "class " + className + " : public Behaviour\n"
                            "{\n"
                            "public:\n"
                            "    float Speed = 2.0f;\n\n"
                            "    // Called once, before the first Update.\n"
                            "    void Start() override\n"
                            "    {\n"
                            "        Debug::Log(\"" + className + " started on \", gameObject.GetName());\n"
                            "    }\n\n"
                            "    // Called every frame. deltaTime is in seconds.\n"
                            "    void Update(float deltaTime) override\n"
                            "    {\n"
                            "        const float x = Input::GetAxis(\"Horizontal\");\n"
                            "        const float y = Input::GetAxis(\"Vertical\");\n"
                            "        gameObject.Translate({ x * Speed * deltaTime, y * Speed * deltaTime, 0.0f });\n"
                            "    }\n"
                            "};\n\n"
                            "JEVAING_BEHAVIOUR(" + className + ")\n");
                    }
                    else if (g_editor.NewAssetKind == 1)
                        created = WriteProjectTextFile(path, "void game_tick(float delta_time)\n{\n    (void)delta_time;\n}\n");
                    else
                        created = WriteProjectTextFile(path, "#pragma once\n");
                    if (created)
                    {
                        InvalidateProjectListings();
                        g_editor.ProjectSelectedDirectory = path.parent_path().string();
                        g_editor.ProjectSelectedAsset = path.string();
                        g_editor.ProjectSelection = { path.string() };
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
        RenderProjectFileDialogs();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
            !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
        {
            if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) RequestDeleteProjectSelection();
            if (ImGui::IsKeyPressed(ImGuiKey_F2, false) && !g_editor.ProjectSelectedAsset.empty())
                RequestRenameProjectItem(g_editor.ProjectSelectedAsset);
            if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D, false) &&
                !g_editor.ProjectSelectedAsset.empty())
            {
                std::string error;
                if (!DuplicateProjectItem(g_editor.ProjectSelectedAsset, error))
                    Jevaing::Internal::Logger::Error(error);
            }
            if (ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
            {
                // Go up one folder, never above the project root.
                const std::filesystem::path current(g_editor.ProjectSelectedDirectory);
                std::filesystem::path resolved;
                std::string ignored;
                if (current.has_parent_path() &&
                    ResolveInsideProject(current.parent_path(), resolved, ignored))
                    g_editor.ProjectSelectedDirectory = current.parent_path().string();
            }
        }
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
                            const std::string entryName = it->path().filename().string();
                            if (!IsPlainProjectEntry(*it) || entryName == ".git" ||
                                entryName.rfind(".jevaing-", 0) == 0)
                            {
                                it.disable_recursion_pending();
                                continue;
                            }
                            if (LowerName(it->path().filename().string()).find(query) != std::string::npos)
                                visible.push_back(*it);
                        }
                    }
                }

                if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                    !ImGui::IsAnyItemHovered() && !ImGui::GetIO().KeyCtrl)
                {
                    g_editor.ProjectSelection.clear();
                    g_editor.ProjectSelectedAsset.clear();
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
                        if (ImGui::IsItemClicked(ImGuiMouseButton_Right) &&
                            !g_editor.ProjectSelection.count(path))
                        {
                            g_editor.ProjectSelection = { path };
                            g_editor.ProjectSelectedAsset = path;
                        }
                        ImGui::OpenPopupOnItemClick("AssetContext", ImGuiPopupFlags_MouseButtonRight);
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
                        const bool selected = g_editor.ProjectSelectedAsset == path ||
                            g_editor.ProjectSelection.count(path) > 0;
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
                        {
                            draw->AddRectFilled(ImVec2(iconLeft, iconTop),
                                ImVec2(iconLeft + tile * .44f, iconTop + tile * .42f), icon, 3.0f);
                            if (const char* typeLabel = folder ? nullptr : FileTypeLabel(extension))
                            {
                                const ImVec2 labelSize = ImGui::CalcTextSize(typeLabel);
                                draw->AddText(ImVec2(iconLeft + (tile * .44f - labelSize.x) * 0.5f,
                                    iconTop + (tile * .42f - labelSize.y) * 0.5f),
                                    IM_COL32(20, 22, 26, 255), typeLabel);
                            }
                        }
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
                        RenderProjectItemContextMenu(entry, folder);
                        if (hovered)
                        {
                            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                            {
                                if (ImGui::GetIO().KeyCtrl)
                                {
                                    if (!g_editor.ProjectSelection.erase(path))
                                    {
                                        g_editor.ProjectSelection.insert(path);
                                        g_editor.ProjectSelectedAsset = path;
                                    }
                                    else if (g_editor.ProjectSelectedAsset == path)
                                        g_editor.ProjectSelectedAsset = g_editor.ProjectSelection.empty()
                                            ? std::string{} : *g_editor.ProjectSelection.begin();
                                }
                                else
                                {
                                    g_editor.ProjectSelection = { path };
                                    g_editor.ProjectSelectedAsset = path;
                                }
                            }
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
                                    OpenWithDefaultApplication(entry.path());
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
        if (g_editor.ProjectSelection.size() > 1)
            ImGui::TextDisabled("%zu items selected (Del: delete, Ctrl+click: toggle)",
                g_editor.ProjectSelection.size());
        else
            ImGui::TextDisabled("%s", g_editor.ProjectSelectedAsset.empty()
                ? ToRelativeScenePath(g_editor.ProjectSelectedDirectory).c_str()
                : ToRelativeScenePath(g_editor.ProjectSelectedAsset).c_str());

        ImGui::End();
    }

    void RenderConsole()
    {
        if (!ImGui::Begin("Console", &g_editor.ShowConsole))
        {
            ImGui::End();
            return;
        }
        size_t infos = 0, warnings = 0, errors = 0;
        for (const ConsoleEntry& entry : g_editor.Console)
        {
            if (entry.Level == Jevaing::Internal::LogLevel::Warning) ++warnings;
            else if (entry.Level == Jevaing::Internal::LogLevel::Error) ++errors;
            else ++infos;
        }
        if (ImGui::Button("Clear"))
        {
            g_editor.Console.clear();
        }
        ImGui::SameLine();
        if (ImGui::Button("Copy"))
        {
            std::string text;
            for (const ConsoleEntry& entry : g_editor.Console)
                text += entry.Message + "\n";
            ImGui::SetClipboardText(text.c_str());
        }
        ImGui::SameLine();
        const std::string infoLabel = "Info (" + std::to_string(infos) + ")";
        const std::string warningLabel = "Warning (" + std::to_string(warnings) + ")";
        const std::string errorLabel = "Error (" + std::to_string(errors) + ")";
        ImGui::Checkbox(infoLabel.c_str(), &g_editor.ShowInfoLogs);
        ImGui::SameLine();
        ImGui::Checkbox(warningLabel.c_str(), &g_editor.ShowWarningLogs);
        ImGui::SameLine();
        ImGui::Checkbox(errorLabel.c_str(), &g_editor.ShowErrorLogs);
        ImGui::Separator();

        std::vector<const ConsoleEntry*> visible;
        visible.reserve(g_editor.Console.size());
        for (const ConsoleEntry& entry : g_editor.Console)
        {
            const bool show =
                (entry.Level == Jevaing::Internal::LogLevel::Info && g_editor.ShowInfoLogs) ||
                (entry.Level == Jevaing::Internal::LogLevel::Warning && g_editor.ShowWarningLogs) ||
                (entry.Level == Jevaing::Internal::LogLevel::Error && g_editor.ShowErrorLogs);
            if (show) visible.push_back(&entry);
        }

        if (ImGui::BeginChild("ConsoleLines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None,
            ImGuiWindowFlags_HorizontalScrollbar))
        {
            const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4.0f;
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(visible.size()));
            while (clipper.Step())
            {
                for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                {
                    const ConsoleEntry& entry = *visible[static_cast<size_t>(index)];
                    ImVec4 color(0.82f, 0.86f, 0.9f, 1.0f);
                    if (entry.Level == Jevaing::Internal::LogLevel::Warning)
                        color = ImVec4(1.0f, 0.82f, 0.32f, 1.0f);
                    else if (entry.Level == Jevaing::Internal::LogLevel::Error)
                        color = ImVec4(1.0f, 0.36f, 0.36f, 1.0f);
                    ImGui::TextColored(color, "%s", entry.Message.c_str());
                }
            }
            // Follow new messages only when the user has not scrolled up.
            if (g_consoleScrollToBottom && atBottom)
                ImGui::SetScrollHereY(1.0f);
            g_consoleScrollToBottom = false;
        }
        ImGui::EndChild();
        ImGui::End();
    }

    // Saves ProjectConfig's Project Settings fields back to jevaing.project.
    // Does not touch Name/StartupScene/AssetRoot/SceneRoot beyond what is
    // already in g_editor.Project.
    void SaveProjectSettings()
    {
        if (!g_editor.HasProject) return;
        const std::filesystem::path projectFile =
            std::filesystem::path(g_editor.Project.ProjectDirectory) / "jevaing.project";
        std::string error;
        if (Jevaing::Project::Save(projectFile.string(), g_editor.Project, error))
            g_editor.ProjectSettingsMessage = "Saved.";
        else
            g_editor.ProjectSettingsMessage = "Could not save: " + error;
    }

    void RenderProjectSettings()
    {
        ImGui::Begin("Project Settings", &g_editor.ShowProjectSettings);
        if (!g_editor.HasProject)
        {
            ImGui::TextUnformatted("Open a project first.");
            ImGui::End();
            return;
        }

        Jevaing::ProjectConfig& project = g_editor.Project;
        ImGui::SeparatorText("Identity");
        ImGui::InputText("Game Name", &project.ProductName);
        if (project.ProductName.empty())
            ImGui::TextDisabled("Shown as: %s (project name, no Game Name set)", project.Name.c_str());
        ImGui::InputText("Studio / Developer", &project.CompanyName);
        ImGui::InputText("Version", &project.Version);
        ImGui::InputText("Product ID", &project.ProductId);
        ImGui::InputTextMultiline("Description", &project.Description, ImVec2(-1, 60));

        ImGui::SeparatorText("Window");
        ImGui::InputInt("Initial Width", &project.DefaultWidth);
        ImGui::InputInt("Initial Height", &project.DefaultHeight);
        project.DefaultWidth = std::max(project.DefaultWidth, 1);
        project.DefaultHeight = std::max(project.DefaultHeight, 1);
        ImGui::Checkbox("Start in Fullscreen", &project.Fullscreen);
        ImGui::Checkbox("Window is Resizable", &project.Resizable);

        ImGui::SeparatorText("Icon");
        ImGui::TextUnformatted(project.IconPath.empty() ? "(using default engine icon)" : project.IconPath.c_str());
        if (!project.IconPath.empty())
        {
            const std::string resolvedIcon = Jevaing::Project::ResolvePath(project, project.IconPath);
            if (ID3D11ShaderResourceView* preview = GetProjectIconPreview(resolvedIcon))
                ImGui::Image(reinterpret_cast<ImTextureID>(preview), ImVec2(64, 64));
        }
        if (ImGui::Button("Browse..."))
        {
            if (auto picked = BrowseIconImagePath())
            {
                // The icon is always converted into the project's own Assets,
                // so it is self-contained and never aliases the picked file;
                // this never touches the editor's own .exe icon.
                const std::filesystem::path destination =
                    std::filesystem::path(g_editor.Project.ProjectDirectory) /
                    project.AssetRoot / "Icon" / "icon.ico";
                std::string error;
                if (Jevaing::Internal::ConvertImageToIco(picked->string(), destination.string(), error))
                {
                    project.IconPath =
                        (std::filesystem::path(project.AssetRoot) / "Icon" / "icon.ico").generic_string();
                    InvalidateProjectIconPreview(destination.string());
                    g_editor.ProjectSettingsMessage = "Icon converted.";
                }
                else
                {
                    g_editor.ProjectSettingsMessage = "Could not convert icon: " + error;
                }
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(project.IconPath.empty());
        if (ImGui::Button("Remove Icon")) project.IconPath.clear();
        ImGui::EndDisabled();

        ImGui::Spacing();
        if (ImGui::Button("Save Project Settings")) SaveProjectSettings();
        if (!g_editor.ProjectSettingsMessage.empty())
        {
            ImGui::SameLine();
            ImGui::TextUnformatted(g_editor.ProjectSettingsMessage.c_str());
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
                bool changed = false;
                if (startup) ImGui::BeginDisabled();
                if (ImGui::Checkbox(scene.c_str(), &enabled))
                {
                    if (enabled) selected.push_back(scene);
                    else selected.erase(std::remove(selected.begin(), selected.end(), scene), selected.end());
                    changed = true;
                }
                if (startup) ImGui::EndDisabled();
                if (enabled)
                {
                    ImGui::SameLine();
                    if (ImGui::RadioButton(("Startup##" + scene).c_str(), startup))
                    {
                        g_editor.BuildSettings.StartupScene = scene;
                        changed = true;
                    }
                }
                // Persisted immediately (there is no separate "Save Build
                // Settings" button): a scene missing here is the exact bug
                // that silently breaks a runtime SceneManager::LoadScene
                // call in every future Play/Build until someone notices.
                if (changed)
                {
                    g_editor.Project.ScenesInBuild = g_editor.BuildSettings.ScenesInBuild;
                    g_editor.Project.StartupScene = g_editor.BuildSettings.StartupScene;
                    const std::filesystem::path projectFile =
                        std::filesystem::path(g_editor.Project.ProjectDirectory) / "jevaing.project";
                    std::string saveError;
                    if (!Jevaing::Project::Save(projectFile.string(), g_editor.Project, saveError))
                        Jevaing::Internal::Logger::Error("Could not save Build Settings: " + saveError);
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

    enum class EditorMode
    {
        Edit,
        Compiling,
        Simulate,
        Play
    };

    EditorMode CurrentEditorMode()
    {
        if (g_editor.PlayBuildPending) return EditorMode::Compiling;
        if (!g_editor.Playing) return EditorMode::Edit;
        return g_editor.PlayingExternal ? EditorMode::Play : EditorMode::Simulate;
    }

    const char* EditorModeLabel()
    {
        switch (CurrentEditorMode())
        {
            case EditorMode::Edit: return "EDIT";
            case EditorMode::Compiling: return "COMPILING";
            case EditorMode::Simulate: return g_editor.Paused ? "SIMULATE (PAUSED)" : "SIMULATE";
            case EditorMode::Play: return "PLAY";
        }
        return "EDIT";
    }

    // Each mode tints the menu bar and status bar so it is obvious whether
    // edits are persistent (Edit) or temporary (Simulate/Play).
    ImVec4 EditorModeColor()
    {
        switch (CurrentEditorMode())
        {
            case EditorMode::Edit: return ImVec4(0.14f, 0.15f, 0.16f, 1.0f);
            case EditorMode::Compiling: return ImVec4(0.36f, 0.27f, 0.08f, 1.0f);
            case EditorMode::Simulate: return g_editor.Paused
                ? ImVec4(0.38f, 0.30f, 0.06f, 1.0f) : ImVec4(0.08f, 0.24f, 0.38f, 1.0f);
            case EditorMode::Play: return ImVec4(0.10f, 0.32f, 0.16f, 1.0f);
        }
        return ImVec4(0.14f, 0.15f, 0.16f, 1.0f);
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
                if (ImGui::MenuItem("Undo", "Ctrl+Z", false,
                    g_editor.HasProject && !g_editor.Playing && !g_undoStack.empty()))
                    PerformUndo();
                if (ImGui::MenuItem("Redo", "Ctrl+Y", false,
                    g_editor.HasProject && !g_editor.Playing && !g_redoStack.empty()))
                    PerformRedo();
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
                ImGui::MenuItem("Project Settings", nullptr, &g_editor.ShowProjectSettings);
                ImGui::MenuItem("Performance", nullptr, &g_editor.ShowPerformance);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Help"))
            {
                ImGui::EndMenu();
            }

            ImGui::EndMainMenuBar();
        }
    }

    enum class ToolbarGlyph { Play, Pause, Step, Stop };

    // Icon button drawn with primitives so the toolbar needs no font glyphs or files.
    bool ToolbarIconButton(const char* id, ToolbarGlyph glyph, bool active, bool enabled,
        const char* tooltip)
    {
        const float height = ImGui::GetFrameHeight();
        ImGui::BeginDisabled(!enabled);
        if (active)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, EditorPalette::Selection);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, EditorPalette::Accent);
        }
        const bool pressed = ImGui::Button(id, ImVec2(height + 12.0f, height));
        if (active) ImGui::PopStyleColor(2);
        if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", tooltip);

        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        const ImVec2 c((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        const float r = height * 0.27f;
        const ImU32 color = ImGui::GetColorU32(active
            ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : EditorPalette::Text);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        switch (glyph)
        {
            case ToolbarGlyph::Play:
                draw->AddTriangleFilled(ImVec2(c.x - r * 0.75f, c.y - r),
                    ImVec2(c.x - r * 0.75f, c.y + r), ImVec2(c.x + r, c.y), color);
                break;
            case ToolbarGlyph::Pause:
                draw->AddRectFilled(ImVec2(c.x - r * 0.75f, c.y - r), ImVec2(c.x - r * 0.2f, c.y + r), color);
                draw->AddRectFilled(ImVec2(c.x + r * 0.2f, c.y - r), ImVec2(c.x + r * 0.75f, c.y + r), color);
                break;
            case ToolbarGlyph::Step:
                draw->AddTriangleFilled(ImVec2(c.x - r * 0.9f, c.y - r),
                    ImVec2(c.x - r * 0.9f, c.y + r), ImVec2(c.x + r * 0.45f, c.y), color);
                draw->AddRectFilled(ImVec2(c.x + r * 0.55f, c.y - r), ImVec2(c.x + r * 0.9f, c.y + r), color);
                break;
            case ToolbarGlyph::Stop:
                draw->AddRectFilled(ImVec2(c.x - r * 0.8f, c.y - r * 0.8f),
                    ImVec2(c.x + r * 0.8f, c.y + r * 0.8f), color, 1.5f);
                break;
        }
        ImGui::EndDisabled();
        return pressed && enabled;
    }

    // Small rounded label with the current editor mode (EDIT/COMPILING/SIMULATE/PLAY).
    void ModeChip()
    {
        const char* label = EditorModeLabel();
        const ImVec2 textSize = ImGui::CalcTextSize(label);
        const float height = ImGui::GetFrameHeight();
        const ImVec2 size(textSize.x + 16.0f, height);
        const ImVec2 min = ImGui::GetCursorScreenPos();
        ImVec4 color = EditorModeColor();
        if (CurrentEditorMode() == EditorMode::Edit) color = EditorPalette::Button;
        ImGui::GetWindowDrawList()->AddRectFilled(min, ImVec2(min.x + size.x, min.y + size.y),
            ImGui::GetColorU32(color), 3.0f);
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(min.x + 8.0f, min.y + (height - textSize.y) * 0.5f),
            ImGui::GetColorU32(ImGuiCol_Text), label);
        ImGui::Dummy(size);
    }

    // Toolbar under the menu, as in Unity: mode on the left, Play/Pause/Step
    // centred, build target on the right. Tinted while compiling/simulating/playing.
    void RenderToolbar()
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float height = ImGui::GetFrameHeight() + 10.0f;
        ImVec4 background = EditorPalette::Toolbar;
        if (CurrentEditorMode() != EditorMode::Edit)
        {
            const ImVec4 tint = EditorModeColor();
            background = ImVec4(background.x * 0.4f + tint.x * 0.6f,
                background.y * 0.4f + tint.y * 0.6f, background.z * 0.4f + tint.z * 0.6f, 1.0f);
        }
        ImGui::PushStyleColor(ImGuiCol_WindowBg, background);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 5.0f));
        const bool open = ImGui::BeginViewportSideBar("##JevaingToolbar", viewport, ImGuiDir_Up, height,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        if (open)
        {
            ModeChip();
            if (g_editor.PlayBuildPending)
            {
                const int seconds = static_cast<int>(std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - g_editor.PlayBuildStarted).count());
                const char* phase = g_editor.PlayBuildProgress
                    ? Jevaing::Internal::BuildPhaseToString(g_editor.PlayBuildProgress->Phase.load())
                    : "Compiling";
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::TextDisabled("%s... %d s", phase, seconds);
                ImGui::SameLine();
                ImGui::BeginDisabled(g_editor.PlayBuildCanceled);
                if (ImGui::Button("Cancel")) CancelPlayBuild(false);
                ImGui::EndDisabled();
            }

            const bool simulating = g_editor.Playing && !g_editor.PlayingExternal;
            const bool playing = g_editor.Playing && g_editor.PlayingExternal;
            const float button = ImGui::GetFrameHeight() + 12.0f;
            const float spacing = 2.0f;
            ImGui::SameLine((ImGui::GetWindowWidth() - (button * 3.0f + spacing * 2.0f)) * 0.5f);
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing, 0.0f));
            const char* playTip = g_editor.PlayBuildPending ? "Cancel the Play compilation"
                : playing ? "Stop the game and restore the edit scene"
                : "Play: compile the project's C/C++ in the background and run the game\n"
                  "with a temporary copy of the open scene (unsaved changes included).";
            if (ToolbarIconButton("##Play", playing ? ToolbarGlyph::Stop : ToolbarGlyph::Play,
                playing || g_editor.PlayBuildPending,
                g_editor.HasProject && !simulating && !g_editor.PlayBuildCanceled, playTip))
            {
                if (g_editor.PlayBuildPending) CancelPlayBuild(false);
                else if (playing) StopPlayMode();
                else StartPlayMode();
            }
            ImGui::SameLine();
            if (ToolbarIconButton("##Pause", ToolbarGlyph::Pause, simulating && g_editor.Paused,
                simulating, "Pause / resume the simulation"))
                g_editor.Paused = !g_editor.Paused;
            ImGui::SameLine();
            if (ToolbarIconButton("##Step", ToolbarGlyph::Step, false, simulating,
                "Advance the simulation one frame (1/60 s)  [F10]"))
            {
                g_editor.StepRequested = true;
                g_editor.Paused = true;
            }
            ImGui::PopStyleVar();

            ImGui::SameLine(0.0f, 14.0f);
            ImGui::BeginDisabled(!g_editor.HasProject || g_editor.PlayBuildPending || playing);
            if (simulating)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, EditorPalette::Selection);
                if (ImGui::Button("Stop Simulation")) StopPlayMode();
                ImGui::PopStyleColor();
            }
            else if (ImGui::Button("Simulate"))
                StartSceneSimulation();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Runs physics on a copy of the scene inside the editor.\n"
                    "Does NOT compile C++: attached scripts do not run. Stop restores the scene.");
            ImGui::EndDisabled();

            const char* target = Jevaing::Internal::BuildTargetToString(g_editor.BuildSettings.Target);
            const float targetWidth = ImGui::CalcTextSize(target).x;
            ImGui::SameLine(ImGui::GetWindowWidth() - targetWidth - 12.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", target);
        }
        ImGui::End();
    }

    // Status bar at the bottom: scene on the left, last Console message on the right.
    // It is a viewport side bar, so docked panels end above it instead of under it.
    void RenderStatusBar()
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float height = ImGui::GetFrameHeight() + 2.0f;
        ImVec4 background = EditorPalette::Toolbar;
        if (CurrentEditorMode() != EditorMode::Edit) background = EditorModeColor();
        ImGui::PushStyleColor(ImGuiCol_WindowBg, background);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 1.0f));
        const bool open = ImGui::BeginViewportSideBar("##JevaingStatusBar", viewport, ImGuiDir_Down, height,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        if (open)
        {
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%s  |  %s%s  |  %s",
                g_editor.HasProject ? g_editor.Project.Name.c_str() : "No Project",
                g_editor.CurrentScenePath.empty() ? "No Scene" : ToRelativeScenePath(g_editor.CurrentScenePath).c_str(),
                g_editor.DirtyScene ? " *" : "",
                EditorModeLabel());
            if (!g_editor.Console.empty())
            {
                const ConsoleEntry& last = g_editor.Console.back();
                const ImVec4 color =
                    last.Level == Jevaing::Internal::LogLevel::Error ? ImVec4(1.0f, 0.45f, 0.40f, 1.0f) :
                    last.Level == Jevaing::Internal::LogLevel::Warning ? ImVec4(1.0f, 0.78f, 0.32f, 1.0f) :
                    EditorPalette::TextDim;
                std::string message = last.Message.substr(0, last.Message.find('\n'));
                const float available = ImGui::GetContentRegionAvail().x - 24.0f;
                if (available > 60.0f)
                {
                    while (message.size() > 4 && ImGui::CalcTextSize(message.c_str()).x > available)
                        message.resize(message.size() * 9 / 10);
                    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(message.c_str()).x - 10.0f);
                    ImGui::TextColored(color, "%s", message.c_str());
                    if (ImGui::IsItemClicked()) g_editor.ShowConsole = true;
                }
            }
        }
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

        // Clamp long frames (window drag, breakpoint) so physics does not jump.
        const double frameDelta = std::min(deltaTime, 0.1);
        if (!g_editor.Paused)
            g_editor.PlayScene.Update(frameDelta);
        else if (g_editor.StepRequested)
            g_editor.PlayScene.Update(1.0 / 60.0);
        g_editor.StepRequested = false;
    }

    // Reads the GPU's own current usage/budget through DXGI's budget API,
    // when the adapter and driver support it (most do on Windows 10+).
    bool QueryVideoMemoryUsageBytes(std::uint64_t& outUsedBytes, std::uint64_t& outBudgetBytes)
    {
        if (!g_device) return false;
        IDXGIDevice* dxgiDevice = nullptr;
        if (FAILED(g_device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDevice))) || !dxgiDevice)
            return false;
        IDXGIAdapter* adapter = nullptr;
        const HRESULT adapterResult = dxgiDevice->GetAdapter(&adapter);
        dxgiDevice->Release();
        if (FAILED(adapterResult) || !adapter) return false;

        IDXGIAdapter3* adapter3 = nullptr;
        const HRESULT adapter3Result =
            adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&adapter3));
        adapter->Release();
        if (FAILED(adapter3Result) || !adapter3) return false;

        DXGI_QUERY_VIDEO_MEMORY_INFO info = {};
        const HRESULT queryResult = adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info);
        adapter3->Release();
        if (FAILED(queryResult)) return false;

        outUsedBytes = info.CurrentUsage;
        outBudgetBytes = info.Budget;
        return true;
    }

    // Performance panel (0.0.15): FPS/frame time from the real editor UI
    // frame delta (smoothed over the last 60 frames so it is readable
    // instead of jittering), draw calls from the Game and Scene View
    // offscreen preview renderers, and GPU memory usage/budget via DXGI.
    // Play mode runs the compiled game in its own process/window, so its
    // draw calls are not sampled here; the panel says so while Play is active.
    void RenderPerformancePanel(double deltaTime)
    {
        if (!g_editor.ShowPerformance) return;
        if (!ImGui::Begin("Performance", &g_editor.ShowPerformance))
        {
            ImGui::End();
            return;
        }

        static double samples[60] = {};
        static int sampleIndex = 0;
        static int sampleCount = 0;
        samples[sampleIndex] = deltaTime;
        sampleIndex = (sampleIndex + 1) % 60;
        sampleCount = std::min(sampleCount + 1, 60);
        double sum = 0.0;
        for (int i = 0; i < sampleCount; ++i) sum += samples[i];
        const double averageDelta = sampleCount > 0 ? sum / sampleCount : deltaTime;
        const double fps = averageDelta > 0.0 ? 1.0 / averageDelta : 0.0;

        ImGui::Text("Editor UI: %.1f FPS (%.2f ms/frame, smoothed)", fps, averageDelta * 1000.0);

        std::size_t drawCalls = 0;
        if (g_gamePreviewRenderer) drawCalls += g_gamePreviewRenderer->GetFrameDrawCallCount();
        if (g_sceneViewRenderer) drawCalls += g_sceneViewRenderer->GetFrameDrawCallCount();
        ImGui::Text("Draw calls (Scene + Game previews): %zu", drawCalls);
        if (g_editor.Playing && g_editor.PlayingExternal)
            ImGui::TextDisabled("Play runs the compiled game in its own process; not sampled here.");

        std::uint64_t usedBytes = 0, budgetBytes = 0;
        if (QueryVideoMemoryUsageBytes(usedBytes, budgetBytes))
        {
            ImGui::Text("GPU memory: %.1f / %.1f MiB",
                usedBytes / (1024.0 * 1024.0), budgetBytes / (1024.0 * 1024.0));
        }
        else
        {
            ImGui::TextDisabled("GPU memory: not reported by this adapter/driver.");
        }

        ImGui::End();
    }

    void RenderEditor(double deltaTime)
    {
        DrainConsoleLogs();
        FinishPlayBuild();
        if (g_editor.HasProject && ImGui::GetIO().KeyCtrl &&
            !ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_S))
            SaveScene();
        if (g_editor.HasProject && !g_editor.Playing && ImGui::GetIO().KeyCtrl &&
            !ImGui::GetIO().WantTextInput)
        {
            if (ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false))
                PerformRedo();
            else if (ImGui::IsKeyPressed(ImGuiKey_Z, false))
                PerformUndo();
            else if (ImGui::IsKeyPressed(ImGuiKey_Y, false))
                PerformRedo();
        }
        RenderMainMenu();
        // Side bars must be submitted before the dock space so it fits between them.
        RenderToolbar();
        RenderStatusBar();
        // Simulate shortcuts, only while the mouse is not typing into a field.
        if (g_editor.Playing && !g_editor.PlayingExternal && !ImGui::GetIO().WantTextInput)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_F10, false))
            {
                g_editor.StepRequested = true;
                g_editor.Paused = true;
            }
        }

        static bool layoutInitialized = false;
        // Fresh layout: once the windows exist, show Unity's default tabs in front.
        // Only the focused window's tab is brought forward, so use one frame per tab.
        static int bringDefaultTabsToFront = 0;
        if (bringDefaultTabsToFront > 0 && g_editor.HasProject)
        {
            const char* order[] = { "Scene", "Project", "Inspector" };
            if (bringDefaultTabsToFront <= 3) ImGui::SetWindowFocus(order[bringDefaultTabsToFront - 1]);
            --bringDefaultTabsToFront;
        }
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
                ImGui::DockBuilderDockWindow("Inspector", right);
                ImGui::DockBuilderDockWindow("Build Settings", right);
                ImGui::DockBuilderDockWindow("Project", bottom);
                ImGui::DockBuilderDockWindow("Console", bottom);
                ImGui::DockBuilderFinish(dockspace);
                bringDefaultTabsToFront = 4;
            }
            layoutInitialized = true;
        }
        ImGui::DockSpaceOverViewport(dockspace, viewport);
        RenderUnsavedChangesModal();
        RenderPlayTrustModal();
        RenderPerformancePanel(deltaTime);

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
        if (g_editor.ShowProjectSettings)
        {
            RenderProjectSettings();
        }
        UpdateUndoSystem();
    }

    // ---- Automated editor smoke tests -------------------------------------
    // Drive the real Play/Simulate/Stop code paths frame by frame, so they can
    // be verified without simulated mouse clicks. Used by --smoke-* options.
    enum class SmokeMode
    {
        None,
        Play,
        PlayCancel,
        Simulate,
        Undo,
        UndoStress,
        UndoIdle
    };

    struct SmokeTestState
    {
        SmokeMode Mode = SmokeMode::None;
        int Stage = 0;
        std::chrono::steady_clock::time_point StageStart{};
        DWORD GameProcessId = 0;
        Jevaing::EntityId Body = Jevaing::InvalidEntityId;
        Jevaing::EntityId BodyB = Jevaing::InvalidEntityId;
        float StartY = 0.0f;
        float PausedY = 0.0f;
        double CancelAfterSeconds = 4.0;
        int ExitCode = -1;
        std::size_t UndoEntityCountBeforeStress = 0;
    };
    SmokeTestState g_smoke;

    void FinishSmoke(bool passed, const std::string& message)
    {
        if (g_smoke.ExitCode >= 0) return;
        g_smoke.ExitCode = passed ? 0 : 2;
        Jevaing::Internal::Logger::Info(std::string(passed ? "[PASS] " : "[FAIL] ") + message);
        StopPlayMode();
        CancelPlayBuild(true);
        g_editor.DirtyScene = false;
        PostQuitMessage(0);
    }

    double SmokeStageSeconds()
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - g_smoke.StageStart).count();
    }

    void NextSmokeStage()
    {
        ++g_smoke.Stage;
        g_smoke.StageStart = std::chrono::steady_clock::now();
    }

    float SmokeBodyY(Jevaing::Scene& scene)
    {
        const Jevaing::SceneEntity* body = scene.FindEntity(g_smoke.Body);
        return body ? body->Transform.LocalTransform.Position.Y : 0.0f;
    }

    void UpdateSmokeTest()
    {
        if (g_smoke.Mode == SmokeMode::None || g_smoke.ExitCode >= 0) return;
        if (!g_editor.HasProject) { FinishSmoke(false, "Smoke test project did not load."); return; }
        if (g_smoke.Stage == 0 && SmokeStageSeconds() < 1.0) return; // let the UI settle

        if (g_smoke.Mode == SmokeMode::Play || g_smoke.Mode == SmokeMode::PlayCancel)
        {
            switch (g_smoke.Stage)
            {
                case 0:
                    StartPlayMode();
                    if (!g_editor.PlayBuildPending) { FinishSmoke(false, "Play did not start: " + g_editor.PlayMessage); return; }
                    NextSmokeStage();
                    return;
                case 1:
                    if (g_smoke.Mode == SmokeMode::PlayCancel)
                    {
                        if (SmokeStageSeconds() < g_smoke.CancelAfterSeconds) return;
                        if (!g_editor.PlayBuildPending)
                        { FinishSmoke(false, "Build finished before it could be canceled; use a longer build."); return; }
                        Jevaing::Internal::Logger::Info(std::string("Smoke: canceling during phase: ") +
                            Jevaing::Internal::BuildPhaseToString(g_editor.PlayBuildProgress->Phase.load()));
                        CancelPlayBuild(false);
                        NextSmokeStage();
                        return;
                    }
                    if (g_editor.Playing && g_editor.PlayingExternal && g_editor.GameProcess)
                    {
                        g_smoke.GameProcessId = GetProcessId(g_editor.GameProcess);
                        Jevaing::Internal::Logger::Info("Smoke: game started, pid " +
                            std::to_string(g_smoke.GameProcessId));
                        NextSmokeStage();
                    }
                    else if (!g_editor.PlayBuildPending && !g_editor.Playing)
                        FinishSmoke(false, "Play failed: " + g_editor.PlayMessage);
                    else if (SmokeStageSeconds() > 1800.0)
                        FinishSmoke(false, "Play compilation timed out.");
                    return;
                case 2:
                    if (g_smoke.Mode == SmokeMode::PlayCancel)
                    {
                        if (!g_editor.PlayBuildPending)
                        {
                            const bool ok = g_editor.PlayMessage == "Play canceled." && !g_editor.Playing;
                            FinishSmoke(ok, ok ? "Play compilation canceled in " +
                                std::to_string(static_cast<int>(SmokeStageSeconds() * 1000.0)) + " ms" :
                                "Cancel left an unexpected state: " + g_editor.PlayMessage);
                        }
                        else if (SmokeStageSeconds() > 15.0)
                            FinishSmoke(false, "Cancel did not stop the compilation within 15 s.");
                        return;
                    }
                    if (SmokeStageSeconds() < 4.0) return;
                    if (!g_editor.Playing || !g_editor.GameProcess)
                    { FinishSmoke(false, "Game exited before Stop."); return; }
                    Jevaing::Internal::Logger::Info(std::string("Smoke: game window ") +
                        (g_editor.GameEmbedded ? "embedded in the Game panel." : "in a separate window."));
                    StopPlayMode();
                    NextSmokeStage();
                    return;
                case 3:
                {
                    bool processGone = true;
                    if (HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, g_smoke.GameProcessId))
                    {
                        processGone = WaitForSingleObject(process, 3000) == WAIT_OBJECT_0;
                        CloseHandle(process);
                    }
                    const bool ok = processGone && !g_editor.Playing && CurrentEditorMode() == EditorMode::Edit;
                    FinishSmoke(ok, ok ? "Play compiled, launched the game and Stop closed it" :
                        "Stop did not close the game or restore Edit mode.");
                    return;
                }
                default:
                    return;
            }
        }

        if (g_smoke.Mode == SmokeMode::Undo)
        {
            // Create an entity (one undo-worthy action, no mouse/ImGui
            // widgets involved, exactly like other editor code paths that
            // call CreateEntity + MarkSceneChanged), let UpdateUndoSystem
            // (already run this frame, before UpdateSmokeTest) close out and
            // push that entry, then drive real Undo/Redo and check the
            // entity actually disappears and reappears.
            switch (g_smoke.Stage)
            {
                case 0:
                {
                    const Jevaing::EntityId id = g_editor.EditScene.CreateEntity("SmokeUndoBody");
                    MarkSceneChanged();
                    g_editor.SelectedEntity = id;
                    g_smoke.Body = id;
                    NextSmokeStage();
                    return;
                }
                case 1:
                    // Give UpdateUndoSystem one more frame to close out the entry.
                    if (SmokeStageSeconds() < 0.1) return;
                    if (g_undoStack.empty())
                    { FinishSmoke(false, "Creating an entity did not push an undo entry."); return; }
                    NextSmokeStage();
                    return;
                case 2:
                    PerformUndo();
                    if (g_editor.EditScene.FindEntity(g_smoke.Body))
                    { FinishSmoke(false, "Undo did not remove the created entity."); return; }
                    if (g_redoStack.empty())
                    { FinishSmoke(false, "Undo did not push a redo entry."); return; }
                    NextSmokeStage();
                    return;
                case 3:
                    PerformRedo();
                {
                    const bool ok = g_editor.EditScene.FindEntityByName("SmokeUndoBody") != nullptr &&
                        g_redoStack.empty();
                    FinishSmoke(ok, ok
                        ? "Undo removed the created entity and Redo brought it back"
                        : "Redo did not restore the created entity.");
                    return;
                }
                default:
                    return;
            }
        }

        if (g_smoke.Mode == SmokeMode::UndoIdle)
        {
            // Nothing in this mode ever touches the scene: UpdateUndoSystem
            // runs every frame regardless (called unconditionally from
            // RenderEditor), so if it is still doing real work while idle,
            // the undo stack would grow or stray temp files would appear.
            switch (g_smoke.Stage)
            {
                case 0:
                    g_smoke.UndoEntityCountBeforeStress = g_undoStack.size();
                    NextSmokeStage();
                    return;
                case 1:
                    // 60 fully idle frames (~1 s): nothing creates, renames
                    // or drags anything.
                    if (SmokeStageSeconds() < 1.0) return;
                    NextSmokeStage();
                    return;
                case 2:
                {
                    const bool stackUnchanged = g_undoStack.size() == g_smoke.UndoEntityCountBeforeStress;
                    FinishSmoke(stackUnchanged, stackUnchanged
                        ? "Idle frames pushed no spurious undo entries (no snapshot work while nothing changes)"
                        : "UpdateUndoSystem pushed entries while the scene was never touched.");
                    return;
                }
                default:
                    return;
            }
        }

        if (g_smoke.Mode == SmokeMode::UndoStress)
        {
            // A realistic sequence (create, rename, add component, create +
            // reparent, duplicate, delete), each its own undo entry because
            // every action lands in its own frame with nothing "active" in
            // between (exactly how discrete clicks behave in real usage),
            // followed by 100+ consecutive Undo/Redo calls cycling over the
            // same entries multiple times, checking the scene is correct at
            // every checkpoint. This is the scenario the move-based history
            // corrupted: Undo, Redo, Undo again lost the original state.
            // Entities already in the opened scene before this test's own
            // actions (e.g. menu.scene's camera/UI) are the real baseline to
            // undo back to, not a hardcoded count.
            static std::size_t s_undoStressBaselineEntityCount = 0;
            switch (g_smoke.Stage)
            {
                case 0:
                {
                    s_undoStressBaselineEntityCount = g_editor.EditScene.GetEntities().size();
                    const Jevaing::EntityId id = g_editor.EditScene.CreateEntity("StressA");
                    MarkSceneChanged();
                    g_editor.SelectedEntity = id;
                    g_smoke.Body = id;
                    NextSmokeStage();
                    return;
                }
                case 1:
                    if (SmokeStageSeconds() < 0.05) return;
                    if (g_undoStack.empty()) { FinishSmoke(false, "Create did not push an undo entry."); return; }
                    NextSmokeStage();
                    return;
                case 2:
                    if (Jevaing::SceneEntity* entity = g_editor.EditScene.FindEntity(g_smoke.Body))
                        entity->Name = "StressA-renamed";
                    MarkSceneChanged();
                    NextSmokeStage();
                    return;
                case 3:
                    if (SmokeStageSeconds() < 0.05) return;
                    if (g_undoStack.size() != 2) { FinishSmoke(false, "Rename did not push its own undo entry."); return; }
                    NextSmokeStage();
                    return;
                case 4:
                    if (Jevaing::SceneEntity* entity = g_editor.EditScene.FindEntity(g_smoke.Body))
                        entity->BoxCollider2D = Jevaing::BoxCollider2DComponent{};
                    MarkSceneChanged();
                    NextSmokeStage();
                    return;
                case 5:
                    if (SmokeStageSeconds() < 0.05) return;
                    if (g_undoStack.size() != 3) { FinishSmoke(false, "Add Component did not push its own undo entry."); return; }
                    NextSmokeStage();
                    return;
                case 6:
                {
                    const Jevaing::EntityId id = g_editor.EditScene.CreateEntity("StressB");
                    g_editor.EditScene.SetParent(id, g_smoke.Body);
                    g_smoke.BodyB = id;
                    MarkSceneChanged();
                    NextSmokeStage();
                    return;
                }
                case 7:
                    if (SmokeStageSeconds() < 0.05) return;
                    if (g_undoStack.size() != 4) { FinishSmoke(false, "Create+reparent did not push its own undo entry."); return; }
                    NextSmokeStage();
                    return;
                case 8:
                    g_editor.EditScene.Instantiate(g_smoke.Body);
                    MarkSceneChanged();
                    NextSmokeStage();
                    return;
                case 9:
                    if (SmokeStageSeconds() < 0.05) return;
                    if (g_undoStack.size() != 5) { FinishSmoke(false, "Duplicate did not push its own undo entry."); return; }
                    NextSmokeStage();
                    return;
                case 10:
                    g_editor.EditScene.DestroyImmediate(g_smoke.BodyB);
                    MarkSceneChanged();
                    NextSmokeStage();
                    return;
                case 11:
                    if (SmokeStageSeconds() < 0.05) return;
                    if (g_undoStack.size() != 6) { FinishSmoke(false, "Delete did not push its own undo entry."); return; }
                    g_smoke.UndoEntityCountBeforeStress = g_editor.EditScene.GetEntities().size();
                    NextSmokeStage();
                    return;
                case 12:
                {
                    const std::size_t afterAllActions = g_smoke.UndoEntityCountBeforeStress;
                    int operationCount = 0;
                    bool ok = true;
                    std::string failure;
                    auto checkEntityCount = [&](std::size_t expected, const char* label)
                    {
                        const std::size_t actual = g_editor.EditScene.GetEntities().size();
                        if (actual != expected)
                        {
                            ok = false;
                            failure = std::string(label) + ": expected " + std::to_string(expected) +
                                " entities, got " + std::to_string(actual);
                        }
                    };
                    // Each repetition does 6 (full undo) + 6 (full redo) +
                    // 3 (partial undo) + 3 (partial redo) = 18 calls; six
                    // repetitions = 108 calls, over the requested 100, and
                    // crucially cycles over the SAME six entries repeatedly.
                    for (int repetition = 0; repetition < 6 && ok; ++repetition)
                    {
                        for (int i = 0; i < 6; ++i) { PerformUndo(); ++operationCount; }
                        checkEntityCount(s_undoStressBaselineEntityCount, "After undoing every action");
                        for (int i = 0; i < 6; ++i) { PerformRedo(); ++operationCount; }
                        checkEntityCount(afterAllActions, "After redoing every action");
                        for (int i = 0; i < 3; ++i) { PerformUndo(); ++operationCount; }
                        for (int i = 0; i < 3; ++i) { PerformRedo(); ++operationCount; }
                        checkEntityCount(afterAllActions, "After a partial undo/redo cycle");
                    }
                    if (ok)
                    {
                        const Jevaing::SceneEntity* renamed = g_editor.EditScene.FindEntity(g_smoke.Body);
                        if (!renamed || renamed->Name != "StressA-renamed" || !renamed->BoxCollider2D)
                        {
                            ok = false;
                            failure = "Final state lost the rename or the added component.";
                        }
                    }
                    FinishSmoke(ok, ok
                        ? std::to_string(operationCount) +
                            " consecutive Undo/Redo calls across repeated cycles kept the scene correct"
                        : failure);
                    return;
                }
                default:
                    return;
            }
        }

        // Simulate: a dynamic body must fall, Pause must freeze it, Step must
        // advance it, and Stop must restore the edit scene.
        switch (g_smoke.Stage)
        {
            case 0:
            {
                // A free-falling body far from the scene content; the scene is
                // never saved in smoke mode.
                Jevaing::Scene& scene = g_editor.EditScene;
                const Jevaing::EntityId id = scene.CreateEntity("SmokeBody");
                Jevaing::SceneEntity* body = scene.FindEntity(id);
                body->Transform.LocalTransform.Position = { 500.0f, 200.0f, 500.0f };
                body->RigidBody3D = Jevaing::RigidBody3DComponent{};
                body->BoxCollider3D = Jevaing::BoxCollider3DComponent{};
                g_smoke.Body = id;
                g_smoke.StartY = SmokeBodyY(scene);
                StartSceneSimulation();
                if (!g_editor.Playing || g_editor.PlayingExternal)
                { FinishSmoke(false, "Simulate Scene did not start."); return; }
                NextSmokeStage();
                return;
            }
            case 1:
                if (SmokeStageSeconds() < 0.6) return;
                if (!(SmokeBodyY(g_editor.PlayScene) < g_smoke.StartY - 0.05f))
                { FinishSmoke(false, "Dynamic body did not fall during Simulate."); return; }
                g_editor.Paused = true;
                NextSmokeStage();
                return;
            case 2:
                g_smoke.PausedY = SmokeBodyY(g_editor.PlayScene);
                NextSmokeStage();
                return;
            case 3:
                if (SmokeStageSeconds() < 0.5) return;
                if (std::fabs(SmokeBodyY(g_editor.PlayScene) - g_smoke.PausedY) > 1e-5f)
                { FinishSmoke(false, "Body moved while paused."); return; }
                g_editor.StepRequested = true;
                NextSmokeStage();
                return;
            case 4:
                if (g_editor.StepRequested) return;
                if (!(SmokeBodyY(g_editor.PlayScene) < g_smoke.PausedY))
                { FinishSmoke(false, "Step did not advance the falling body."); return; }
                StopPlayMode();
                NextSmokeStage();
                return;
            case 5:
            {
                const bool restored = !g_editor.Playing &&
                    std::fabs(SmokeBodyY(g_editor.EditScene) - g_smoke.StartY) < 1e-5f;
                FinishSmoke(restored, restored
                    ? "Simulate moved physics, Pause froze it, Step advanced and Stop restored the scene"
                    : "Stop did not restore the edit scene.");
                return;
            }
            default:
                return;
        }
    }

    std::string g_initialSelection; // --select <entity name>
    bool g_passive = false;         // --passive: no focus, no input, no layout save (screenshots)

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

        // Smoke runs must not steal focus or react to the user's real mouse/keyboard.
        ShowWindow(hwnd, g_smoke.Mode != SmokeMode::None || g_passive ? SW_SHOWNOACTIVATE : SW_SHOWDEFAULT);
        UpdateWindow(hwnd);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = "JevaingEditor-layout-v3.ini";
        if (g_smoke.Mode != SmokeMode::None || g_passive)
        {
            io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoKeyboard;
            io.IniFilename = nullptr; // never overwrite the user's layout
        }

        LoadEditorFonts();
        ApplyEditorTheme();
        ImGui_ImplWin32_Init(hwnd);
        ImGui_ImplDX11_Init(g_device, g_context);
        if (!initialProject.empty()) LoadProject(initialProject);
        if (g_editor.HasProject && !g_initialSelection.empty())
            for (const auto& candidate : g_editor.EditScene.GetEntities())
                if (candidate.Name == g_initialSelection) { g_editor.SelectedEntity = candidate.Id; break; }
        g_smoke.StageStart = std::chrono::steady_clock::now();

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
            UpdateSmokeTest();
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
        CancelPlayBuild(true);
        if (g_editor.HasProject) RemoveOwnPlayBuild(g_editor.Project.ProjectDirectory);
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
        // The Logger already mirrors messages to stdout for smoke runs.
        const int exitCode = g_smoke.Mode == SmokeMode::None ? 0
            : (g_smoke.ExitCode < 0 ? 2 : g_smoke.ExitCode);
        if (g_editor.PlayBuildPending && g_editor.PlayBuildFuture.valid() &&
            g_editor.PlayBuildFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            // The detached build thread still uses engine globals: skip static
            // destructors. Closing our handles kills its job (CMake/MSBuild).
            Jevaing::Internal::Logger::SetSink({});
            std::fflush(stdout);
            std::fflush(stderr);
            ExitProcess(static_cast<UINT>(exitCode));
        }
        return exitCode;
    }

    bool CheckClose(float actual, float expected, const char* name)
    {
        if (std::fabs(actual - expected) < 0.0005f) return true;
        Jevaing::Internal::Logger::Error(std::string("[FAIL] ") + name + ": expected " +
            std::to_string(expected) + " got " + std::to_string(actual));
        return false;
    }

    // Exercises the exact resize formula the Scene View collider-edit
    // handles call, without any mouse/camera simulation: dragging the +edge
    // out by 0.4 should grow the size by 0.4 and shift the centre by 0.2
    // towards it; dragging the -edge the same physical distance should grow
    // the size by the same 0.4 but shift the centre the other way.
    int RunColliderMathTest()
    {
        bool ok = true;
        // +X edge dragged outward (amount = +0.4): size grows, centre moves +.
        ok &= CheckClose(ApplyColliderAxisOffset(0.0f, 0.4f), 0.2f, "offset after +edge drag");
        ok &= CheckClose(ApplyColliderAxisSize(1.0f, 0.4f, 1.0f), 1.4f, "size after +edge drag");
        // -X edge dragged further out, i.e. amount = -0.4 (further negative):
        // size grows the same amount, but the centre moves the other way.
        ok &= CheckClose(ApplyColliderAxisOffset(0.0f, -0.4f), -0.2f, "offset after -edge drag");
        ok &= CheckClose(ApplyColliderAxisSize(1.0f, -0.4f, -1.0f), 1.4f, "size after -edge drag");
        // Dragging an edge inward shrinks the collider, never below the
        // minimum extent, and never flips sign.
        ok &= CheckClose(ApplyColliderAxisSize(0.05f, -0.2f, 1.0f), kMinColliderExtent, "size clamps at minimum");
        // A non-resizing drag (amount = 0) must be a no-op.
        ok &= CheckClose(ApplyColliderAxisOffset(1.5f, 0.0f), 1.5f, "offset unchanged with no drag");
        ok &= CheckClose(ApplyColliderAxisSize(1.5f, 0.0f, 1.0f), 1.5f, "size unchanged with no drag");

        if (ok) Jevaing::Internal::Logger::Info("[PASS] Collider edge-resize math keeps the opposite edge fixed");
        return ok ? 0 : 2;
    }

    // Regression test for the explicit collider selection fix: an entity
    // with more than one collider component present (unusual, but the data
    // model allows it) must resolve to the EXACT component the Inspector
    // checkbox named, not "the first one present" by priority order, and
    // must turn off cleanly once that component is removed.
    int RunColliderSelectionTest()
    {
        Jevaing::Scene scene("ColliderSelectionTest");
        const Jevaing::EntityId id = scene.CreateEntity("Both");
        Jevaing::SceneEntity* entity = scene.FindEntity(id);
        entity->BoxCollider2D = Jevaing::BoxCollider2DComponent{};
        entity->SphereCollider3D = Jevaing::SphereCollider3DComponent{};

        bool ok = true;
        // The old priority-based CurrentColliderEditKind would have
        // returned Box2D here regardless of what was requested, since
        // BoxCollider2D has higher priority than SphereCollider3D.
        ok &= CheckClose(
            ValidatedColliderEditKind(*entity, ColliderEditKind::Sphere3D) == ColliderEditKind::Sphere3D ? 1.0f : 0.0f,
            1.0f, "Requesting Sphere3D on an entity that also has Box2D must return Sphere3D");
        ok &= CheckClose(
            ValidatedColliderEditKind(*entity, ColliderEditKind::Box2D) == ColliderEditKind::Box2D ? 1.0f : 0.0f,
            1.0f, "Requesting Box2D on the same entity must still return Box2D");

        // Removing the targeted component must invalidate the request
        // instead of silently falling back to whichever collider remains.
        entity->SphereCollider3D.reset();
        ok &= CheckClose(
            ValidatedColliderEditKind(*entity, ColliderEditKind::Sphere3D) == ColliderEditKind::None ? 1.0f : 0.0f,
            1.0f, "Requesting a removed component must return None, not fall back to another collider");

        if (ok) Jevaing::Internal::Logger::Info(
            "[PASS] Collider editing resolves the exact Inspector-selected component, not the first one present");
        return ok ? 0 : 2;
    }

    // Regression test for the visual Canvas/RectTransform editor (0.0.15):
    // confirms Scene::ComputeUIRect's NDC output follows the exact linear
    // relationship the editor's drag math (ScreenDeltaToUIPixels) assumes
    // and inverts, so a mouse drag always moves/resizes a Canvas element by
    // the amount it visually appears to move/resize, in both directions.
    int RunUIRectMathTest()
    {
        Jevaing::Scene scene("UIRectMathTest");
        const Jevaing::EntityId canvasId = scene.CreateEntity("Canvas");
        Jevaing::SceneEntity* canvasEntity = scene.FindEntity(canvasId);
        canvasEntity->Canvas = Jevaing::CanvasComponent{};
        canvasEntity->Canvas->ReferenceResolution = { 1920.0f, 1080.0f };

        const Jevaing::EntityId panelId = scene.CreateEntity("Panel");
        scene.SetParent(panelId, canvasId);
        const Jevaing::EntityId detachedId = scene.CreateEntity("Detached");

        // Every CreateEntity/SetParent call above may reallocate the
        // entities vector, invalidating earlier raw pointers; only resolve
        // pointers after every entity that will be created has been.
        Jevaing::SceneEntity* panel = scene.FindEntity(panelId);
        panel->RectTransform = Jevaing::RectTransformComponent{};
        panel->RectTransform->AnchorMin = { 0.5f, 0.5f };
        panel->RectTransform->AnchorMax = { 0.5f, 0.5f };
        panel->RectTransform->Pivot = { 0.5f, 0.5f };
        panel->RectTransform->SizeDelta = { 400.0f, 200.0f };
        panel->RectTransform->AnchoredPosition = { 0.0f, 0.0f };
        panel->UIImage = Jevaing::UIImageComponent{};
        scene.FindEntity(detachedId)->UIImage = Jevaing::UIImageComponent{};

        bool ok = true;
        ok &= CheckClose(scene.ComputeUIRect(detachedId).has_value() ? 1.0f : 0.0f, 0.0f,
            "An entity with no RectTransform must not resolve a UI rect");

        const auto before = scene.ComputeUIRect(panelId);
        if (!before)
        {
            Jevaing::Internal::Logger::Error("UI rect math test: a valid Canvas child did not resolve a UI rect.");
            return 2;
        }
        ok &= CheckClose(before->Size.X, 400.0f * 2.0f / 1920.0f, "Panel width in NDC before any drag");
        ok &= CheckClose(before->Size.Y, 200.0f * 2.0f / 1080.0f, "Panel height in NDC before any drag");
        ok &= CheckClose(before->Center.X, 0.0f, "Centered panel starts at NDC X=0");
        ok &= CheckClose(before->Center.Y, 0.0f, "Centered panel starts at NDC Y=0");

        // Moving AnchoredPosition by exactly half the reference resolution
        // must move the rect by exactly 1 NDC unit (half the visible
        // width/height) — the same linear relationship
        // ScreenDeltaToUIPixels assumes when converting a mouse drag.
        panel->RectTransform->AnchoredPosition = { 960.0f, 540.0f };
        const auto afterMove = scene.ComputeUIRect(panelId);
        ok &= CheckClose(afterMove->Center.X, before->Center.X + 1.0f, "Moving by half the reference width moves 1 NDC unit in X");
        ok &= CheckClose(afterMove->Center.Y, before->Center.Y + 1.0f, "Moving by half the reference height moves 1 NDC unit in Y");
        panel->RectTransform->AnchoredPosition = { 0.0f, 0.0f };

        // Growing SizeDelta by the full reference resolution must grow the
        // rect by exactly 2 NDC units (the whole visible range) per axis.
        panel->RectTransform->SizeDelta = { 400.0f + 1920.0f, 200.0f + 1080.0f };
        const auto afterResize = scene.ComputeUIRect(panelId);
        ok &= CheckClose(afterResize->Size.X, before->Size.X + 2.0f, "Growing by the full reference width grows 2 NDC units in X");
        ok &= CheckClose(afterResize->Size.Y, before->Size.Y + 2.0f, "Growing by the full reference height grows 2 NDC units in Y");

        if (ok) Jevaing::Internal::Logger::Info(
            "[PASS] UI rect NDC math matches the linear relationship the Canvas drag editor depends on");
        return ok ? 0 : 2;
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
    if (argc > 1 && std::string(argv[1]) == "--collider-math-test")
    {
        return RunColliderMathTest();
    }
    if (argc > 1 && std::string(argv[1]) == "--collider-selection-test")
    {
        return RunColliderSelectionTest();
    }
    if (argc > 1 && std::string(argv[1]) == "--ui-rect-math-test")
    {
        return RunUIRectMathTest();
    }


    std::string project;
    for (int index = 1; index < argc; ++index)
    {
        const std::string argument = argv[index];
        if (argument == "--project" && index + 1 < argc) project = argv[++index];
        else if (argument == "--select" && index + 1 < argc) g_initialSelection = argv[++index];
        // --passive is for screenshots/automation only and never triggers Play
        // on its own (ImGuiConfigFlags_NoMouse/NoKeyboard discard real input
        // while it's active), so unlike the --smoke-* modes below it must NOT
        // carry auto-trust: there is no reason for it to skip the trust popup
        // if something unexpected ever does call StartPlayMode() while passive.
        else if (argument == "--passive") { g_passive = true; }
        else if (argument == "--smoke-play") { g_smoke.Mode = SmokeMode::Play; g_autoTrustPlayBuilds = true; }
        else if (argument == "--smoke-play-cancel") { g_smoke.Mode = SmokeMode::PlayCancel; g_autoTrustPlayBuilds = true; }
        else if (argument == "--smoke-simulate") { g_smoke.Mode = SmokeMode::Simulate; g_autoTrustPlayBuilds = true; }
        else if (argument == "--smoke-undo") { g_smoke.Mode = SmokeMode::Undo; g_autoTrustPlayBuilds = true; }
        else if (argument == "--undo-stress-test") { g_smoke.Mode = SmokeMode::UndoStress; g_autoTrustPlayBuilds = true; }
        else if (argument == "--undo-idle-test") { g_smoke.Mode = SmokeMode::UndoIdle; g_autoTrustPlayBuilds = true; }
        else if (argument == "--smoke-cancel-after" && index + 1 < argc)
            g_smoke.CancelAfterSeconds = std::max(0.0, std::atof(argv[++index]));
        else
        {
            std::fprintf(stderr, "Unknown argument: %s\n"
                "Usage: JevaingEditor [--project <jevaing.project> [--select <object name>]] [--passive] "
                "[--smoke-play | --smoke-play-cancel [--smoke-cancel-after <s>] | --smoke-simulate]\n", argument.c_str());
            return 1;
        }
    }
    if (g_smoke.Mode != SmokeMode::None && project.empty())
    {
        std::fprintf(stderr, "Smoke tests require --project.\n");
        return 1;
    }
    g_keepRecentProjectsUnchanged = g_smoke.Mode != SmokeMode::None || g_passive;
    return RunEditor(project);
}
