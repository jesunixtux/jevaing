#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include <Jevaing/Game.h>
#include <Jevaing/Input.h>
#include <Jevaing/Jevaing.h>

#include "Application.h"
#include "CommandLine.h"
#include "ComponentValidation.h"
#include "GameplayApiTest.h"
#include "InputState.h"
#include "Logger.h"
#include "RuntimeState.h"
#include "Timer.h"
#include "Window.h"
#include "../Build/BuildSystem.h"
#include "../Build/IconTool.h"
#include "../Renderer/Renderer.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <psapi.h>
#include <d3d11.h>
#include "../Renderer/DirectX/D3D11Renderer.h"
#endif

namespace Jevaing::Internal
{
    namespace
    {
        bool ReportTest(bool condition, const std::string& name)
        {
            if (condition)
            {
                Logger::Info("[PASS] " + name);
                return true;
            }

            Logger::Error("[FAIL] " + name);
            return false;
        }

        std::string ResolveTestAssetPath(const std::string& relativePath)
        {
            namespace fs = std::filesystem;

            std::error_code error;
            const fs::path directPath(relativePath);

            if (fs::exists(directPath, error))
            {
                return directPath.string();
            }

#ifdef JEVAING_SOURCE_ROOT
            error.clear();
            const fs::path sourcePath = fs::path(JEVAING_SOURCE_ROOT) / directPath;

            if (fs::exists(sourcePath, error))
            {
                return sourcePath.string();
            }
#endif

            return directPath.string();
        }

        bool PrepareModelAsset(
            const std::string& relativePath,
            std::shared_ptr<const Model>& outputModel,
            std::string& error
        )
        {
            const std::string resolvedPath = ResolveTestAssetPath(relativePath);

            if (!std::filesystem::exists(std::filesystem::path(resolvedPath)))
            {
                error = "Model file does not exist: " + relativePath;
                return false;
            }

            outputModel = Assets::LoadModel(resolvedPath, &error);

            if (!outputModel)
            {
                return false;
            }

            Logger::Info(
                "Loaded external 3D test model: " +
                relativePath +
                " (" +
                std::to_string(outputModel->TriangleCount()) +
                " triangles)"
            );
            return true;
        }

        std::size_t CountTextureReferences(const Model& model)
        {
            std::size_t count = 0;

            for (const Material& material : model.Materials)
            {
                if (!material.BaseColorTexturePath.empty() || material.BaseColorTexture)
                {
                    ++count;
                }
            }

            return count;
        }

        void PrintBounds(const Bounds3D& bounds)
        {
            if (!bounds.Valid)
            {
                std::cout << "Bounds: unknown" << std::endl;
                return;
            }

            std::cout
                << "Bounds: min("
                << bounds.Min.X << ", "
                << bounds.Min.Y << ", "
                << bounds.Min.Z << ") max("
                << bounds.Max.X << ", "
                << bounds.Max.Y << ", "
                << bounds.Max.Z << ")"
                << std::endl;
        }

        int RunAssetInfo(const std::string& path)
        {
            std::shared_ptr<const Model> model;
            std::string error;

            if (!PrepareModelAsset(path, model, error))
            {
                Logger::Error(error);
                return 2;
            }

            std::cout << "Path: " << model->SourcePath << std::endl;
            std::cout << "Format: " << model->Format << std::endl;
            std::cout << "Meshes: " << model->Meshes.size() << std::endl;
            std::cout << "Vertices: " << model->VertexCount() << std::endl;
            std::cout << "Indices: " << model->IndexCount() << std::endl;
            std::cout << "Triangles: " << model->TriangleCount() << std::endl;
            std::cout << "Materials: " << model->Materials.size() << std::endl;
            std::cout << "Textures: " << CountTextureReferences(*model) << std::endl;
            std::cout << "Normals: " << (model->HasNormals() ? "yes" : "no") << std::endl;
            std::cout << "UV0: " << (model->HasUV0() ? "yes" : "no") << std::endl;
            PrintBounds(model->Bounds);
            return 0;
        }

        int RunAssetCacheTest()
        {
            constexpr const char* TuxPath = "geometry/3D/.hide/easter/tux.glb";

            Assets::ClearCache();

            std::string error;
            auto first = Assets::LoadModel(ResolveTestAssetPath(TuxPath), &error);
            auto second = Assets::LoadModel(ResolveTestAssetPath(TuxPath), &error);
            auto third = Assets::LoadModel(ResolveTestAssetPath(TuxPath), &error);

            const std::size_t importCount =
                Assets::GetModelImportCountForPath(ResolveTestAssetPath(TuxPath));

            const bool success =
                first &&
                second &&
                third &&
                first.get() == second.get() &&
                second.get() == third.get() &&
                importCount == 1;

            if (success)
            {
                Logger::Info("[PASS] AssetManager cache reused the model import once.");
                return 0;
            }

            Logger::Error(
                "[FAIL] AssetManager cache test failed. Import count: " +
                std::to_string(importCount) +
                " Error: " +
                error
            );
            return 2;
        }

        int RunAssetErrorTest()
        {
            bool success = true;
            std::string error;

            auto missing = Assets::LoadModel("geometry/3D/does-not-exist.glb", &error);
            success &= ReportTest(!missing && !error.empty(), "Missing model path fails cleanly");

            auto unsupported = Assets::LoadModel("README.md", &error);
            success &= ReportTest(!unsupported && !error.empty(), "Unsupported extension fails cleanly");

            const std::filesystem::path invalidPath =
                std::filesystem::temp_directory_path() / "jevaing-invalid-model.glb";

            {
                std::ofstream invalidFile(invalidPath, std::ios::binary);
                invalidFile << "not a real glb";
            }

            auto invalid = Assets::LoadModel(invalidPath.string(), &error);
            success &= ReportTest(!invalid && !error.empty(), "Invalid model data fails cleanly");

            std::error_code removeError;
            std::filesystem::remove(invalidPath, removeError);

            if (success)
            {
                Logger::Info("[PASS] Asset error paths completed without crashes.");
                return 0;
            }

            Logger::Error("[FAIL] Asset error paths did not behave as expected.");
            return 2;
        }

        int RunProjectTest(const std::string& path)
        {
            ProjectConfig config;
            std::string error;

            if (!Project::Load(path, config, error))
            {
                Logger::Error(error);
                return 2;
            }

            const std::string startupScene = Project::ResolveStartupScenePath(config);

            if (!std::filesystem::exists(std::filesystem::path(startupScene)))
            {
                Logger::Error("Project startup scene does not exist: " + startupScene);
                return 2;
            }

            Logger::Info("[PASS] Project loaded: " + config.Name);
            Logger::Info("StartupScene: " + startupScene);
            Logger::Info("AssetRoot: " + Project::ResolvePath(config, config.AssetRoot));
            return 0;
        }

        Scene CreateCliScene()
        {
            Scene scene("cli-scene");
            scene.SetSkybox(Skybox{});

            const EntityId cameraId = scene.CreateEntity("Camera");
            SceneEntity* camera = scene.FindEntity(cameraId);
            camera->Transform.LocalTransform.Position = { 0.0f, 0.9f, -4.8f };
            camera->Camera = CameraComponent{};
            camera->Camera->Primary = true;
            camera->Camera->Camera.Target = { 0.0f, 0.0f, 0.0f };

            const EntityId tuxId = scene.CreateEntity("Tux");
            SceneEntity* tux = scene.FindEntity(tuxId);
            tux->MeshRenderer = MeshRendererComponent{};
            tux->MeshRenderer->ModelPath = "geometry/3D/.hide/easter/tux.glb";
            tux->MeshRenderer->ModelAsset =
                Assets::LoadModel(ResolveTestAssetPath("geometry/3D/.hide/easter/tux.glb"));

            const EntityId parentId = scene.CreateEntity("Parent");
            SceneEntity* parent = scene.FindEntity(parentId);
            parent->Transform.LocalTransform.Position = { 1.6f, 0.0f, 0.0f };

            const EntityId childId = scene.CreateEntity("Child");
            SceneEntity* child = scene.FindEntity(childId);
            child->Transform.LocalTransform.Position = { 0.6f, 0.0f, 0.0f };
            std::string parentError;
            scene.SetParent(childId, parentId, &parentError);

            return scene;
        }

        int RunHierarchyTest()
        {
            Scene scene("hierarchy-test");
            const EntityId parentId = scene.CreateEntity("Parent");
            const EntityId childId = scene.CreateEntity("Child");
            const EntityId grandChildId = scene.CreateEntity("GrandChild");

            scene.FindEntity(parentId)->Transform.LocalTransform.Position = { 2.0f, 0.0f, 0.0f };
            scene.FindEntity(parentId)->Transform.LocalTransform.Rotation = { 0.0f, Pi * 0.5f, 0.0f };
            scene.FindEntity(childId)->Transform.LocalTransform.Position = { 1.0f, 0.0f, 0.0f };
            scene.FindEntity(grandChildId)->Transform.LocalTransform.Position = { 0.0f, 1.0f, 0.0f };

            std::string error;
            bool success = true;
            success &= ReportTest(scene.SetParent(childId, parentId, &error), "Child can be parented");
            success &= ReportTest(scene.SetParent(grandChildId, childId, &error), "GrandChild can be parented");

            const Transform world = scene.GetWorldTransform(grandChildId);
            success &= ReportTest(world.Position.X > 1.9f, "World transform follows parent movement");
            success &= ReportTest(!scene.SetParent(parentId, grandChildId, &error), "Hierarchy cycle is rejected");

            return success ? 0 : 2;
        }

        int RunSceneSerializationTest()
        {
            Scene scene("serialization-test");
            Skybox skybox;
            skybox.Zenith = { 0.1f, 0.2f, 0.3f, 1.0f };
            scene.SetSkybox(skybox);
            const EntityId cameraId = scene.CreateEntityWithId(10, "Camera");
            SceneEntity* camera = scene.FindEntity(cameraId);
            camera->Transform.LocalTransform.Position = { 0.0f, 1.0f, -5.0f };
            camera->Camera = CameraComponent{};
            camera->Camera->Primary = true;

            const EntityId childId = scene.CreateEntityWithId(20, "Child");
            scene.FindEntity(childId)->Transform.LocalTransform.Position = { 1.0f, 2.0f, 3.0f };
            std::string error;
            scene.SetParent(childId, cameraId, &error);

            const std::filesystem::path scenePath =
                std::filesystem::temp_directory_path() /
                ("jevaing-scene-serialization-" + std::to_string(
                    std::chrono::steady_clock::now().time_since_epoch().count()) + ".scene");

            if (!scene.Save(scenePath.string(), error))
            {
                Logger::Error(error);
                return 2;
            }

            Scene loaded;

            if (!Scene::LoadFromFile(scenePath.string(), ".", loaded, error))
            {
                Logger::Error(error);
                return 2;
            }

            std::error_code removeError;

            bool success = true;
            success &= ReportTest(loaded.GetEntities().size() == 2, "Scene entity count survives save/load");
            success &= ReportTest(loaded.FindEntity(10) != nullptr, "EntityId 10 survives save/load");
            success &= ReportTest(loaded.FindEntityByName("Child") != nullptr, "Entity name survives save/load");
            success &= ReportTest(loaded.FindEntity(20)->Parent == 10, "Parent relationship survives save/load");
            success &= ReportTest(loaded.FindEntity(10)->Camera.has_value(), "Camera component survives save/load");
            success &= ReportTest(loaded.GetSkybox().has_value() &&
                std::abs(loaded.GetSkybox()->Zenith.R - 0.1f) < 0.0001f,
                "Skybox colors survive save/load");

            if (scene.Save(scenePath.string(), error))
            {
                {
                    std::ofstream damaged(scenePath, std::ios::trunc);
                    damaged << "scene=damaged\n[entity]\nid=99\n";
                }
                Scene recovered;
                success &= ReportTest(Scene::LoadFromFile(scenePath.string(), ".", recovered, error) &&
                    recovered.FindEntity(20) != nullptr,
                    "Scene loads backup when the main file is corrupt");
                std::filesystem::remove(scenePath, removeError);
                success &= ReportTest(Scene::LoadFromFile(scenePath.string(), ".", recovered, error) &&
                    recovered.FindEntity(20) != nullptr,
                    "Scene loads backup after interrupted replacement");
            }
            else
            {
                success &= ReportTest(false, "Scene backup save failed: " + error);
            }
            std::filesystem::remove(scenePath, removeError);
            std::filesystem::remove(scenePath.string() + ".bak", removeError);

            Scene unsafeScene("unsafe-assets");
            SceneEntity* unsafeEntity = unsafeScene.FindEntity(unsafeScene.CreateEntity("Sprite"));
            unsafeEntity->SpriteRenderer2D = SpriteRenderer2DComponent{};
            unsafeEntity->SpriteRenderer2D->TexturePath = "../outside.png";
            const auto unsafePath = scenePath.string() + ".unsafe";
            Scene rejected;
            const bool unsafeSaved = unsafeScene.Save(unsafePath, error);
            success &= ReportTest(unsafeSaved &&
                !Scene::LoadFromFile(unsafePath, std::filesystem::temp_directory_path().string(), rejected, error),
                "Scene rejects asset traversal outside its root");
            std::filesystem::remove(unsafePath, removeError);

            return success ? 0 : 2;
        }

