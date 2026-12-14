#pragma once

#include <string>
#include <vector>

namespace Jevaing
{
    struct ProjectConfig
    {
        std::string Name;
        std::string StartupScene;
        std::string AssetRoot = "Assets";
        std::string SceneRoot = "Scenes";
        std::string ProjectDirectory;
        // Project-relative .scene paths included in Play builds and
        // exports, besides StartupScene. Persisted so a scene a running
        // game switches to at runtime (e.g. SceneManager::LoadScene from a
        // menu button) is actually staged and loadable, not just whatever
        // happens to be open in the editor when Play is pressed. Empty
        // (e.g. a project saved before this existed) falls back to just
        // StartupScene.
        std::vector<std::string> ScenesInBuild;

        // Project Settings (0.0.15): identity, window and icon metadata for
        // Play and exported builds. All optional; empty/zero means "use the
        // engine default" (see GetEffective* helpers below).
        std::string ProductName;   // shown as window title / exe metadata; defaults to Name
        std::string CompanyName;
        std::string Version = "1.0.0";
        std::string Description;
        std::string ProductId;     // free-form identifier, e.g. "com.studio.game"
        std::string IconPath;      // project-relative PNG/ICO, e.g. "Assets/Icon/icon.png"
        int DefaultWidth = 1280;
        int DefaultHeight = 720;
        bool Fullscreen = false;
        bool Resizable = true;

        std::string GetEffectiveProductName() const { return ProductName.empty() ? Name : ProductName; }
    };

    class Project
    {
    public:
        static bool Validate(const ProjectConfig& config, std::string& error);
        static bool ResolvePathChecked(const ProjectConfig& config,
            const std::string& relativePath, std::string& resolved, std::string& error);
        static bool Load(
            const std::string& path,
            ProjectConfig& config,
            std::string& error
        );

        static bool Save(
            const std::string& path,
            const ProjectConfig& config,
            std::string& error
        );

        static std::string ResolvePath(
            const ProjectConfig& config,
            const std::string& projectRelativePath
        );

        static std::string ResolveAssetPath(
            const ProjectConfig& config,
            const std::string& assetRelativePath
        );

        static std::string ResolveStartupScenePath(const ProjectConfig& config);

    private:
        static bool LoadSingle(const std::string& path, ProjectConfig& config,
            std::string& error);
    };
}
