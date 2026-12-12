#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include <Jevaing/Project.h>

namespace Jevaing::Internal
{
    enum class BuildTarget
    {
        WindowsDesktopX64,
        XboxDevModeUwpX64,
        XboxOneGdkX64,
        XboxSeriesGdkX64
    };

    enum class BuildConfiguration
    {
        Debug,
        Release
    };

    struct BuildTargetInfo
    {
        BuildTarget Target = BuildTarget::WindowsDesktopX64;
        std::string DisplayName;
        bool Available = false;
        bool Experimental = false;
        std::string Reason;
    };

    struct BuildSettings
    {
        BuildTarget Target = BuildTarget::WindowsDesktopX64;
        BuildConfiguration Configuration = BuildConfiguration::Debug;
        std::string OutputDirectory = "Builds";
        std::string StartupScene;
        std::vector<std::string> ScenesInBuild;
        bool TrustProjectBuildScripts = false;
        bool SmokeTestExport = false;
    };

    struct BuildResult
    {
        bool Success = false;
        bool Canceled = false;
        std::string Message;
        std::string OutputPath;
        // Compiler/CMake lines that look like errors, for the editor Console.
        std::vector<std::string> ErrorLines;
    };

    enum class BuildPhase
    {
        Idle,
        WaitingForLock,
        Configuring,
        Compiling,
        Staging,
        SmokeTest,
        Finished
    };

    const char* BuildPhaseToString(BuildPhase phase);

    // Shared between the UI thread and a background build. The build polls
    // CancelRequested and terminates its whole process tree when it is set.
    class BuildProgress
    {
    public:
        std::atomic<bool> CancelRequested{ false };
        std::atomic<BuildPhase> Phase{ BuildPhase::Idle };

        void AppendLine(const std::string& line);
        std::vector<std::string> TakeLines();
        std::string LastLine() const;

    private:
        mutable std::mutex m_mutex;
        std::vector<std::string> m_pending;
        std::string m_last;
    };

    const char* BuildTargetToString(BuildTarget target);
    std::vector<BuildTargetInfo> GetBuildTargetInfo();

    bool CreateProjectFromTemplate(
        const std::string& projectName,
        const std::string& parentDirectory,
        std::string& projectFile,
        std::string& error
    );

    BuildResult BuildWindowsDesktop(
        const ProjectConfig& project,
        const BuildSettings& settings,
        bool runAfterBuild
    );

    // Same as above; progress may be null. Child processes run without a
    // console window and their output is forwarded to progress.
    BuildResult BuildWindowsDesktop(
        const ProjectConfig& project,
        const BuildSettings& settings,
        bool runAfterBuild,
        BuildProgress* progress
    );

    // Folder, relative to the project, where editor Play builds are staged.
    // It is kept outside Builds so exports never include Play leftovers.
    const char* PlayBuildFolderName();

    // Removes Play staging folders whose editor process is no longer alive.
    void CleanupStalePlayBuilds(const std::string& projectDirectory);

    bool EditorSceneRoundTripTest(std::string& error);
    bool PlayModeRestoreTest(std::string& error);
    bool CancellableProcessTest(std::string& error);
}