        void Simulate(Scene& scene, int steps, double deltaTime)
        {
            for (int step = 0; step < steps; ++step)
            {
                scene.Update(deltaTime);
            }
        }

        Scene CreatePhysics3DScene(bool sphere = false)
        {
            Scene scene("physics-3d");

            const EntityId groundId = scene.CreateEntity("Ground");
            SceneEntity* ground = scene.FindEntity(groundId);
            ground->Transform.LocalTransform.Position = { 0.0f, -0.5f, 0.0f };
            ground->Transform.LocalTransform.Scale = { 8.0f, 1.0f, 8.0f };
            ground->BoxCollider3D = BoxCollider3DComponent{};
            ground->BoxCollider3D->Size = { 1.0f, 1.0f, 1.0f };

            const EntityId bodyId = scene.CreateEntity(sphere ? "Sphere" : "Cube");
            SceneEntity* body = scene.FindEntity(bodyId);
            body->Transform.LocalTransform.Position = { 0.0f, 4.0f, 0.0f };
            body->RigidBody3D = RigidBody3DComponent{};

            if (sphere)
            {
                body->SphereCollider3D = SphereCollider3DComponent{};
                body->SphereCollider3D->Material.Restitution = 0.1f;
            }
            else
            {
                body->BoxCollider3D = BoxCollider3DComponent{};
            }

            return scene;
        }

        Scene CreatePhysics2DScene(bool circle = false)
        {
            Scene scene("physics-2d");

            const EntityId groundId = scene.CreateEntity("Ground");
            SceneEntity* ground = scene.FindEntity(groundId);
            ground->Transform.LocalTransform.Position = { 0.0f, -0.5f, 0.0f };
            ground->Transform.LocalTransform.Scale = { 8.0f, 1.0f, 1.0f };
            ground->BoxCollider2D = BoxCollider2DComponent{};
            ground->BoxCollider2D->Size = { 1.0f, 1.0f };

            const EntityId bodyId = scene.CreateEntity(circle ? "Circle" : "Box");
            SceneEntity* body = scene.FindEntity(bodyId);
            body->Transform.LocalTransform.Position = { 0.0f, 4.0f, 0.0f };
            body->RigidBody2D = RigidBody2DComponent{};

            if (circle)
            {
                body->CircleCollider2D = CircleCollider2DComponent{};
            }
            else
            {
                body->BoxCollider2D = BoxCollider2DComponent{};
            }

            return scene;
        }

        int RunPhysicsInfo()
        {
            PhysicsWorld2D physics2D;
            PhysicsWorld3D physics3D;
            physics2D.Initialize();
            physics3D.Initialize();

            Logger::Info(
                std::string("Physics 2D backend: ") +
                Physics2DBackendToString(physics2D.GetBackend()) +
                (physics2D.IsAvailable() ? " available" : " unavailable")
            );
            Logger::Info(
                std::string("Physics 3D backend: ") +
                Physics3DBackendToString(physics3D.GetBackend()) +
                (physics3D.IsAvailable() ? " available" : " unavailable")
            );

            return ReportTest(
                physics2D.IsAvailable() && physics3D.IsAvailable(),
                "Physics backends initialize"
            ) ? 0 : 2;
        }

        int RunPhysicsFixedStepTest()
        {
            auto runSequence = [](int steps, double renderDelta)
            {
                Scene scene = CreatePhysics3DScene();
                Simulate(scene, steps, renderDelta);
                return scene.FindEntityByName("Cube")->Transform.LocalTransform.Position.Y;
            };

            const float y30 = runSequence(30, 1.0 / 30.0);
            const float y60 = runSequence(60, 1.0 / 60.0);
            const float y144 = runSequence(144, 1.0 / 144.0);

            const bool success =
                std::fabs(y30 - y60) < 0.04f &&
                std::fabs(y144 - y60) < 0.04f;

            return ReportTest(success, "Physics fixed timestep is stable across render deltas") ? 0 : 2;
        }

        int RunPhysics3DTest()
        {
            Scene scene = CreatePhysics3DScene();
            Simulate(scene, 180, 1.0 / 60.0);
            const SceneEntity* cube = scene.FindEntityByName("Cube");
            return ReportTest(cube && cube->Transform.LocalTransform.Position.Y >= 0.45f, "3D dynamic cube rests on static ground") ? 0 : 2;
        }

        int RunPhysics3DStackTest()
        {
            Scene scene("physics-3d-stack");
            SceneEntity* ground = scene.FindEntity(scene.CreateEntity("Ground"));
            ground->Transform.LocalTransform.Position = { 0.0f, -0.5f, 0.0f };
            ground->Transform.LocalTransform.Scale = { 8.0f, 1.0f, 8.0f };
            ground->BoxCollider3D = BoxCollider3DComponent{};

            for (int index = 0; index < 10; ++index)
            {
                SceneEntity* cube = scene.FindEntity(scene.CreateEntity("Cube" + std::to_string(index)));
                cube->Transform.LocalTransform.Position = { 0.0f, 1.0f + static_cast<float>(index) * 1.05f, 0.0f };
                cube->RigidBody3D = RigidBody3DComponent{};
                cube->BoxCollider3D = BoxCollider3DComponent{};
            }

            Simulate(scene, 240, 1.0 / 60.0);

            bool success = true;
            for (const SceneEntity& entity : scene.GetEntities())
            {
                if (entity.RigidBody3D)
                {
                    success &= entity.Transform.LocalTransform.Position.Y >= 0.45f;
                }
            }

            return ReportTest(success, "3D dynamic box stack remains above ground") ? 0 : 2;
        }

        int RunPhysics3DSphereTest()
        {
            Scene scene = CreatePhysics3DScene(true);
            Simulate(scene, 180, 1.0 / 60.0);
            const SceneEntity* sphere = scene.FindEntityByName("Sphere");
            return ReportTest(sphere && sphere->Transform.LocalTransform.Position.Y >= 0.45f, "3D dynamic sphere collides with static ground") ? 0 : 2;
        }

        int RunPhysics3DTriggerTest()
        {
            Scene scene("physics-3d-trigger");
            SceneEntity* trigger = scene.FindEntity(scene.CreateEntity("Trigger"));
            trigger->Transform.LocalTransform.Position = { 0.0f, 1.0f, 0.0f };
            trigger->BoxCollider3D = BoxCollider3DComponent{};
            trigger->BoxCollider3D->Size = { 3.0f, 1.0f, 3.0f };
            trigger->BoxCollider3D->IsTrigger = true;

            SceneEntity* cube = scene.FindEntity(scene.CreateEntity("Cube"));
            cube->Transform.LocalTransform.Position = { 0.0f, 3.0f, 0.0f };
            cube->RigidBody3D = RigidBody3DComponent{};
            cube->BoxCollider3D = BoxCollider3DComponent{};

            bool entered = false;
            bool exited = false;

            for (int step = 0; step < 180; ++step)
            {
                scene.Update(1.0 / 60.0);
                for (const CollisionEvent3D& event : scene.GetTriggerEvents3D())
                {
                    entered |= event.Type == PhysicsEventType::Enter;
                    exited |= event.Type == PhysicsEventType::Exit;
                }
            }

            return ReportTest(entered && exited, "3D trigger emits enter and exit") ? 0 : 2;
        }

