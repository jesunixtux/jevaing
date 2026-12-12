#pragma once

#include <cstdint>
#include <sstream>
#include <string>

#include "Game.h"
#include "Scene.h"

// Unity-style global services: Time, Screen, Application, Debug, PlayerPrefs
// and SceneManager, plus RunProject(), which runs a Jevaing project (scenes +
// behaviours) without writing a Game class.
namespace Jevaing
{
    namespace Time
    {
        // Scaled seconds since the previous frame (Time.deltaTime).
        float DeltaTime();
        // Unscaled seconds since the previous frame.
        float UnscaledDeltaTime();
        // Scaled seconds since the game started (Time.time).
        float Elapsed();
        // Unscaled seconds since the game started (Time.realtimeSinceStartup).
        float RealtimeSinceStartup();
        // Fixed physics step (Time.fixedDeltaTime). Default 1/60.
        float FixedDeltaTime();
        void SetFixedDeltaTime(float seconds);
        // 0 pauses gameplay, 0.5 is slow motion, 1 is normal (Time.timeScale).
        float TimeScale();
        void SetTimeScale(float scale);
        std::uint64_t FrameCount();
        // Largest delta a single frame may report (Time.maximumDeltaTime).
        float MaximumDeltaTime();
        void SetMaximumDeltaTime(float seconds);
    }

    namespace Screen
    {
        int Width();
        int Height();
        float AspectRatio();
    }

    namespace Application
    {
        // Ends the game loop after the current frame (Application.Quit).
        void Quit();
        bool IsQuitRequested();
        // Folder that contains jevaing.project and the exported content.
        const std::string& DataPath();
        // Per-user writable folder for saves: %APPDATA%/Jevaing/<ProductName>.
        std::string PersistentDataPath();
        const std::string& ProductName();
        void SetProductName(const std::string& name);
        // Legacy behaviour closes the window on Escape. RunProject turns it off.
        void SetQuitOnEscape(bool quit);
    }

    namespace Debug
    {
        void LogMessage(int severity, const std::string& message);

        // Debug.Log("Score: ", score, " lives: ", lives) — any streamable values.
        template <typename... Args>
        void Log(const Args&... args)
        {
            std::ostringstream stream;
            (stream << ... << args);
            LogMessage(0, stream.str());
        }

        template <typename... Args>
        void LogWarning(const Args&... args)
        {
            std::ostringstream stream;
            (stream << ... << args);
            LogMessage(1, stream.str());
        }

        template <typename... Args>
        void LogError(const Args&... args)
        {
            std::ostringstream stream;
            (stream << ... << args);
            LogMessage(2, stream.str());
        }
    }

    // Small persistent key/value store (PlayerPrefs). Values are written to
    // Application::PersistentDataPath()/PlayerPrefs.txt on every change.
    namespace PlayerPrefs
    {
        void SetInt(const std::string& key, int value);
        int GetInt(const std::string& key, int defaultValue = 0);
        void SetFloat(const std::string& key, float value);
        float GetFloat(const std::string& key, float defaultValue = 0.0f);
        void SetString(const std::string& key, const std::string& value);
        std::string GetString(const std::string& key, const std::string& defaultValue = {});
        bool HasKey(const std::string& key);
        void DeleteKey(const std::string& key);
        void DeleteAll();
        void Save();
        // Forces another file (used by tests). Empty restores the default.
        void SetStoragePathForTesting(const std::string& path);
    }

    namespace SceneManager
    {
        // Loads a scene at the start of the next frame. Accepts a project
        // relative path ("Scenes/level2.scene") or a bare name ("level2").
        void LoadScene(const std::string& scene);
        void ReloadScene();
        // The scene currently run by RunProject / ProjectGame (or nullptr).
        Scene* GetActiveScene();
        const std::string& GetActiveScenePath();
    }

    // Game implementation that runs a Jevaing project the Unity way: it loads
    // jevaing.project, opens the startup scene, runs attached behaviours,
    // physics, animation, audio and UI, and draws 2D, 3D and OnGUI.
    class ProjectGame : public Game
    {
    public:
        explicit ProjectGame(std::string projectFile = {});

        bool Failed() const { return m_failed; }
        const std::string& GetError() const { return m_error; }

        void OnStart() override;
        void OnUpdate(double deltaTime) override;
        void OnRender(Graphics2D& graphics) override;
        void OnRender(Graphics3D& graphics) override;
        void OnStop() override;

    private:
        bool LoadSceneNow(const std::string& relativePath);

        std::string m_projectFile;
        std::string m_projectDirectory;
        std::string m_assetRoot;
        std::string m_sceneRoot;
        std::string m_startupScene;
        std::unique_ptr<Scene> m_scene;
        std::string m_error;
        bool m_failed = false;
    };

    // Finds jevaing.project next to the executable (or in a parent folder while
    // developing), then runs it with ProjectGame. Returns the process exit code.
    int RunProject(int argc, char** argv, GameConfig config = {});
}
