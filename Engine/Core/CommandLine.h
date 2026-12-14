#pragma once

#include <cstdint>
#include <string>

namespace Jevaing::Internal
{
    struct CommandLineOptions
    {
        bool ShowHelp = false;
        bool ShowVersion = false;
        bool SelfTest = false;
        bool ShowRendererInfo = false;
        bool GraphicsTest = false;
        bool PenguinGraphicsTest = false;
        bool GraphicsTest3D = false;
        bool PenguinTest3D = false;
        bool Gummy3DTest = false;
        bool ModelTest = false;
        bool TextureTest = false;
        bool MaterialTest = false;
        bool LightingTest = false;
        bool MultiModelTest = false;
        bool AssetCacheTest = false;
        bool AssetErrorTest = false;
        bool AssetInfo = false;
        bool Mixed2D3DTest = false;
        bool SceneTest = false;
        bool SceneSerializationTest = false;
        bool HierarchyTest = false;
        bool MouseTest = false;
        bool SpriteTest = false;
        bool GpuMeshTest = false;
        bool ProjectTest = false;
        bool PhysicsInfo = false;
        bool PhysicsFixedStepTest = false;
        bool Physics3DTest = false;
        bool Physics3DStackTest = false;
        bool Physics3DSphereTest = false;
        bool Physics3DTriggerTest = false;
        bool Physics3DRaycastTest = false;
        bool Physics2DTest = false;
        bool Physics2DCircleTest = false;
        bool Physics2DTriggerTest = false;
        bool Physics2DRaycastTest = false;
        bool PhysicsSceneSerializationTest = false;
        bool PhysicsDestroyTest = false;
        bool PhysicsHierarchyTest = false;
        bool BuildTargetInfo = false;
        bool GamepadTest = false;
        bool ProjectTemplateTest = false;
        bool EditorSceneRoundTripTest = false;
        bool PlayModeRestoreTest = false;
        bool ComponentValidationTest = false;
        bool ComponentRoundTripTest = false;
        bool GameplayApiTest = false;
        bool BuildCancelTest = false;
        bool WindowsBuildTest = false;
        bool XboxBuildEnvironmentTest = false;
        bool IconToolTest = false;
        bool IconBuildTest = false;
        bool UndoSnapshotBenchmark = false;
        bool OffscreenResizeTest = false;
        bool DrawCallCountTest = false;
        bool FontRenderTest = false;
        bool RuntimeTest = false;
        bool HasFrameLimit = false;
        std::uint64_t FrameLimit = 0;
        std::string Renderer;
        std::string ModelTestPath;
        std::string AssetInfoPath;
        std::string ProjectTestPath;
        // Writes a script-field reflection manifest and exits, without ever
        // opening a window: run by the editor against its own just-compiled
        // Play/Build executable (already trusted) so the Inspector can learn
        // a script's JEVAING_FIELD fields without executing project code
        // inside the editor process itself.
        bool DumpScriptFields = false;
        std::string DumpScriptFieldsOutputPath;
        std::string DumpScriptFieldsPaths; // semicolon-separated project-relative paths
    };

    bool ParseCommandLine(
        int argc,
        char** argv,
        CommandLineOptions& options,
        std::string& error
    );

    void PrintCommandLineHelp();
}