        int RunPhysics3DRaycastTest()
        {
            Scene scene("physics-3d-raycast");
            const EntityId targetId = scene.CreateEntity("Target");
            SceneEntity* target = scene.FindEntity(targetId);
            target->Transform.LocalTransform.Position = { 2.0f, 0.0f, 0.0f };
            target->BoxCollider3D = BoxCollider3DComponent{};
            scene.Update(0.0);

            const RaycastHit3D hit =
                scene.Physics3D().Raycast({ 2.0f, 5.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 10.0f);

            const bool success =
                hit.Hit &&
                hit.Entity == targetId &&
                std::fabs(hit.Distance - 4.5f) < 0.05f;

            return ReportTest(success, "3D raycast returns neutral EntityId and distance") ? 0 : 2;
        }

        int RunPhysics2DTest()
        {
            Scene scene = CreatePhysics2DScene();
            Simulate(scene, 180, 1.0 / 60.0);
            const SceneEntity* box = scene.FindEntityByName("Box");
            return ReportTest(box && box->Transform.LocalTransform.Position.Y >= 0.45f, "2D dynamic box rests on static ground") ? 0 : 2;
        }

        int RunPhysics2DCircleTest()
        {
            Scene scene = CreatePhysics2DScene(true);
            Simulate(scene, 180, 1.0 / 60.0);
            const SceneEntity* circle = scene.FindEntityByName("Circle");
            return ReportTest(circle && circle->Transform.LocalTransform.Position.Y >= 0.45f, "2D dynamic circle collides with static ground") ? 0 : 2;
        }

        int RunPhysics2DTriggerTest()
        {
            Scene scene("physics-2d-trigger");
            SceneEntity* trigger = scene.FindEntity(scene.CreateEntity("Trigger"));
            trigger->Transform.LocalTransform.Position = { 0.0f, 1.0f, 0.0f };
            trigger->BoxCollider2D = BoxCollider2DComponent{};
            trigger->BoxCollider2D->Size = { 3.0f, 1.0f };
            trigger->BoxCollider2D->IsTrigger = true;

            SceneEntity* box = scene.FindEntity(scene.CreateEntity("Box"));
            box->Transform.LocalTransform.Position = { 0.0f, 3.0f, 0.0f };
            box->RigidBody2D = RigidBody2DComponent{};
            box->BoxCollider2D = BoxCollider2DComponent{};

            bool entered = false;
            bool exited = false;

            for (int step = 0; step < 180; ++step)
            {
                scene.Update(1.0 / 60.0);
                for (const CollisionEvent2D& event : scene.GetTriggerEvents2D())
                {
                    entered |= event.Type == PhysicsEventType::Enter;
                    exited |= event.Type == PhysicsEventType::Exit;
                }
            }

            return ReportTest(entered && exited, "2D trigger emits enter and exit") ? 0 : 2;
        }

        int RunPhysics2DRaycastTest()
        {
            Scene scene("physics-2d-raycast");
            const EntityId targetId = scene.CreateEntity("Target");
            SceneEntity* target = scene.FindEntity(targetId);
            target->Transform.LocalTransform.Position = { 2.0f, 0.0f, 0.0f };
            target->BoxCollider2D = BoxCollider2DComponent{};
            scene.Update(0.0);

            const RaycastHit2D hit =
                scene.Physics2D().Raycast({ 2.0f, 5.0f }, { 0.0f, -1.0f }, 10.0f);

            const bool success =
                hit.Hit &&
                hit.Entity == targetId &&
                std::fabs(hit.Distance - 4.5f) < 0.05f;

            return ReportTest(success, "2D raycast returns neutral EntityId and distance") ? 0 : 2;
        }

        int RunPhysicsSceneSerializationTest()
        {
            Scene scene("physics-serialization");
            SceneEntity* entity3D = scene.FindEntity(scene.CreateEntityWithId(101, "Body3D"));
            entity3D->RigidBody3D = RigidBody3DComponent{};
            entity3D->RigidBody3D->Type = BodyType::Dynamic;
            entity3D->BoxCollider3D = BoxCollider3DComponent{};
            entity3D->BoxCollider3D->Size = { 2.0f, 3.0f, 4.0f };

            SceneEntity* entity2D = scene.FindEntity(scene.CreateEntityWithId(202, "Body2D"));
            entity2D->RigidBody2D = RigidBody2DComponent{};
            entity2D->RigidBody2D->Type = BodyType::Kinematic;
            entity2D->CircleCollider2D = CircleCollider2DComponent{};
            entity2D->CircleCollider2D->Radius = 0.75f;

            const std::filesystem::path scenePath =
                std::filesystem::temp_directory_path() /
                ("jevaing-physics-serialization-" + std::to_string(
                    std::chrono::steady_clock::now().time_since_epoch().count()) + ".scene");
            std::string error;

            if (!scene.Save(scenePath.string(), error))
            {
                Logger::Error(error);
                return 2;
            }

            Scene loaded;

            if (!Scene::LoadFromFile(scenePath.string(), ".", loaded, error))
            {
                Logger::Error(error);
                return 2;
            }

            std::error_code removeError;
            std::filesystem::remove(scenePath, removeError);

            const SceneEntity* loaded3D = loaded.FindEntity(101);
            const SceneEntity* loaded2D = loaded.FindEntity(202);
            const bool success =
                loaded3D &&
                loaded3D->RigidBody3D &&
                loaded3D->RigidBody3D->Type == BodyType::Dynamic &&
                loaded3D->BoxCollider3D &&
                std::fabs(loaded3D->BoxCollider3D->Size.Z - 4.0f) < 0.001f &&
                loaded2D &&
                loaded2D->RigidBody2D &&
                loaded2D->RigidBody2D->Type == BodyType::Kinematic &&
                loaded2D->CircleCollider2D &&
                std::fabs(loaded2D->CircleCollider2D->Radius - 0.75f) < 0.001f;

            return ReportTest(success, "Physics components survive Scene save/load") ? 0 : 2;
        }

        int RunPhysicsDestroyTest()
        {
            Scene scene = CreatePhysics3DScene();
            scene.Update(0.0);
            const SceneEntity* cube = scene.FindEntityByName("Cube");
            const EntityId cubeId = cube ? cube->Id : InvalidEntityId;
            const bool created = scene.Physics3D().HasBody(cubeId);
            scene.DestroyEntity(cubeId);
            scene.Update(0.0);
            const bool destroyed = !scene.Physics3D().HasBody(cubeId);

            return ReportTest(created && destroyed, "DestroyEntity removes physics body") ? 0 : 2;
        }

        int RunPhysicsHierarchyTest()
        {
            Scene scene("physics-hierarchy");
            const EntityId parentId = scene.CreateEntity("Parent");
            const EntityId childId = scene.CreateEntity("Child");
            SceneEntity* child = scene.FindEntity(childId);
            child->RigidBody3D = RigidBody3DComponent{};
            child->BoxCollider3D = BoxCollider3DComponent{};
            std::string error;
            scene.SetParent(childId, parentId, &error);
            scene.Update(0.0);

            return ReportTest(!scene.Physics3D().HasBody(childId), "Dynamic physics body with parent is rejected") ? 0 : 2;
        }

        int RunBuildTargetInfo()
        {
            for (const BuildTargetInfo& target : GetBuildTargetInfo())
            {
                const bool xboxTarget =
                    target.Target == BuildTarget::XboxDevModeUwpX64 ||
                    target.Target == BuildTarget::XboxOneGdkX64 ||
                    target.Target == BuildTarget::XboxSeriesGdkX64;
                Logger::Info(
                    target.DisplayName +
                    ": " +
                    (target.Available ? "available" : "unavailable") +
                    (target.Experimental ? " [Experimental]" : "") +
                    (xboxTarget ? " [Hardware pending]" : "") +
                    " - " +
                    target.Reason
                );
            }

            return 0;
        }

        int RunGamepadTest()
        {
            InputState::BeginFrame();

            for (int index = 0; index < 4; ++index)
            {
                const GamepadState state = Input::GetGamepadState(index);
                Logger::Info(
                    "Gamepad " +
                    std::to_string(index) +
                    ": " +
                    (state.Connected ? "connected" : "disconnected") +
                    " LS(" +
                    std::to_string(state.LeftStickX) +
                    ", " +
                    std::to_string(state.LeftStickY) +
                    ") RS(" +
                    std::to_string(state.RightStickX) +
                    ", " +
                    std::to_string(state.RightStickY) +
                    ") LT=" +
                    std::to_string(state.LeftTrigger) +
                    " RT=" +
                    std::to_string(state.RightTrigger)
                );
            }

            return ReportTest(true, "Gamepad API queried without exposing platform handles") ? 0 : 2;
        }

        int RunProjectTemplateTest()
        {
            const std::filesystem::path tempRoot =
                std::filesystem::temp_directory_path() / "jevaing-project-template-test";
            std::filesystem::remove_all(tempRoot);
            std::filesystem::create_directories(tempRoot);

            std::string projectFile;
            std::string error;
            const bool created =
                CreateProjectFromTemplate("TemplateGame", tempRoot.string(), projectFile, error);
            const std::filesystem::path projectDir = tempRoot / "TemplateGame";

            bool success = true;
            success &= ReportTest(created, "Project template creates files");
            success &= ReportTest(std::filesystem::exists(projectDir / "jevaing.project"), "Template has jevaing.project");
            success &= ReportTest(std::filesystem::exists(projectDir / "Assets" / "Models"), "Template has Assets/Models");
            success &= ReportTest(std::filesystem::exists(projectDir / "Assets" / "Textures"), "Template has Assets/Textures");
            success &= ReportTest(std::filesystem::exists(projectDir / "Scenes" / "main.scene"), "Template has Scenes/main.scene");
            success &= ReportTest(std::filesystem::exists(projectDir / "Source" / "Game.cpp"), "Template has Source/Game.cpp");
            success &= ReportTest(std::filesystem::exists(projectDir / "CMakeLists.txt"), "Template has CMakeLists.txt");

            success &= ReportTest(
                CheckScript(projectDir.string(), "Source/PlayerController.cpp") == ScriptStatus::Ok,
                "Template PlayerController.cpp is a registered Behaviour");

            ProjectConfig config;
            success &= ReportTest(Project::Load(projectFile, config, error), "Template project loads");

            Scene templateScene;
            const bool sceneLoaded = templateScene.Load((projectDir / "Scenes" / "main.scene").string(),
                (projectDir / "Assets").string(), error);
            const SceneEntity* templatePlayer = sceneLoaded ? templateScene.FindEntityByName("Player") : nullptr;
            success &= ReportTest(templatePlayer && templatePlayer->Tag == "Player" &&
                templatePlayer->Scripts == std::vector<std::string>{ "Source/PlayerController.cpp" },
                "Template scene attaches PlayerController to Player");

            std::filesystem::remove_all(tempRoot);
            return success ? 0 : 2;
        }

        int RunEditorSceneRoundTripTest()
        {
            std::string error;
            const bool passed = EditorSceneRoundTripTest(error);
            return ReportTest(
                passed,
                error.empty() ? "Editor Scene roundtrip preserves edits" : error
            ) ? 0 : 2;
        }

        int RunPlayModeRestoreTest()
        {
            std::string error;
            const bool passed = PlayModeRestoreTest(error);
            return ReportTest(
                passed,
                error.empty() ? "Play/Stop restores edit scene snapshot" : error
            ) ? 0 : 2;
        }

        int RunComponentValidationTest()
        {
            std::string error;
            const bool passed = ComponentValidationTest(error);
            return ReportTest(passed,
                passed ? "Inspector physics and script validation reports invalid setups" : error) ? 0 : 2;
        }

        // Real measurements for the editor's in-memory undo snapshot
        // mechanism (Scene::SaveToString / LoadFromString), the operation
        // UpdateUndoSystem performs once per actual edit. Not a simulation:
        // builds and times the real Scene with real components. No disk I/O
        // is involved at all in this path (unlike the old file-based
        // CloneScene, which this replaces).
        void BuildBenchmarkScene(Scene& scene, int entityCount)
        {
            for (int i = 0; i < entityCount; ++i)
            {
                const EntityId id = scene.CreateEntity("BenchEntity" + std::to_string(i));
                SceneEntity* entity = scene.FindEntity(id);
                entity->Transform.LocalTransform.Position = { static_cast<float>(i), 0.0f, 0.0f };
                // A realistic mix, not bare empty entities.
                if (i % 2 == 0)
                {
                    entity->MeshRenderer = MeshRendererComponent{};
                    entity->BoxCollider3D = BoxCollider3DComponent{};
                    entity->RigidBody3D = RigidBody3DComponent{};
                }
                else
                {
                    entity->SpriteRenderer2D = SpriteRenderer2DComponent{};
                    entity->BoxCollider2D = BoxCollider2DComponent{};
                }
            }
        }

#ifdef _WIN32
        std::size_t CurrentProcessWorkingSetBytes()
        {
            PROCESS_MEMORY_COUNTERS counters{};
            if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
                return counters.WorkingSetSize;
            return 0;
        }
#else
        std::size_t CurrentProcessWorkingSetBytes() { return 0; }
#endif

        int RunUndoSnapshotBenchmark()
        {
            Logger::Info("Undo snapshot benchmark (Scene::SaveToString / LoadFromString, in-memory, no disk I/O)");
            for (int entityCount : { 100, 1000, 10000 })
            {
                Scene scene(std::string("Bench") + std::to_string(entityCount));
                BuildBenchmarkScene(scene, entityCount);

                const std::size_t memoryBeforeSave = CurrentProcessWorkingSetBytes();
                const auto saveStart = std::chrono::steady_clock::now();
                const std::string snapshot = scene.SaveToString();
                const auto saveEnd = std::chrono::steady_clock::now();
                const std::size_t memoryAfterSave = CurrentProcessWorkingSetBytes();

                Scene restored{ "BenchRestored" };
                std::string error;
                const auto loadStart = std::chrono::steady_clock::now();
                const bool loaded = Scene::LoadFromString(snapshot, "", restored, error);
                const auto loadEnd = std::chrono::steady_clock::now();
                const std::size_t memoryAfterLoad = CurrentProcessWorkingSetBytes();

                if (!loaded || restored.GetEntities().size() != static_cast<std::size_t>(entityCount))
                {
                    Logger::Error("Benchmark restore failed for " + std::to_string(entityCount) +
                        " entities: " + error);
                    return 2;
                }

                const double saveMs = std::chrono::duration<double, std::milli>(saveEnd - saveStart).count();
                const double loadMs = std::chrono::duration<double, std::milli>(loadEnd - loadStart).count();
                const double snapshotKiB = static_cast<double>(snapshot.size()) / 1024.0;

                Logger::Info(std::to_string(entityCount) + " entities: save=" + std::to_string(saveMs) +
                    " ms, load=" + std::to_string(loadMs) + " ms, snapshot=" + std::to_string(snapshotKiB) +
                    " KiB, working set before/after save/after load (MiB)=" +
                    std::to_string(memoryBeforeSave / (1024.0 * 1024.0)) + "/" +
                    std::to_string(memoryAfterSave / (1024.0 * 1024.0)) + "/" +
                    std::to_string(memoryAfterLoad / (1024.0 * 1024.0)) +
                    ", disk operations=0");
            }
            Logger::Info("[PASS] Undo snapshot benchmark completed");
            return 0;
        }

#ifdef _WIN32
        // Real resource-leak and resize-robustness check for the offscreen
        // renderer the editor's Scene/Game panels use: creates its own
        // device (no window needed), resizes an offscreen D3D11Renderer
        // many times including the "panel minimized" (0-sized) case the
        // Scene/Game panels hit in practice, renders a frame at each valid
        // size, then destroys it and confirms the device/context's own
        // reference count returned to exactly what it was before (the
        // renderer must AddRef what it borrows and Release the same amount,
        // never more or less).
        int RunOffscreenResizeTest()
        {
            ID3D11Device* device = nullptr;
            ID3D11DeviceContext* context = nullptr;
            D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
            const HRESULT created = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                nullptr, 0, D3D11_SDK_VERSION, &device, &featureLevel, &context);
            if (FAILED(created) || !device || !context)
            {
                Logger::Error("Offscreen resize test: could not create a D3D11 device (no GPU/driver available).");
                return 2;
            }

            // IUnknown refcount trick: AddRef returns the count AFTER
            // incrementing, so subtract 1 to get the count before this call.
            auto refCount = [](IUnknown* object) -> ULONG
            {
                const ULONG count = object->AddRef();
                object->Release();
                return count - 1;
            };
            const ULONG deviceRefBefore = refCount(device);
            const ULONG contextRefBefore = refCount(context);

            bool ok = true;
            {
                Internal::D3D11Renderer renderer(Internal::RendererConfig{});
                if (!renderer.InitializeOffscreen(device, context, 320, 180))
                {
                    Logger::Error("Offscreen resize test: InitializeOffscreen failed.");
                    ok = false;
                }

                // A spread of sizes including tiny, large, identical-to-current
                // (no-op resize) and the 0-sized "panel minimized" case real
                // Scene/Game panels report via ImGui::GetContentRegionAvail().
                const int sizes[][2] = {
                    { 320, 180 }, { 1920, 1080 }, { 1, 1 }, { 0, 0 }, { -5, 100 },
                    { 3840, 2160 }, { 64, 64 }, { 800, 600 }, { 800, 600 }, { 256, 1440 }
                };
                for (const auto& size : sizes)
                {
                    if (!renderer.ResizeOffscreen(size[0], size[1]))
                    {
                        // Only a hard failure for valid positive sizes; 0 or
                        // negative sizes are expected to be harmlessly
                        // rejected (ResizeOffscreen returns true and keeps
                        // the previous target, matching how a panel that
                        // temporarily reports a 0-sized rect should behave).
                        if (size[0] > 0 && size[1] > 0)
                        {
                            Logger::Error("Offscreen resize test: resize to " + std::to_string(size[0]) +
                                "x" + std::to_string(size[1]) + " failed.");
                            ok = false;
                        }
                        continue;
                    }
                    if (size[0] > 0 && size[1] > 0)
                    {
                        renderer.BeginFrame();
                        renderer.EndFrame();
                        if (!renderer.GetColorTextureView())
                        {
                            Logger::Error("Offscreen resize test: no colour texture view after a valid resize.");
                            ok = false;
                        }
                    }
                }
            } // renderer destroyed here; must release its borrowed references.

            const ULONG deviceRefAfter = refCount(device);
            const ULONG contextRefAfter = refCount(context);
            if (deviceRefAfter != deviceRefBefore || contextRefAfter != contextRefBefore)
            {
                Logger::Error("Offscreen resize test: device/context refcount leaked (device " +
                    std::to_string(deviceRefBefore) + " -> " + std::to_string(deviceRefAfter) + ", context " +
                    std::to_string(contextRefBefore) + " -> " + std::to_string(contextRefAfter) + ").");
                ok = false;
            }

            context->Release();
            device->Release();

            if (ok) Logger::Info("[PASS] Offscreen renderer survives repeated/edge-case resizes with no leaked COM references");
            return ok ? 0 : 2;
        }

        // Regression test for the performance panel's draw-call counter
        // (0.0.15): confirms BeginFrame resets it to 0 and each 2D/3D draw
        // call increments it by exactly one, so the Performance panel's
        // number reflects real GPU draw calls, not an approximation.
        int RunDrawCallCountTest()
        {
            ID3D11Device* device = nullptr;
            ID3D11DeviceContext* context = nullptr;
            D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
            const HRESULT created = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                nullptr, 0, D3D11_SDK_VERSION, &device, &featureLevel, &context);
            if (FAILED(created) || !device || !context)
            {
                Logger::Error("Draw call count test: could not create a D3D11 device (no GPU/driver available).");
                return 2;
            }

            bool ok = true;
            Internal::D3D11Renderer renderer(Internal::RendererConfig{});
            if (!renderer.InitializeOffscreen(device, context, 320, 180))
            {
                Logger::Error("Draw call count test: InitializeOffscreen failed.");
                ok = false;
            }

            renderer.BeginFrame();
            if (renderer.GetFrameDrawCallCount() != 0)
            {
                Logger::Error("Draw call count test: counter was not 0 right after BeginFrame.");
                ok = false;
            }

            // 5 untextured quads in a row must batch into ONE real draw
            // call (contiguous vertices, same "no texture" state) rather
            // than one draw per quad: this is the actual 2D batching
            // optimization, not just a counter increment.
            for (int i = 0; i < 5; ++i)
                renderer.DrawQuad({ 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.EndFrame();
            if (renderer.GetFrameDrawCallCount() != 1)
            {
                Logger::Error("Draw call count test: expected 5 same-texture DrawQuad calls to batch into "
                    "1 draw call, got " + std::to_string(renderer.GetFrameDrawCallCount()) + ".");
                ok = false;
            }

            // A fresh frame must reset the counter, not accumulate across frames.
            renderer.BeginFrame();
            renderer.DrawQuad({ 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.EndFrame();
            if (renderer.GetFrameDrawCallCount() != 1)
            {
                Logger::Error("Draw call count test: counter leaked across frames instead of resetting.");
                ok = false;
            }

            // Different textures (or a texture vs. no texture) must NOT be
            // merged into the same draw call, only runs that share one.
            auto makeTexture = [](std::uint8_t r)
            {
                auto texture = std::make_shared<Texture2D>();
                texture->Width = 1;
                texture->Height = 1;
                texture->Channels = 4;
                texture->Format = PixelFormat::Rgba8;
                texture->Pixels = { r, r, r, 255 };
                return texture;
            };
            const std::shared_ptr<const Texture2D> textureA = makeTexture(10);
            const std::shared_ptr<const Texture2D> textureB = makeTexture(200);
            renderer.BeginFrame();
            renderer.DrawQuad({ 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawQuad({ 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawSprite(textureA, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawSprite(textureA, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawSprite(textureA, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawSprite(textureB, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawSprite(textureB, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.DrawQuad({ 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f });
            renderer.EndFrame();
            if (renderer.GetFrameDrawCallCount() != 4)
            {
                Logger::Error("Draw call count test: expected 4 draw calls (no-texture / textureA / "
                    "textureB / no-texture runs), got " + std::to_string(renderer.GetFrameDrawCallCount()) + ".");
                ok = false;
            }

            context->Release();
            device->Release();

            if (ok) Logger::Info("[PASS] Draw-call counter resets every frame and counts exactly one per draw");
            return ok ? 0 : 2;
        }

        // Real TrueType font rendering test (0.0.15): loads an actual .ttf,
        // confirms its rasterized atlas really contains glyph coverage (not
        // a blank texture), confirms measurement is sane, and confirms the
        // real D3D11 pipeline accepts and draws it without error. Uses a
        // Windows system font since this whole test is Windows/D3D11-only
        // anyway (same precedent as the other D3D11 tests in this file).
        int RunFontRenderTest()
        {
            std::string fontError;
            const std::shared_ptr<const Font> font =
                Assets::LoadFont("C:\\Windows\\Fonts\\arial.ttf", 48.0f, &fontError);
            if (!font || font->Empty())
            {
                Logger::Error("Font render test: could not load a test font (" + fontError + ").");
                return 2;
            }

            bool ok = true;
            const auto glyphA = font->Glyphs.find(U'A');
            if (glyphA == font->Glyphs.end() || glyphA->second.Width <= 0.0f ||
                glyphA->second.Height <= 0.0f || glyphA->second.AdvanceX <= 0.0f)
            {
                Logger::Error("Font render test: glyph 'A' is missing or has no size/advance.");
                ok = false;
            }

            // The atlas must actually contain rasterized coverage (alpha),
            // not just a correctly-shaped but blank texture.
            bool anyCoverage = false;
            for (std::size_t i = 3; i < font->Atlas->Pixels.size(); i += 4)
                if (font->Atlas->Pixels[i] != 0) { anyCoverage = true; break; }
            if (!anyCoverage)
            {
                Logger::Error("Font render test: the font atlas has no rasterized glyph coverage at all.");
                ok = false;
            }

            if (!(MeasureText2D("AA", 1.0f, font.get()) > MeasureText2D("A", 1.0f, font.get()) &&
                MeasureText2D("A", 1.0f, font.get()) > 0.0f))
            {
                Logger::Error("Font render test: MeasureText2D with a real font did not behave sensibly.");
                ok = false;
            }

            // UIText's FontPath end to end: AttachEntityAssets must
            // resolve it the same way it resolves sprite/image textures,
            // and it must survive a save/load round-trip through the
            // .scene text format. Uses the system fonts folder as the
            // asset root directly, needing no test fixture file.
            {
                Scene uiScene("font-ui-test");
                uiScene.SetAssetRoot("C:\\Windows\\Fonts");
                SceneEntity* entity = uiScene.FindEntity(uiScene.CreateEntity("Label"));
                entity->RectTransform = RectTransformComponent{};
                entity->UIText = UITextComponent{};
                entity->UIText->Text = "Hola";
                entity->UIText->FontPath = "arial.ttf";
                std::string attachError;
                uiScene.RefreshAssets(entity->Id, &attachError);
                if (!entity->UIText->FontAsset || entity->UIText->FontAsset->Empty())
                {
                    Logger::Error("Font render test: UIText.FontPath did not resolve to a loaded Font (" +
                        attachError + ").");
                    ok = false;
                }

                const std::filesystem::path sceneFile =
                    std::filesystem::temp_directory_path() / "jevaing-font-ui-test.scene";
                std::string saveError;
                if (!uiScene.Save(sceneFile.string(), saveError))
                {
                    Logger::Error("Font render test: could not save the UIText font scene (" + saveError + ").");
                    ok = false;
                }
                Scene reloaded;
                std::string loadError;
                const bool loaded = reloaded.Load(sceneFile.string(), "C:\\Windows\\Fonts", loadError);
                std::error_code removeError;
                std::filesystem::remove(sceneFile, removeError);
                std::filesystem::remove(
                    std::filesystem::path(sceneFile.string() + ".bak"), removeError);
                if (!loaded)
                {
                    Logger::Error("Font render test: could not reload the UIText font scene (" + loadError + ").");
                    ok = false;
                }
                else
                {
                    const SceneEntity& back = reloaded.GetEntities().front();
                    if (!back.UIText || back.UIText->FontPath != "arial.ttf" ||
                        !back.UIText->FontAsset || back.UIText->FontAsset->Empty())
                    {
                        Logger::Error("Font render test: UIText.FontPath/FontAsset did not "
                            "survive a save/load round-trip.");
                        ok = false;
                    }
                }
            }

            ID3D11Device* device = nullptr;
            ID3D11DeviceContext* context = nullptr;
            D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
            const HRESULT created = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                nullptr, 0, D3D11_SDK_VERSION, &device, &featureLevel, &context);
            if (FAILED(created) || !device || !context)
            {
                Logger::Error("Font render test: could not create a D3D11 device (no GPU/driver available).");
                return 2;
            }
            {
                Internal::D3D11Renderer renderer(Internal::RendererConfig{});
                if (!renderer.InitializeOffscreen(device, context, 320, 180))
                {
                    Logger::Error("Font render test: InitializeOffscreen failed.");
                    ok = false;
                }
                renderer.BeginFrame();
                renderer.DrawText2D("Jevaing \xc3\x91", { 0.0f, 0.0f }, 0.3f, Color::White(), font.get());
                renderer.EndFrame();
                if (renderer.GetFrameDrawCallCount() == 0)
                {
                    Logger::Error("Font render test: DrawText2D with a real font issued no draw calls.");
                    ok = false;
                }
            }
            context->Release();
            device->Release();

            if (ok) Logger::Info("[PASS] Real TrueType font loads, rasterizes real glyph coverage and renders");
            return ok ? 0 : 2;
        }
#else
        int RunOffscreenResizeTest()
        {
            Logger::Error("Offscreen resize test requires Windows/DirectX 11.");
            return 2;
        }

        int RunFontRenderTest()
        {
            Logger::Error("Font render test requires Windows/DirectX 11.");
            return 2;
        }

        int RunDrawCallCountTest()
        {
            Logger::Error("Draw call count test requires Windows/DirectX 11.");
            return 2;
        }
#endif

        int RunIconToolTest()
        {
            std::string error;
            const bool passed = Internal::IconToolRoundTripTest(error);
            return ReportTest(passed, passed ? "Icon converter produces a valid multi-size .ico" : error) ? 0 : 2;
        }

        int RunIconBuildTest()
        {
            const std::filesystem::path tempRoot =
                std::filesystem::temp_directory_path() /
                ("jevaing-icon-build-test-" + std::to_string(
                    std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directories(tempRoot);

            std::string projectFile, error;
            if (!CreateProjectFromTemplate("IconGame", tempRoot.string(), projectFile, error))
                return ReportTest(false, error) ? 0 : 2;

            ProjectConfig project;
            if (!Project::Load(projectFile, project, error))
                return ReportTest(false, error) ? 0 : 2;

            const std::filesystem::path root(project.ProjectDirectory);
            const std::filesystem::path sourceImage = root / "icon_source.bmp";
            {
                // A tiny uncompressed 32bpp BMP; stb_image decodes it directly.
#pragma pack(push, 1)
                struct { char Magic[2] = {'B','M'}; uint32_t FileSize = 0; uint16_t R1 = 0, R2 = 0; uint32_t DataOffset = 54; } fileHeader;
                struct { uint32_t Size = 40; int32_t W = 4, H = 4; int16_t Planes = 1, Bpp = 32; uint32_t Comp = 0, ImgSize = 0, XPpm = 0, YPpm = 0, ClrUsed = 0, ClrImp = 0; } infoHeader;
#pragma pack(pop)
                std::vector<unsigned char> pixels(4 * 4 * 4, 200);
                fileHeader.FileSize = static_cast<uint32_t>(sizeof(fileHeader) + sizeof(infoHeader) + pixels.size());
                std::ofstream bmp(sourceImage, std::ios::binary | std::ios::trunc);
                bmp.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
                bmp.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
                bmp.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
            }

            const std::filesystem::path iconIco = root / "Assets" / "Icon" / "icon.ico";
            if (!Internal::ConvertImageToIco(sourceImage.string(), iconIco.string(), error))
                return ReportTest(false, error) ? 0 : 2;

            project.IconPath = "Assets/Icon/icon.ico";
            project.ProductName = "Icon Build Test Game";
            project.CompanyName = "Jevaing Tests";
            project.Version = "3.2.1";
            if (!Project::Save(projectFile, project, error))
                return ReportTest(false, error) ? 0 : 2;

            BuildSettings settings;
            settings.Target = BuildTarget::WindowsDesktopX64;
#ifdef NDEBUG
            settings.Configuration = BuildConfiguration::Release;
#else
            settings.Configuration = BuildConfiguration::Debug;
#endif
            settings.OutputDirectory = "Builds";
            settings.StartupScene = project.StartupScene;
            settings.ScenesInBuild.push_back(project.StartupScene);
            settings.TrustProjectBuildScripts = true;

            const BuildResult result = BuildWindowsDesktop(project, settings, false);
            if (!result.Success)
            {
                for (const std::string& line : result.ErrorLines) Logger::Error(line);
                std::error_code removeError;
                std::filesystem::remove_all(tempRoot, removeError);
                return ReportTest(false, result.Message) ? 0 : 2;
            }

#ifdef _WIN32
            HICON largeIcon = nullptr, smallIcon = nullptr;
            const std::wstring wideExePath(result.OutputPath.begin(), result.OutputPath.end());
            const UINT iconCount = ExtractIconExW(wideExePath.c_str(), -1, nullptr, nullptr, 0);
            const UINT extracted = ExtractIconExW(wideExePath.c_str(), 0, &largeIcon, &smallIcon, 1);
            if (largeIcon) DestroyIcon(largeIcon);
            if (smallIcon) DestroyIcon(smallIcon);
            const bool hasIcon = iconCount > 0 && extracted > 0;
#else
            const bool hasIcon = false;
#endif
            std::error_code removeError;
            std::filesystem::remove_all(tempRoot, removeError);

            return ReportTest(hasIcon,
                hasIcon ? "Exported game executable embeds the project's custom icon"
                        : "Exported executable has no embedded icon resource") ? 0 : 2;
        }

        int RunComponentRoundTripTest()
        {
            std::string error;
            const bool passed = ComponentRoundTripTest(error);
            return ReportTest(passed,
                passed ? "Every physics and UI component field survives Scene save/load" : error) ? 0 : 2;
        }

        int RunBuildCancelTest()
        {
            std::string error;
            const bool passed = CancellableProcessTest(error);
            return ReportTest(passed,
                passed ? "Build processes are hidden, captured and cancellable" : error) ? 0 : 2;
        }

        int RunWindowsBuildTest()
        {
            const std::filesystem::path tempRoot =
                std::filesystem::temp_directory_path() /
                ("jevaing-windows-build-test-" + std::to_string(
                    std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directories(tempRoot);

            std::string projectFile;
            std::string error;

            if (!CreateProjectFromTemplate("BuildGame", tempRoot.string(), projectFile, error))
            {
                return ReportTest(false, error) ? 0 : 2;
            }

            ProjectConfig project;
            if (!Project::Load(projectFile, project, error))
            {
                return ReportTest(false, error) ? 0 : 2;
            }

            // Sources outside Source/ and in subfolders must compile too. Rotator.cpp
            // calls Helper.c, so linking fails if either file is skipped.
            {
                const std::filesystem::path root(project.ProjectDirectory);
                std::filesystem::create_directories(root / "Source" / "Gameplay");
                std::filesystem::create_directories(root / "Assets" / "Scripts");
                std::ofstream(root / "Source" / "Gameplay" / "Helper.c") <<
                    "int JevaingHelperValue(void) { return 42; }\n";
                std::ofstream(root / "Assets" / "Scripts" / "Rotator.cpp") <<
                    "#include <Jevaing/Jevaing.h>\n"
                    "extern \"C\" int JevaingHelperValue(void);\n"
                    "namespace { void Update(Jevaing::Scene&, Jevaing::EntityId, double) {}\n"
                    "struct R { R() { if (JevaingHelperValue() == 42) "
                    "Jevaing::RegisterScript(\"Assets/Scripts/Rotator.cpp\", Update); } } r; }\n";
            }

            const std::string alternateScene = "Scenes/alternate.scene";
            Scene alternate("alternate");
            if (!alternate.Save((std::filesystem::path(project.ProjectDirectory) / alternateScene).string(), error))
                return ReportTest(false, error) ? 0 : 2;

            BuildSettings settings;
            settings.Target = BuildTarget::WindowsDesktopX64;
#ifdef NDEBUG
            settings.Configuration = BuildConfiguration::Release;
#else
            settings.Configuration = BuildConfiguration::Debug;
#endif
            settings.OutputDirectory = "Builds";
            settings.StartupScene = alternateScene;
            settings.ScenesInBuild.push_back(alternateScene);
            settings.TrustProjectBuildScripts = true;
            settings.SmokeTestExport = true;

            BuildProgress progress;
            const BuildResult result = BuildWindowsDesktop(project, settings, false, &progress);
            const std::vector<std::string> buildLines = progress.TakeLines();
            const bool compiledRotator = std::any_of(buildLines.begin(), buildLines.end(),
                [](const std::string& line) { return line.find("Rotator.cpp") != std::string::npos; });
            const std::filesystem::path exportRoot = std::filesystem::path(result.OutputPath).parent_path();
            bool exportHasTemporaryFiles = false;
            std::error_code walkError;
            if (result.Success)
                for (std::filesystem::recursive_directory_iterator it(exportRoot, walkError), end;
                    !walkError && it != end; it.increment(walkError))
                {
                    const std::string name = it->path().filename().string();
                    if (name == ".jevaing-build" || name == PlayBuildFolderName() ||
                        name.rfind(".jevaing-play-", 0) == 0 || name.find(".old-") != std::string::npos)
                        exportHasTemporaryFiles = true;
                }
            if (!result.Success)
                for (const std::string& line : result.ErrorLines) Logger::Error(line);
            ProjectConfig exported;
            const bool success =
                result.Success &&
                !result.OutputPath.empty() &&
                std::filesystem::exists(result.OutputPath) &&
                Project::Load((exportRoot / "jevaing.project").string(), exported, error) &&
                exported.StartupScene == alternateScene &&
                std::filesystem::exists(exportRoot / alternateScene) &&
                !std::filesystem::exists(exportRoot / project.StartupScene) &&
                compiledRotator && !exportHasTemporaryFiles &&
                std::filesystem::exists(exportRoot / "Assets");
            if (result.Success && !compiledRotator)
                error = "Assets/Scripts/Rotator.cpp was not compiled.";
            if (result.Success && exportHasTemporaryFiles)
                error = "Export contains build or Play temporary files.";

            std::error_code removeError;
            std::filesystem::remove_all(tempRoot, removeError);

            return ReportTest(
                success,
                success ? "Windows export ran and staged only the selected scene" :
                    (result.Success ? "Exported scene selection or metadata is incorrect: " + error : result.Message)
            ) ? 0 : 2;
        }

        int RunXboxBuildEnvironmentTest()
        {
            for (const BuildTargetInfo& target : GetBuildTargetInfo())
            {
                if (
                    target.Target == BuildTarget::XboxDevModeUwpX64 ||
                    target.Target == BuildTarget::XboxOneGdkX64 ||
                    target.Target == BuildTarget::XboxSeriesGdkX64
                )
                {
                    Logger::Info(
                        target.DisplayName +
                        ": " +
                        (target.Available ? "available" : "unavailable") +
                        " - " +
                        target.Reason
                    );
                }
            }

            return ReportTest(true, "Xbox target environment detection completed without requiring hardware") ? 0 : 2;
        }

        // Writes a script-field reflection manifest and exits immediately,
        // never creating a window: for each requested project-relative
        // script path, looks up its JEVAING_FIELD descriptors (only
        // resolvable inside a process that actually has that script
        // compiled in, i.e. this one) and a freshly constructed instance's
        // default values, and writes them as plain text lines. Called by
        // the editor against its own just-compiled, already-trusted Play
        // build, never executed by the editor process itself.
        int RunDumpScriptFields(const std::string& outputPath, const std::string& scriptPathsSemicolon)
        {
            std::vector<std::string> scriptPaths;
            std::size_t start = 0;
            while (start <= scriptPathsSemicolon.size())
            {
                const std::size_t separator = scriptPathsSemicolon.find(';', start);
                const std::string piece = scriptPathsSemicolon.substr(
                    start, separator == std::string::npos ? std::string::npos : separator - start);
                if (!piece.empty()) scriptPaths.push_back(piece);
                if (separator == std::string::npos) break;
                start = separator + 1;
            }

            std::ofstream out(outputPath, std::ios::binary);
            if (!out)
            {
                Logger::Error("Could not write script field manifest to " + outputPath);
                return 2;
            }

            for (const std::string& scriptPath : scriptPaths)
            {
                const std::vector<BehaviourFactory> factories = FindBehaviourFactories(scriptPath);
                const std::vector<ScriptFieldDescriptor> fields = FindBehaviourFields(scriptPath);
                if (factories.empty() || !factories.front() || fields.empty()) continue;
                const std::unique_ptr<Behaviour> instance = factories.front()();
                for (const ScriptFieldDescriptor& field : fields)
                {
                    const char* typeName = field.Type == ScriptFieldType::Float ? "float" :
                        field.Type == ScriptFieldType::Int ? "int" : "bool";
                    const std::string defaultValue = instance ? field.GetAsString(*instance) : std::string();
                    out << "field=" << scriptPath << "|" << field.Name << "|" << typeName << "|"
                        << defaultValue << "\n";
                }
            }
            Logger::Info("Wrote script field manifest: " + outputPath);
            return 0;
        }

        int RunSelfTests()
        {
            Logger::Info("Running Jevaing self-tests...");

            bool success = true;

            success &= ReportTest(
                Jevaing::GetVersion() != nullptr && std::string(Jevaing::GetVersion()).size() > 0,
                "Version string is available"
            );

            success &= ReportTest(
                Jevaing::GetCodename() != nullptr && std::string(Jevaing::GetCodename()).size() > 0,
                "Codename is available"
            );

            Timer timer;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            const double deltaTime = timer.Tick();

            success &= ReportTest(
                deltaTime > 0.0,
                "Timer produces a positive delta time"
            );

            const Vec3 cross = Cross(
                { 1.0f, 0.0f, 0.0f },
                { 0.0f, 1.0f, 0.0f }
            );
            success &= ReportTest(
                cross.Z == 1.0f,
                "Vec3 cross product follows the 3D basis"
            );

            Transform transform;
            transform.Position = { 1.0f, 2.0f, 3.0f };
            const Mat4 model = transform.ToMatrix();
            success &= ReportTest(
                model.M[3][0] == 1.0f &&
                model.M[3][1] == 2.0f &&
                model.M[3][2] == 3.0f,
                "Transform produces a 3D model matrix"
            );

            PerspectiveCamera camera;
            camera.AspectRatio = 16.0f / 9.0f;
            const Mat4 projection = camera.GetProjectionMatrix();
            success &= ReportTest(
                projection.M[0][0] > 0.0f &&
                projection.M[1][1] > 0.0f &&
                projection.M[2][3] == 1.0f,
                "PerspectiveCamera produces a perspective projection"
            );

            {
                // Real orthographic camera (Scene View's Ortho toggle,
                // 0.0.15): two points at the same X but different depth (Z)
                // must land at the exact same screen X (no foreshortening),
                // unlike a perspective camera where depth changes apparent
                // position. Looking down +Z with Y up, at the world origin.
                PerspectiveCamera orthoCamera;
                orthoCamera.Position = { 0.0f, 0.0f, -10.0f };
                orthoCamera.Target = { 0.0f, 0.0f, 0.0f };
                orthoCamera.Up = { 0.0f, 1.0f, 0.0f };
                orthoCamera.AspectRatio = 1.0f;
                orthoCamera.NearPlane = 0.1f;
                orthoCamera.FarPlane = 100.0f;
                orthoCamera.Orthographic = true;
                orthoCamera.OrthographicHeight = 10.0f;
                const Mat4 orthoViewProjection = orthoCamera.GetViewMatrix() * orthoCamera.GetProjectionMatrix();
                auto projectX = [&](float x, float z)
                {
                    return x * orthoViewProjection.M[0][0] + z * orthoViewProjection.M[2][0] +
                        orthoViewProjection.M[3][0];
                };
                const float nearX = projectX(2.0f, -5.0f);
                const float farX = projectX(2.0f, 5.0f);
                success &= ReportTest(
                    orthoViewProjection.M[2][3] == 0.0f &&
                    std::fabs(nearX - farX) < 0.0001f &&
                    std::fabs(nearX) > 0.01f,
                    "Orthographic camera has no perspective divide and does not foreshorten with depth"
                );
            }

            RendererBackend parsedBackend = RendererBackend::None;
            success &= ReportTest(
                RendererBackendFromString("directx", parsedBackend) &&
                parsedBackend == RendererBackend::DirectX,
                "Renderer parser recognizes DirectX"
            );

            success &= ReportTest(
                RendererBackendFromString("null", parsedBackend) &&
                parsedBackend == RendererBackend::None,
                "Renderer parser recognizes Null Renderer"
            );

            success &= ReportTest(
                Renderer::IsBackendAvailable(RendererBackend::None),
                "Null Renderer is available"
            );

            const RendererBackend defaultBackend = Renderer::GetDefaultBackend();
            success &= ReportTest(
                Renderer::IsBackendAvailable(defaultBackend),
                std::string("Default renderer is available: ") +
                RendererBackendToString(defaultBackend)
            );

            InputState::Reset();
            success &= ReportTest(
                !Jevaing::Input::IsKeyDown(Jevaing::Key::W),
                "Input starts in a released state"
            );
            InputState::BeginFrame();
            InputState::SetKeyState(Jevaing::Key::Enter, true);
            InputState::SetKeyState(Jevaing::Key::Enter, false);
            success &= ReportTest(Jevaing::Input::IsKeyPressed(Jevaing::Key::Enter) &&
                Jevaing::Input::IsKeyReleased(Jevaing::Key::Enter),
                "Short key press and release survive one input frame");
            InputState::BeginFrame();
            success &= ReportTest(!Jevaing::Input::IsKeyPressed(Jevaing::Key::Enter),
                "Key press edge clears on the next frame");
            InputState::Reset();

            Jevaing::GameConfig defaultConfig;
            success &= ReportTest(
                defaultConfig.Width > 0 && defaultConfig.Height > 0,
                "GameConfig has a valid default window size"
            );

            const std::filesystem::path safetyRoot = std::filesystem::temp_directory_path() /
                ("jevaing-safety-" + std::to_string(
                    std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directories(safetyRoot);
            ProjectConfig safeProject;
            safeProject.Name = "SafetyTest";
            safeProject.ProjectDirectory = safetyRoot.string();
            safeProject.StartupScene = "Scenes/main.scene";
            std::string pathError, resolved;
            success &= ReportTest(Project::Validate(safeProject, pathError),
                "Valid project paths are accepted");
            success &= ReportTest(!Project::ResolvePathChecked(safeProject, "../outside", resolved, pathError) &&
                !Project::ResolvePathChecked(safeProject, "C:/outside", resolved, pathError),
                "Project paths cannot escape the project directory");
#ifdef _WIN32
            BuildSettings untrustedBuild;
            success &= ReportTest(!BuildWindowsDesktop(safeProject, untrustedBuild, false).Success,
                "Build rejects untrusted project scripts");
            {
                std::ofstream cmakeFile(safetyRoot / "CMakeLists.txt");
                cmakeFile << "cmake_minimum_required(VERSION 3.20)\n";
            }
            std::filesystem::create_directories(safetyRoot / "Scenes");
            {
                std::ofstream sceneFile(safetyRoot / "Scenes" / "main.scene");
                sceneFile << "scene=safety\n";
            }
            BuildSettings escapingBuild;
            escapingBuild.TrustProjectBuildScripts = true;
            escapingBuild.OutputDirectory = "../outside";
            success &= ReportTest(BuildWindowsDesktop(safeProject, escapingBuild, false).Message.find(
                "Build output must be inside") != std::string::npos,
                "Build rejects an output directory outside the project");
#endif
            const auto safetyFile = safetyRoot / "jevaing.project";
            std::string saveError;
            const bool savedFirst = Project::Save(safetyFile.string(), safeProject, saveError);
            const bool savedSecond = savedFirst && Project::Save(safetyFile.string(), safeProject, saveError);
            success &= ReportTest(savedSecond && std::filesystem::exists(safetyFile.string() + ".bak"),
                "Project save creates a recoverable backup");
            if (savedSecond)
            {
                {
                    std::ofstream damaged(safetyFile, std::ios::trunc);
                    damaged << "invalid project data\n";
                }
                ProjectConfig recovered;
                success &= ReportTest(Project::Load(safetyFile.string(), recovered, saveError) &&
                    recovered.Name == safeProject.Name,
                    "Project loads backup when the main file is corrupt");
                std::filesystem::remove(safetyFile);
                success &= ReportTest(Project::Load(safetyFile.string(), recovered, saveError) &&
                    recovered.Name == safeProject.Name,
                    "Project loads backup after interrupted replacement");
            }
            std::filesystem::remove_all(safetyRoot);

            // Built-in text font: accented UTF-8 characters (Spanish) must
            // measure as one glyph each, not as their raw UTF-8 byte count,
            // and must not collapse to the same width as plain ASCII of a
            // different letter count.
            success &= ReportTest(
                MeasureText2D("ENANO", 1.0f) == MeasureText2D("ENA\xc3\x91O", 1.0f),
                "Accented UTF-8 letters (n with tilde) measure as a single glyph"
            );
            success &= ReportTest(
                MeasureText2D("A", 1.0f) < MeasureText2D("\xc3\x81\xc3\x89", 1.0f),
                "Two accented letters measure wider than one plain letter"
            );

            if (success)
            {
                Logger::Info("Self-tests completed successfully.");
                return 0;
            }

            Logger::Error("One or more self-tests failed.");
            return 2;
        }

        void PrintRendererInfo()
        {
            constexpr RendererBackend backends[] = {
                RendererBackend::None,
                RendererBackend::DirectX,
                RendererBackend::Vulkan,
                RendererBackend::Metal
            };

            Logger::Info("Renderer backend availability:");

            for (const RendererBackend backend : backends)
            {
                Logger::Info(
                    std::string("  ") +
                    RendererBackendToString(backend) +
                    ": " +
                    (Renderer::IsBackendAvailable(backend) ? "available" : "not available")
                );
            }

            Logger::Info(
                std::string("Default renderer: ") +
                RendererBackendToString(Renderer::GetDefaultBackend())
            );
        }
    }

    int Application::Run()
    {
        return Run(nullptr, nullptr, 0, nullptr);
    }

    int Application::Run(int argc, char** argv)
    {
        return Run(nullptr, nullptr, argc, argv);
    }

    int Application::Run(
        Game* game,
        const GameConfig* config,
        int argc,
        char** argv
    )
    {
        CommandLineOptions options;
        std::string commandLineError;

        if (!ParseCommandLine(argc, argv, options, commandLineError))
        {
            Logger::Error(commandLineError);
            Logger::Info("Use --help to see available options.");
            return 2;
        }

        if (options.ShowHelp)
        {
            PrintCommandLineHelp();
            return 0;
        }

        if (options.ShowVersion)
        {
            std::cout
                << "Jevaing "
                << Jevaing::GetVersion()
                << " - "
                << Jevaing::GetCodename()
                << std::endl;
            return 0;
        }

        if (options.SelfTest)
        {
            return RunSelfTests();
        }

        if (options.DumpScriptFields)
        {
            return RunDumpScriptFields(options.DumpScriptFieldsOutputPath, options.DumpScriptFieldsPaths);
        }

        if (options.AssetInfo)
        {
            return RunAssetInfo(options.AssetInfoPath);
        }

        if (options.AssetCacheTest)
        {
            return RunAssetCacheTest();
        }

        if (options.AssetErrorTest)
        {
            return RunAssetErrorTest();
        }

        if (options.ProjectTest)
        {
            return RunProjectTest(options.ProjectTestPath);
        }

        if (options.PhysicsInfo)
        {
            return RunPhysicsInfo();
        }

        if (options.PhysicsFixedStepTest)
        {
            return RunPhysicsFixedStepTest();
        }

        if (options.Physics3DTest)
        {
            return RunPhysics3DTest();
        }

        if (options.Physics3DStackTest)
        {
            return RunPhysics3DStackTest();
        }

        if (options.Physics3DSphereTest)
        {
            return RunPhysics3DSphereTest();
        }

        if (options.Physics3DTriggerTest)
        {
            return RunPhysics3DTriggerTest();
        }

        if (options.Physics3DRaycastTest)
        {
            return RunPhysics3DRaycastTest();
        }

        if (options.Physics2DTest)
        {
            return RunPhysics2DTest();
        }

        if (options.Physics2DCircleTest)
        {
            return RunPhysics2DCircleTest();
        }

        if (options.Physics2DTriggerTest)
        {
            return RunPhysics2DTriggerTest();
        }

        if (options.Physics2DRaycastTest)
        {
            return RunPhysics2DRaycastTest();
        }

        if (options.PhysicsSceneSerializationTest)
        {
            return RunPhysicsSceneSerializationTest();
        }

        if (options.PhysicsDestroyTest)
        {
            return RunPhysicsDestroyTest();
        }

        if (options.PhysicsHierarchyTest)
        {
            return RunPhysicsHierarchyTest();
        }

        if (options.BuildTargetInfo)
        {
            return RunBuildTargetInfo();
        }

        if (options.GamepadTest)
        {
            return RunGamepadTest();
        }

        if (options.ProjectTemplateTest)
        {
            return RunProjectTemplateTest();
        }

        if (options.EditorSceneRoundTripTest)
        {
            return RunEditorSceneRoundTripTest();
        }

        if (options.PlayModeRestoreTest)
        {
            return RunPlayModeRestoreTest();
        }

        if (options.ComponentValidationTest)
        {
            return RunComponentValidationTest();
        }

        if (options.IconToolTest)
        {
            return RunIconToolTest();
        }

        if (options.IconBuildTest)
        {
            return RunIconBuildTest();
        }

        if (options.UndoSnapshotBenchmark)
        {
            return RunUndoSnapshotBenchmark();
        }

        if (options.OffscreenResizeTest)
        {
            return RunOffscreenResizeTest();
        }

        if (options.DrawCallCountTest)
        {
            return RunDrawCallCountTest();
        }

        if (options.FontRenderTest)
        {
            return RunFontRenderTest();
        }

        if (options.ComponentRoundTripTest)
        {
            return RunComponentRoundTripTest();
        }

        if (options.GameplayApiTest)
        {
            std::string error;
            const bool passed = GameplayApiTest(error);
            return ReportTest(passed, passed
                ? "Unity-style gameplay API: Behaviour lifecycle, Instantiate, prefabs, PlayerPrefs, audio"
                : error) ? 0 : 2;
        }

        if (options.BuildCancelTest)
        {
            return RunBuildCancelTest();
        }

        if (options.WindowsBuildTest)
        {
            return RunWindowsBuildTest();
        }

        if (options.XboxBuildEnvironmentTest)
        {
            return RunXboxBuildEnvironmentTest();
        }

        if (options.HierarchyTest)
        {
            return RunHierarchyTest();
        }

        if (options.SceneSerializationTest)
        {
            return RunSceneSerializationTest();
        }

        if (options.ShowRendererInfo)
        {
            PrintRendererInfo();
            return 0;
        }

        const int graphicsTestCount =
            (options.GraphicsTest ? 1 : 0) +
            (options.PenguinGraphicsTest ? 1 : 0) +
            (options.GraphicsTest3D ? 1 : 0) +
            (options.PenguinTest3D ? 1 : 0) +
            (options.Gummy3DTest ? 1 : 0) +
            (options.ModelTest ? 1 : 0) +
            (options.TextureTest ? 1 : 0) +
            (options.MaterialTest ? 1 : 0) +
            (options.LightingTest ? 1 : 0) +
            (options.MultiModelTest ? 1 : 0) +
            (options.Mixed2D3DTest ? 1 : 0) +
            (options.SceneTest ? 1 : 0) +
            (options.MouseTest ? 1 : 0) +
            (options.SpriteTest ? 1 : 0) +
            (options.GpuMeshTest ? 1 : 0);

        if (graphicsTestCount > 1)
        {
            Logger::Error("Only one graphics test can be selected at a time.");
            return 2;
        }

        const bool graphicsTestRequested =
            options.GraphicsTest ||
            options.PenguinGraphicsTest ||
            options.GraphicsTest3D ||
            options.PenguinTest3D ||
            options.Gummy3DTest ||
            options.ModelTest ||
            options.TextureTest ||
            options.MaterialTest ||
            options.LightingTest ||
            options.MultiModelTest ||
            options.Mixed2D3DTest ||
            options.SceneTest ||
            options.MouseTest ||
            options.SpriteTest ||
            options.GpuMeshTest;

        if (options.RuntimeTest && graphicsTestRequested)
        {
            Logger::Error("--runtime-test cannot be combined with a graphics test.");
            return 2;
        }

        if (options.RuntimeTest && !game)
        {
            Logger::Error("--runtime-test requires a client Game instance.");
            return 2;
        }

        if (graphicsTestRequested && !options.HasFrameLimit)
        {
            options.HasFrameLimit = true;
            options.FrameLimit = 180;
        }

        if (options.RuntimeTest && !options.HasFrameLimit)
        {
            options.HasFrameLimit = true;
            options.FrameLimit = 120;
        }

        const std::string engineName =
            std::string("Jevaing ") + Jevaing::GetVersion() + " - " + Jevaing::GetCodename();

        const int windowWidth =
            config && config->Width > 0
                ? config->Width
                : 1280;

        const int windowHeight =
            config && config->Height > 0
                ? config->Height
                : 720;

        const std::string windowTitle =
            config && !config->Title.empty()
                ? config->Title
                : engineName;

        Logger::Info(engineName);
        Logger::Info("Initializing engine...");

        RendererBackend selectedBackend = Renderer::GetDefaultBackend();

        if (!options.Renderer.empty())
        {
            if (!RendererBackendFromString(options.Renderer, selectedBackend))
            {
                Logger::Error("Unknown renderer backend: " + options.Renderer);
                return 2;
            }
        }

        if (!Renderer::IsBackendAvailable(selectedBackend))
        {
            Logger::Error(
                std::string("Renderer backend is not available: ") +
                RendererBackendToString(selectedBackend)
            );
            return 2;
        }

        if (graphicsTestRequested && selectedBackend == RendererBackend::None)
        {
            Logger::Error("Graphics tests require a GPU-backed renderer.");
            return 2;
        }

        std::shared_ptr<const Model> primaryTestModel;
        std::shared_ptr<const Model> secondaryTestModel;
        std::shared_ptr<const Texture2D> testTexture;

        if (options.PenguinTest3D)
        {
            std::string loadError;
            if (!PrepareModelAsset(
                "geometry/3D/.hide/easter/tux.glb",
                primaryTestModel,
                loadError
            ))
            {
                Logger::Error(loadError);
                return 2;
            }
        }
        else if (options.Gummy3DTest)
        {
            std::string loadError;
            if (!PrepareModelAsset(
                "geometry/3D/.hide/easter/gummybear.fbx",
                primaryTestModel,
                loadError
            ))
            {
                Logger::Error(loadError);
                return 2;
            }
        }
        else if (options.ModelTest)
        {
            std::string loadError;
            if (!PrepareModelAsset(options.ModelTestPath, primaryTestModel, loadError))
            {
                Logger::Error(loadError);
                return 2;
            }
        }
        else if (options.MultiModelTest)
        {
            std::string loadError;
            if (!PrepareModelAsset(
                "geometry/3D/.hide/easter/tux.glb",
                primaryTestModel,
                loadError
            ))
            {
                Logger::Error(loadError);
                return 2;
            }

            if (!PrepareModelAsset(
                "geometry/3D/.hide/easter/gummybear.fbx",
                secondaryTestModel,
                loadError
            ))
            {
                Logger::Error(loadError);
                return 2;
            }
        }

        if (options.TextureTest || options.MaterialTest || options.SpriteTest)
        {
            testTexture = Assets::CreateCheckerTexture();
        }

        Scene cliScene;

        if (options.SceneTest)
        {
            cliScene = CreateCliScene();
        }

        WindowConfig windowConfig;
        windowConfig.Title = windowTitle;
        windowConfig.Width = windowWidth;
        windowConfig.Height = windowHeight;
        windowConfig.Fullscreen = config && config->Fullscreen;
        windowConfig.Resizable = !config || config->Resizable;
        if (config && !config->IconPath.empty())
        {
            std::error_code iconError;
            windowConfig.IconPath = std::filesystem::absolute(config->IconPath, iconError).string();
        }

        std::unique_ptr<Window> window = Window::Create(windowConfig);

        if (!window)
        {
            Logger::Error("Failed to create a platform window.");
            return 1;
        }

        window->Show();

        Logger::Info(
            "Window created: " +
            std::to_string(window->GetWidth()) +
            "x" +
            std::to_string(window->GetHeight())
        );

        RendererConfig rendererConfig;
        rendererConfig.Backend = selectedBackend;
        rendererConfig.TestModel = primaryTestModel;
        rendererConfig.SecondaryTestModel = secondaryTestModel;
        rendererConfig.TestTexture = testTexture;

        if (options.PenguinGraphicsTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Penguin;
        }
        else if (options.GraphicsTest3D)
        {
            rendererConfig.TestPattern = RendererTestPattern::Cube;
        }
        else if (options.PenguinTest3D || options.Gummy3DTest || options.ModelTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::ExternalModel;
        }
        else if (options.TextureTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Texture;
        }
        else if (options.MaterialTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Material;
        }
        else if (options.LightingTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Lighting;
        }
        else if (options.MultiModelTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::MultiModel;
        }
        else if (options.Mixed2D3DTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Mixed2D3D;
        }
        else if (options.SpriteTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Sprite;
        }
        else if (options.GpuMeshTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::GpuMesh;
        }
        else if (options.MouseTest)
        {
            rendererConfig.TestPattern = RendererTestPattern::Mixed2D3D;
        }
        else if (options.GraphicsTest || !game)
        {
            rendererConfig.TestPattern =
                options.SceneTest
                    ? RendererTestPattern::None
                    : RendererTestPattern::Triangle;
        }
        else
        {
            rendererConfig.TestPattern = RendererTestPattern::None;
        }

        std::unique_ptr<Renderer> renderer = Renderer::Create(
            rendererConfig,
            *window
        );

        if (!renderer)
        {
            Logger::Error("Failed to create the renderer.");
            return 1;
        }

        Logger::Info(
            std::string("Renderer initialized: ") +
            renderer->GetName() +
            " [" +
            RendererBackendToString(renderer->GetBackend()) +
            "]"
        );

        if (options.PenguinGraphicsTest)
        {
            Logger::Info("BIG BEAR GUMMY 2D penguin graphics test enabled.");
        }
        else if (options.GraphicsTest3D)
        {
            Logger::Info("BIG BEAR GUMMY 3D cube graphics test enabled.");
        }
        else if (options.PenguinTest3D)
        {
            Logger::Info("External Tux GLB 3D test enabled.");
        }
        else if (options.Gummy3DTest)
        {
            Logger::Info("External gummy bear FBX 3D test enabled.");
        }
        else if (options.ModelTest)
        {
            Logger::Info("Generic model 3D test enabled: " + options.ModelTestPath);
        }
        else if (options.TextureTest)
        {
            Logger::Info("Texture2D test enabled.");
        }
        else if (options.MaterialTest)
        {
            Logger::Info("Material test enabled.");
        }
        else if (options.LightingTest)
        {
            Logger::Info("Directional lighting test enabled.");
        }
        else if (options.MultiModelTest)
        {
            Logger::Info("Multi-model asset test enabled.");
        }
        else if (options.Mixed2D3DTest)
        {
            Logger::Info("Mixed 2D + 3D test enabled.");
        }
        else if (options.SceneTest)
        {
            Logger::Info("Scene test enabled.");
        }
        else if (options.MouseTest)
        {
            Logger::Info("Mouse input test enabled.");
        }
        else if (options.SpriteTest)
        {
            Logger::Info("SpriteRenderer2D test enabled.");
        }
        else if (options.GpuMeshTest)
        {
            Logger::Info("Persistent GPU mesh resource test enabled.");
        }
        else if (options.GraphicsTest)
        {
            Logger::Info("BIG BEAR GUMMY triangle graphics test enabled.");
        }

        if (options.RuntimeTest)
        {
            Logger::Info("BIG BEAR GUMMY client runtime test enabled.");
        }

        if (options.HasFrameLimit)
        {
            Logger::Info(
                "Automatic frame limit enabled: " +
                std::to_string(options.FrameLimit)
            );
        }
        else
        {
            Logger::Info("Use WASD/arrows in the Sandbox. Press ESC to exit.");
        }

        const bool clientMode = game != nullptr && !graphicsTestRequested;
        bool gameStarted = false;

        int lastWidth = window->GetWidth();
        int lastHeight = window->GetHeight();

        RuntimeState::Reset();
        RuntimeState::SetScreenSize(lastWidth, lastHeight);
        InputState::SetQuitOnEscape(!config || config->QuitOnEscape);

        if (clientMode)
        {
            InputState::Reset();
            game->OnStart();
            gameStarted = true;
            game->OnResize(lastWidth, lastHeight);
            Logger::Info("Client Game callbacks initialized.");
        }

        Timer timer;
        Logger::Info("Timer initialized.");
        Logger::Info("Engine initialized.");

        std::uint64_t frameCount = 0;
        std::uint64_t updateCalls = 0;
        std::uint64_t renderCalls = 0;
        int exitCode = 0;

        while (true)
        {
            InputState::BeginFrame();

            if (!window->ProcessEvents())
            {
                break;
            }

            const int currentWidth = window->GetWidth();
            const int currentHeight = window->GetHeight();
            const bool drawable = currentWidth > 0 && currentHeight > 0;

            if (
                drawable &&
                (currentWidth != lastWidth || currentHeight != lastHeight)
            )
            {
                if (!renderer->Resize(currentWidth, currentHeight))
                {
                    Logger::Error("Renderer resize failed.");
                    exitCode = 1;
                    break;
                }

                lastWidth = currentWidth;
                lastHeight = currentHeight;

                if (clientMode)
                {
                    game->OnResize(currentWidth, currentHeight);
                }
            }

            const double deltaTime = timer.Tick();
            if (drawable) RuntimeState::SetScreenSize(currentWidth, currentHeight);
            RuntimeState::BeginFrame(deltaTime);

            if (clientMode)
            {
                // Scaled and clamped like Unity's Time.deltaTime.
                game->OnUpdate(static_cast<double>(Jevaing::Time::DeltaTime()));
                ++updateCalls;
            }

            if (options.SceneTest)
            {
                SceneEntity* parent = cliScene.FindEntityByName("Parent");

                if (parent)
                {
                    parent->Transform.LocalTransform.Rotation.Y +=
                        static_cast<float>(deltaTime);
                }

                cliScene.Update(deltaTime);
                ++updateCalls;
            }

            if (drawable)
            {
                renderer->BeginFrame();

                if (clientMode)
                {
                    game->OnRender(static_cast<Graphics2D&>(*renderer));
                    game->OnRender(static_cast<Graphics3D&>(*renderer));
                    ++renderCalls;
                }

                if (options.SceneTest)
                {
                    cliScene.Render(static_cast<Graphics2D&>(*renderer));
                    cliScene.Render(static_cast<Graphics3D&>(*renderer));
                    ++renderCalls;
                }

                renderer->EndFrame();
            }
            else
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
            }

            ++frameCount;

            if (Jevaing::Application::IsQuitRequested())
            {
                Logger::Info("Application::Quit requested.");
                break;
            }

            if (options.HasFrameLimit && frameCount >= options.FrameLimit)
            {
                Logger::Info(
                    "Frame limit reached after " +
                    std::to_string(frameCount) +
                    " frames."
                );
                break;
            }

            if (renderer->GetBackend() == RendererBackend::None)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        if (gameStarted)
        {
            game->OnStop();
            InputState::Reset();
        }
        Jevaing::Audio::Shutdown();

        if (exitCode == 0 && options.PenguinGraphicsTest)
        {
            Logger::Info("[PASS] BIG BEAR GUMMY 2D penguin graphics test completed.");
        }
        else if (exitCode == 0 && options.GraphicsTest3D)
        {
            Logger::Info("[PASS] BIG BEAR GUMMY 3D cube graphics test completed.");
        }
        else if (exitCode == 0 && options.PenguinTest3D)
        {
            Logger::Info("[PASS] Tux GLB external-model test completed.");
        }
        else if (exitCode == 0 && options.Gummy3DTest)
        {
            Logger::Info("[PASS] Gummy bear FBX external-model test completed.");
        }
        else if (exitCode == 0 && options.ModelTest)
        {
            Logger::Info("[PASS] Generic model test completed.");
        }
        else if (exitCode == 0 && options.TextureTest)
        {
            Logger::Info("[PASS] Texture2D test completed.");
        }
        else if (exitCode == 0 && options.MaterialTest)
        {
            Logger::Info("[PASS] Material test completed.");
        }
        else if (exitCode == 0 && options.LightingTest)
        {
            Logger::Info("[PASS] Directional lighting test completed.");
        }
        else if (exitCode == 0 && options.MultiModelTest)
        {
            Logger::Info("[PASS] Multi-model test completed.");
        }
        else if (exitCode == 0 && options.Mixed2D3DTest)
        {
            Logger::Info("[PASS] Mixed 2D + 3D test completed.");
        }
        else if (exitCode == 0 && options.SceneTest)
        {
            Logger::Info("[PASS] Scene test completed.");
        }
        else if (exitCode == 0 && options.MouseTest)
        {
            const Vec2 mouse = Input::GetMousePosition();
            Logger::Info(
                "[PASS] Mouse test completed. Last mouse position: " +
                std::to_string(mouse.X) +
                ", " +
                std::to_string(mouse.Y)
            );
        }
        else if (exitCode == 0 && options.SpriteTest)
        {
            Logger::Info("[PASS] SpriteRenderer2D test completed.");
        }
        else if (exitCode == 0 && options.GpuMeshTest)
        {
            const std::size_t meshResources =
                renderer->GetDebugMeshResourceCreateCount();

            if (meshResources == 1)
            {
                Logger::Info("[PASS] GPU mesh resource cache reused persistent buffers.");
            }
            else
            {
                Logger::Error(
                    "[FAIL] GPU mesh test created too many mesh resources: " +
                    std::to_string(meshResources)
                );
                exitCode = 2;
            }
        }
        else if (exitCode == 0 && options.GraphicsTest)
        {
            Logger::Info("[PASS] BIG BEAR GUMMY graphics pipeline smoke test completed.");
        }

        if (exitCode == 0 && options.RuntimeTest)
        {
            if (updateCalls > 0 && renderCalls > 0)
            {
                Logger::Info(
                    "[PASS] BIG BEAR GUMMY client runtime callbacks completed."
                );
            }
            else
            {
                Logger::Error(
                    "[FAIL] BIG BEAR GUMMY client runtime callbacks were not exercised."
                );
                exitCode = 2;
            }
        }

        Logger::Info("Shutting down...");
        Logger::Info("Goodbye.");

        return exitCode;
    }
}

namespace Jevaing
{
    int Run()
    {
        Internal::Application application;
        return application.Run();
    }

    int Run(int argc, char** argv)
    {
        Internal::Application application;
        return application.Run(argc, argv);
    }

    int Run(Game& game, const GameConfig& config)
    {
        Internal::Application application;
        return application.Run(&game, &config, 0, nullptr);
    }

    int Run(Game& game, const GameConfig& config, int argc, char** argv)
    {
        Internal::Application application;
        return application.Run(&game, &config, argc, argv);
    }
}
