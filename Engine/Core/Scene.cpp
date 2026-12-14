#include <Jevaing/Scene.h>
#include <Jevaing/Audio.h>
#include <Jevaing/Behaviour.h>
#include <Jevaing/Input.h>
#include <Jevaing/Runtime.h>
#include <Jevaing/Script.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

#include "Logger.h"
#include "AtomicFile.h"
#include "BehaviourRuntime.h"

namespace Jevaing
{
    namespace
    {
        std::unordered_map<std::string, ScriptUpdate>& ScriptRegistry()
        {
            static std::unordered_map<std::string, ScriptUpdate> registry;
            return registry;
        }
    }

    void RegisterScript(const std::string& path, ScriptUpdate update)
    {
        if (!path.empty() && update) ScriptRegistry()[path] = update;
    }

    ScriptUpdate FindScript(const std::string& path)
    {
        const auto found = ScriptRegistry().find(path);
        return found == ScriptRegistry().end() ? nullptr : found->second;
    }

    namespace
    {
        std::string Trim(const std::string& value)
        {
            const auto begin = std::find_if_not(
                value.begin(),
                value.end(),
                [](unsigned char character)
                {
                    return std::isspace(character) != 0;
                }
            );

            const auto end = std::find_if_not(
                value.rbegin(),
                value.rend(),
                [](unsigned char character)
                {
                    return std::isspace(character) != 0;
                }
            ).base();

            if (begin >= end)
            {
                return {};
            }

            return std::string(begin, end);
        }

        bool SplitKeyValue(
            const std::string& line,
            std::string& key,
            std::string& value
        )
        {
            const std::size_t separator = line.find('=');

            if (separator == std::string::npos)
            {
                return false;
            }

            key = Trim(line.substr(0, separator));
            value = Trim(line.substr(separator + 1));
            return !key.empty();
        }

        bool ParseVec2(const std::string& value, Vec2& result)
        {
            std::stringstream stream(value);
            char comma = '\0';
            return
                (stream >> result.X) &&
                (stream >> comma) &&
                comma == ',' &&
                (stream >> result.Y);
        }

        bool ParseVec3(const std::string& value, Vec3& result)
        {
            std::stringstream stream(value);
            char commaA = '\0';
            char commaB = '\0';
            return
                (stream >> result.X) &&
                (stream >> commaA) &&
                commaA == ',' &&
                (stream >> result.Y) &&
                (stream >> commaB) &&
                commaB == ',' &&
                (stream >> result.Z);
        }

        bool ParseColor(const std::string& value, Color& result)
        {
            std::stringstream stream(value);
            char commaA = '\0';
            char commaB = '\0';
            char commaC = '\0';
            return
                (stream >> result.R) &&
                (stream >> commaA) &&
                commaA == ',' &&
                (stream >> result.G) &&
                (stream >> commaB) &&
                commaB == ',' &&
                (stream >> result.B) &&
                (stream >> commaC) &&
                commaC == ',' &&
                (stream >> result.A);
        }

        bool ParseFloat(const std::string& value, float& result)
        {
            try
            {
                std::size_t parsed = 0;
                result = std::stof(value, &parsed);
                return parsed == value.size();
            }
            catch (const std::exception&)
            {
                return false;
            }
        }

        bool ParseInt(const std::string& value, int& result)
        {
            try
            {
                std::size_t parsed = 0;
                result = std::stoi(value, &parsed);
                return parsed == value.size();
            }
            catch (const std::exception&)
            {
                return false;
            }
        }

        bool ParseEntityId(const std::string& value, EntityId& result)
        {
            try
            {
                std::size_t parsed = 0;
                result = static_cast<EntityId>(std::stoull(value, &parsed));
                return parsed == value.size();
            }
            catch (const std::exception&)
            {
                return false;
            }
        }

        void ExpandBounds(Bounds3D& bounds, const Vec3& position)
        {
            if (!bounds.Valid)
            {
                bounds.Min = position;
                bounds.Max = position;
                bounds.Valid = true;
                return;
            }

            bounds.Min.X = std::min(bounds.Min.X, position.X);
            bounds.Min.Y = std::min(bounds.Min.Y, position.Y);
            bounds.Min.Z = std::min(bounds.Min.Z, position.Z);
            bounds.Max.X = std::max(bounds.Max.X, position.X);
            bounds.Max.Y = std::max(bounds.Max.Y, position.Y);
            bounds.Max.Z = std::max(bounds.Max.Z, position.Z);
        }

        void AddVertex(Mesh& mesh, const Vec3& position, const Vec3& normal, const Vec2& uv)
        {
            mesh.Vertices.push_back({ position, normal, uv });
            ExpandBounds(mesh.Bounds, position);
        }

        Mesh CreateRuntimePlaneMesh(const char* name, bool vertical)
        {
            Mesh mesh;
            mesh.Name = name;
            mesh.HasNormals = true;
            mesh.HasUV0 = true;

            const Vec3 normal = vertical ? Vec3{ 0.0f, 0.0f, -1.0f } : Vec3{ 0.0f, 1.0f, 0.0f };
            if (vertical)
            {
                AddVertex(mesh, { -0.5f, 0.5f, 0.0f }, normal, { 0.0f, 0.0f });
                AddVertex(mesh, { 0.5f, 0.5f, 0.0f }, normal, { 1.0f, 0.0f });
                AddVertex(mesh, { 0.5f, -0.5f, 0.0f }, normal, { 1.0f, 1.0f });
                AddVertex(mesh, { -0.5f, -0.5f, 0.0f }, normal, { 0.0f, 1.0f });
            }
            else
            {
                AddVertex(mesh, { -0.5f, 0.0f, -0.5f }, normal, { 0.0f, 0.0f });
                AddVertex(mesh, { 0.5f, 0.0f, -0.5f }, normal, { 1.0f, 0.0f });
                AddVertex(mesh, { 0.5f, 0.0f, 0.5f }, normal, { 1.0f, 1.0f });
                AddVertex(mesh, { -0.5f, 0.0f, 0.5f }, normal, { 0.0f, 1.0f });
            }

            mesh.Indices = { 0, 1, 2, 0, 2, 3 };
            return mesh;
        }

        Mesh CreateRuntimeSphereMesh()
        {
            Mesh mesh;
            mesh.Name = "Jevaing Runtime Sphere";
            mesh.HasNormals = true;
            mesh.HasUV0 = true;

            constexpr int Rings = 10;
            constexpr int Segments = 18;
            for (int ring = 0; ring <= Rings; ++ring)
            {
                const float v = static_cast<float>(ring) / static_cast<float>(Rings);
                const float phi = Pi * v;
                const float y = std::cos(phi) * 0.5f;
                const float radius = std::sin(phi) * 0.5f;
                for (int segment = 0; segment <= Segments; ++segment)
                {
                    const float u = static_cast<float>(segment) / static_cast<float>(Segments);
                    const float theta = Pi * 2.0f * u;
                    const Vec3 position =
                    {
                        std::cos(theta) * radius,
                        y,
                        std::sin(theta) * radius
                    };
                    AddVertex(mesh, position, Normalize(position), { u, v });
                }
            }

            for (int ring = 0; ring < Rings; ++ring)
            {
                for (int segment = 0; segment < Segments; ++segment)
                {
                    const std::uint32_t a = static_cast<std::uint32_t>(ring * (Segments + 1) + segment);
                    const std::uint32_t b = a + Segments + 1;
                    mesh.Indices.push_back(a);
                    mesh.Indices.push_back(b);
                    mesh.Indices.push_back(a + 1);
                    mesh.Indices.push_back(a + 1);
                    mesh.Indices.push_back(b);
                    mesh.Indices.push_back(b + 1);
                }
            }

            return mesh;
        }

        Mesh CreateRuntimeCylinderMesh(const char* name)
        {
            Mesh mesh;
            mesh.Name = name;
            mesh.HasNormals = true;
            mesh.HasUV0 = true;

            constexpr int Segments = 24;
            for (int segment = 0; segment <= Segments; ++segment)
            {
                const float u = static_cast<float>(segment) / static_cast<float>(Segments);
                const float theta = Pi * 2.0f * u;
                const float x = std::cos(theta) * 0.5f;
                const float z = std::sin(theta) * 0.5f;
                const Vec3 normal = Normalize({ x, 0.0f, z });
                AddVertex(mesh, { x, 0.5f, z }, normal, { u, 0.0f });
                AddVertex(mesh, { x, -0.5f, z }, normal, { u, 1.0f });
            }

            for (int segment = 0; segment < Segments; ++segment)
            {
                const std::uint32_t a = static_cast<std::uint32_t>(segment * 2);
                mesh.Indices.push_back(a);
                mesh.Indices.push_back(a + 1);
                mesh.Indices.push_back(a + 2);
                mesh.Indices.push_back(a + 2);
                mesh.Indices.push_back(a + 1);
                mesh.Indices.push_back(a + 3);
            }

            return mesh;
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

        const Mesh* RuntimePrimitiveMeshForEntity(const SceneEntity& entity)
        {
            const std::string name = LowerName(entity.Name);
            if (name.find("sphere") != std::string::npos || entity.SphereCollider3D)
            {
                static const Mesh sphere = CreateRuntimeSphereMesh();
                return &sphere;
            }
            if (name.find("cylinder") != std::string::npos)
            {
                static const Mesh cylinder = CreateRuntimeCylinderMesh("Jevaing Runtime Cylinder");
                return &cylinder;
            }
            if (name.find("capsule") != std::string::npos || entity.CapsuleCollider3D)
            {
                static const Mesh capsule = CreateRuntimeCylinderMesh("Jevaing Runtime Capsule");
                return &capsule;
            }
            if (name.find("plane") != std::string::npos)
            {
                static const Mesh plane = CreateRuntimePlaneMesh("Jevaing Runtime Plane", false);
                return &plane;
            }
            if (name.find("quad") != std::string::npos)
            {
                static const Mesh quad = CreateRuntimePlaneMesh("Jevaing Runtime Quad", true);
                return &quad;
            }

            return nullptr;
        }

        bool ParseBool(const std::string& value, bool& result)
        {
            if (value == "1" || value == "true")
            {
                result = true;
                return true;
            }

            if (value == "0" || value == "false")
            {
                result = false;
                return true;
            }

            return false;
        }

        std::string ParseError(
            const std::string& key,
            int lineNumber,
            const std::string& path
        )
        {
            return
                "Invalid value for '" +
                key +
                "' near line " +
                std::to_string(lineNumber) +
                " in " +
                path;
        }

        std::string Vec2ToString(const Vec2& value)
        {
            return std::to_string(value.X) + "," + std::to_string(value.Y);
        }

        std::string Vec3ToString(const Vec3& value)
        {
            return
                std::to_string(value.X) + "," +
                std::to_string(value.Y) + "," +
                std::to_string(value.Z);
        }

        std::string ColorToString(const Color& value)
        {
            return
                std::to_string(value.R) + "," +
                std::to_string(value.G) + "," +
                std::to_string(value.B) + "," +
                std::to_string(value.A);
        }
    }

    Scene::Scene(std::string name)
        : m_name(std::move(name)), m_skybox(Skybox{})
    {
    }

    EntityId Scene::CreateEntity(const std::string& name)
    {
        return CreateEntityWithId(AllocateEntityId(), name);
    }

    EntityId Scene::CreateEntityWithId(EntityId id, const std::string& name)
    {
        if (id == InvalidEntityId || FindEntity(id))
        {
            return InvalidEntityId;
        }

        SceneEntity entity;
        entity.Id = id;
        entity.Name = name;
        m_entities.push_back(entity);
        m_nextEntityId = std::max(m_nextEntityId, id + 1);
        return id;
    }

    bool Scene::DestroyEntity(EntityId id)
    {
        SceneEntity* entity = FindEntity(id);

        if (!entity)
        {
            return false;
        }

        const std::vector<EntityId> children = entity->Children;

        for (EntityId child : children)
        {
            RemoveParent(child);
        }

        if (entity->Parent != InvalidEntityId)
        {
            RemoveChildLink(entity->Parent, id);
        }

        m_physics2D.RemoveEntity(id);
        m_physics3D.RemoveEntity(id);

        m_entities.erase(
            std::remove_if(
                m_entities.begin(),
                m_entities.end(),
                [id](const SceneEntity& candidate)
                {
                    return candidate.Id == id;
                }
            ),
            m_entities.end()
        );

        return true;
    }

    SceneEntity* Scene::FindEntity(EntityId id)
    {
        for (SceneEntity& entity : m_entities)
        {
            if (entity.Id == id)
            {
                return &entity;
            }
        }

        return nullptr;
    }

    const SceneEntity* Scene::FindEntity(EntityId id) const
    {
        for (const SceneEntity& entity : m_entities)
        {
            if (entity.Id == id)
            {
                return &entity;
            }
        }

        return nullptr;
    }

    SceneEntity* Scene::FindEntityByName(const std::string& name)
    {
        for (SceneEntity& entity : m_entities)
        {
            if (entity.Name == name)
            {
                return &entity;
            }
        }

        return nullptr;
    }

    const SceneEntity* Scene::FindEntityByName(const std::string& name) const
    {
        for (const SceneEntity& entity : m_entities)
        {
            if (entity.Name == name)
            {
                return &entity;
            }
        }

        return nullptr;
    }

    bool Scene::SetParent(EntityId child, EntityId parent, std::string* error)
    {
        if (child == InvalidEntityId || parent == InvalidEntityId || child == parent)
        {
            if (error)
            {
                *error = "Invalid parent relationship.";
            }

            return false;
        }

        SceneEntity* childEntity = FindEntity(child);
        SceneEntity* parentEntity = FindEntity(parent);

        if (!childEntity || !parentEntity)
        {
            if (error)
            {
                *error = "SetParent references a missing entity.";
            }

            return false;
        }

        if (WouldCreateCycle(child, parent))
        {
            if (error)
            {
                *error = "SetParent would create a transform hierarchy cycle.";
            }

            return false;
        }

        if (childEntity->Parent != InvalidEntityId)
        {
            RemoveChildLink(childEntity->Parent, child);
        }

        childEntity->Parent = parent;

        if (
            std::find(
                parentEntity->Children.begin(),
                parentEntity->Children.end(),
                child
            ) == parentEntity->Children.end()
        )
        {
            parentEntity->Children.push_back(child);
        }

        return true;
    }

    bool Scene::RemoveParent(EntityId child)
    {
        SceneEntity* childEntity = FindEntity(child);

        if (!childEntity)
        {
            return false;
        }

        if (childEntity->Parent != InvalidEntityId)
        {
            RemoveChildLink(childEntity->Parent, child);
            childEntity->Parent = InvalidEntityId;
        }

        return true;
    }

    Transform Scene::GetWorldTransform(EntityId id) const
    {
        const SceneEntity* entity = FindEntity(id);

        if (!entity)
        {
            return {};
        }

        Transform world = entity->Transform.LocalTransform;
        EntityId parent = entity->Parent;

        while (parent != InvalidEntityId)
        {
            const SceneEntity* parentEntity = FindEntity(parent);

            if (!parentEntity)
            {
                break;
            }

            const Transform parentTransform = parentEntity->Transform.LocalTransform;
            world.Position = TransformPoint(parentTransform.ToMatrix(), world.Position);
            world.Rotation = parentTransform.Rotation + world.Rotation;
            world.Scale = {
                parentTransform.Scale.X * world.Scale.X,
                parentTransform.Scale.Y * world.Scale.Y,
                parentTransform.Scale.Z * world.Scale.Z
            };
            parent = parentEntity->Parent;
        }

        return world;
    }

    void Scene::OnLoad()
    {
    }

    void Scene::OnStart()
    {
        m_started = true;
    }

    void Scene::Update(double deltaTime)
    {
        if (!m_started)
        {
            OnStart();
        }

        const float frameDelta = static_cast<float>(deltaTime);
        BehaviourRuntime& behaviours = GetBehaviourRuntime();
        behaviours.Sync(*this);

        // AudioSource.playOnAwake
        for (SceneEntity& entity : m_entities)
        {
            if (!entity.AudioSource || entity.AudioSource->Started || !IsActiveInHierarchy(entity.Id))
                continue;
            entity.AudioSource->Started = true;
            if (entity.AudioSource->PlayOnAwake && !entity.AudioSource->ClipPath.empty())
                entity.AudioSource->Handle = Audio::Play(ResolveAssetPath(entity.AudioSource->ClipPath),
                    entity.AudioSource->Volume, entity.AudioSource->Loop);
        }

        UpdateUIButtons();

        // Legacy function scripts registered with RegisterScript.
        std::vector<std::pair<EntityId, std::string>> calls;
        for (const SceneEntity& entity : m_entities)
            if (IsActiveInHierarchy(entity.Id))
                for (const std::string& script : entity.Scripts)
                    calls.emplace_back(entity.Id, script);
        for (const auto& [id, path] : calls)
            if (FindEntity(id))
                if (const ScriptUpdate update = FindScript(path))
                    update(*this, id, deltaTime);

        behaviours.Update(*this, frameDelta);
        behaviours.UpdateTimers(frameDelta);
        UpdateAnimators(frameDelta);

        auto finishFrame = [&]()
        {
            behaviours.Sync(*this);
            behaviours.LateUpdate(*this, frameDelta);
            ProcessPendingDestroys(frameDelta);
            behaviours.Compact();
        };

        bool hasPhysicsComponents =
            m_physics2D.GetBodyCount() > 0 ||
            m_physics3D.GetBodyCount() > 0;

        for (const SceneEntity& entity : m_entities)
        {
            hasPhysicsComponents =
                hasPhysicsComponents ||
                entity.BoxCollider2D ||
                entity.CircleCollider2D ||
                entity.BoxCollider3D ||
                entity.SphereCollider3D ||
                entity.CapsuleCollider3D;
        }

        const double fixedDeltaTime =
            m_physicsSettings.FixedDeltaTime > 0.0
                ? m_physicsSettings.FixedDeltaTime
                : 1.0 / 60.0;

        if (!hasPhysicsComponents)
        {
            // FixedUpdate still runs at the fixed rate without physics bodies.
            m_physicsAccumulator += deltaTime;
            while (m_physicsAccumulator >= fixedDeltaTime)
            {
                behaviours.FixedUpdate(*this, static_cast<float>(fixedDeltaTime));
                m_physicsAccumulator -= fixedDeltaTime;
            }
            finishFrame();
            return;
        }

        EnsurePhysicsInitialized();
        SyncSceneToPhysics();

        m_physicsAccumulator += deltaTime;
        bool stepped = false;

        while (m_physicsAccumulator >= fixedDeltaTime)
        {
            behaviours.FixedUpdate(*this, static_cast<float>(fixedDeltaTime));
            // FixedUpdate may move kinematic bodies or create/destroy entities.
            SyncSceneToPhysics();
            m_physics2D.Step(fixedDeltaTime);
            m_physics3D.Step(fixedDeltaTime);
            m_physicsAccumulator -= fixedDeltaTime;
            stepped = true;
            SyncPhysicsToScene();
            behaviours.DispatchPhysics2D(*this, m_physics2D.GetCollisionEvents(),
                m_physics2D.GetTriggerEvents());
            behaviours.DispatchPhysics3D(*this, m_physics3D.GetCollisionEvents(),
                m_physics3D.GetTriggerEvents());
        }

        if (stepped)
        {
            SyncPhysicsToScene();
        }

        finishFrame();
    }

    namespace
    {
        // Screen-space rectangle of a UI element in -1..1 coordinates.
        struct UIRect
        {
            Vec2 Center;
            Vec2 Size;
        };

        UIRect CalculateUIRect(const RectTransformComponent& rect, const CanvasComponent& canvas)
        {
            const Vec2 resolution = {
                std::max(1.0f, canvas.ReferenceResolution.X),
                std::max(1.0f, canvas.ReferenceResolution.Y)
            };
            const Vec2 anchorCenter = {
                (rect.AnchorMin.X + rect.AnchorMax.X) * 0.5f,
                (rect.AnchorMin.Y + rect.AnchorMax.Y) * 0.5f
            };
            const Vec2 sizePixels = {
                rect.SizeDelta.X + (rect.AnchorMax.X - rect.AnchorMin.X) * resolution.X,
                rect.SizeDelta.Y + (rect.AnchorMax.Y - rect.AnchorMin.Y) * resolution.Y
            };
            UIRect result;
            result.Size = {
                std::fabs(sizePixels.X) * 2.0f / resolution.X,
                std::fabs(sizePixels.Y) * 2.0f / resolution.Y
            };
            // The pivot moves the rectangle around its anchored position.
            result.Center = {
                (anchorCenter.X - 0.5f) * 2.0f + rect.AnchoredPosition.X * 2.0f / resolution.X +
                    (0.5f - rect.Pivot.X) * result.Size.X,
                (anchorCenter.Y - 0.5f) * 2.0f + rect.AnchoredPosition.Y * 2.0f / resolution.Y +
                    (0.5f - rect.Pivot.Y) * result.Size.Y
            };
            return result;
        }

        Color Multiply(const Color& a, const Color& b)
        {
            return { a.R * b.R, a.G * b.G, a.B * b.B, a.A * b.A };
        }

        const CanvasComponent* OwningCanvas(const Scene& scene, const SceneEntity& element)
        {
            const SceneEntity* current = &element;
            for (std::size_t depth = 0; current && depth <= scene.GetEntities().size(); ++depth)
            {
                if (current->Canvas) return &*current->Canvas;
                current = current->Parent == InvalidEntityId ? nullptr : scene.FindEntity(current->Parent);
            }
            return nullptr;
        }
    }

    std::optional<Scene::UIRect> Scene::ComputeUIRect(EntityId id) const
    {
        const SceneEntity* entity = FindEntity(id);
        if (!entity || !entity->RectTransform) return std::nullopt;
        const CanvasComponent* canvas = OwningCanvas(*this, *entity);
        if (!canvas || canvas->RenderMode == CanvasRenderMode::WorldSpace) return std::nullopt;
        const auto internalRect = CalculateUIRect(*entity->RectTransform, *canvas);
        Scene::UIRect result;
        result.Center = internalRect.Center;
        result.Size = internalRect.Size;
        result.ReferenceResolution = {
            std::max(1.0f, canvas->ReferenceResolution.X),
            std::max(1.0f, canvas->ReferenceResolution.Y)
        };
        return result;
    }

    const SceneEntity* Scene::FindPrimaryCamera2D() const
    {
        const SceneEntity* found = nullptr;
        for (const SceneEntity& entity : m_entities)
        {
            if (!entity.Camera2D || !IsActiveInHierarchy(entity.Id)) continue;
            if (!found) found = &entity;
            if (entity.Camera2D->Primary) return &entity;
        }
        return found;
    }

    Vec2 Scene::ScreenToWorld2D(const Vec2& screenPixels) const
    {
        const float width = static_cast<float>(std::max(1, Screen::Width()));
        const float height = static_cast<float>(std::max(1, Screen::Height()));
        const Vec2 ndc = { screenPixels.X / width * 2.0f - 1.0f, 1.0f - screenPixels.Y / height * 2.0f };
        const SceneEntity* camera = FindPrimaryCamera2D();
        if (!camera) return ndc;
        const Transform view = GetWorldTransform(camera->Id);
        const float halfHeight = std::max(0.0001f, camera->Camera2D->OrthographicSize);
        const float halfWidth = halfHeight * Screen::AspectRatio();
        return { view.Position.X + ndc.X * halfWidth, view.Position.Y + ndc.Y * halfHeight };
    }

    Vec2 Scene::WorldToScreen2D(const Vec2& worldPosition) const
    {
        const float width = static_cast<float>(std::max(1, Screen::Width()));
        const float height = static_cast<float>(std::max(1, Screen::Height()));
        Vec2 ndc = worldPosition;
        if (const SceneEntity* camera = FindPrimaryCamera2D())
        {
            const Transform view = GetWorldTransform(camera->Id);
            const float halfHeight = std::max(0.0001f, camera->Camera2D->OrthographicSize);
            const float halfWidth = halfHeight * Screen::AspectRatio();
            ndc = { (worldPosition.X - view.Position.X) / halfWidth,
                (worldPosition.Y - view.Position.Y) / halfHeight };
        }
        return { (ndc.X + 1.0f) * 0.5f * width, (1.0f - ndc.Y) * 0.5f * height };
    }

    void Scene::Render(Graphics2D& graphics, const Camera2DOverride* cameraOverride)
    {
        std::vector<const SceneEntity*> sprites;
        std::vector<const SceneEntity*> uiElements;

        for (const SceneEntity& entity : m_entities)
        {
            if (!IsActiveInHierarchy(entity.Id)) continue;
            if (entity.SpriteRenderer2D)
            {
                sprites.push_back(&entity);
            }
            if (entity.RectTransform && (entity.UIImage || entity.UIText))
                uiElements.push_back(&entity);
        }

        std::stable_sort(
            sprites.begin(),
            sprites.end(),
            [](const SceneEntity* left, const SceneEntity* right)
            {
                return left->SpriteRenderer2D->Layer < right->SpriteRenderer2D->Layer;
            }
        );

        // With a Camera2D, sprites live in world units; without one they use the
        // legacy -1..1 screen coordinates. cameraOverride (e.g. the editor's
        // Scene View) takes priority over the scene's own Camera2D.
        const SceneEntity* camera = cameraOverride ? nullptr : FindPrimaryCamera2D();
        const bool hasCamera = cameraOverride != nullptr || camera != nullptr;
        Vec2 cameraPosition = {};
        Vec2 halfExtents = { 1.0f, 1.0f };
        if (cameraOverride)
        {
            cameraPosition = cameraOverride->Position;
            halfExtents.Y = std::max(0.0001f, cameraOverride->OrthographicSize);
            halfExtents.X = halfExtents.Y * Screen::AspectRatio();
            if (cameraOverride->ClearBackground) graphics.Clear(cameraOverride->Background);
        }
        else if (camera)
        {
            const Transform view = GetWorldTransform(camera->Id);
            cameraPosition = { view.Position.X, view.Position.Y };
            halfExtents.Y = std::max(0.0001f, camera->Camera2D->OrthographicSize);
            halfExtents.X = halfExtents.Y * Screen::AspectRatio();
            if (camera->Camera2D->ClearBackground) graphics.Clear(camera->Camera2D->Background);
        }

        for (const SceneEntity* entity : sprites)
        {
            const SpriteRenderer2DComponent& sprite = *entity->SpriteRenderer2D;
            const Transform world = GetWorldTransform(entity->Id);
            if (!hasCamera)
            {
                graphics.DrawSprite(sprite.Texture, { world.Position.X, world.Position.Y },
                    sprite.Size, sprite.Tint);
                continue;
            }
            const Vec2 center = {
                (world.Position.X - cameraPosition.X) / halfExtents.X,
                (world.Position.Y - cameraPosition.Y) / halfExtents.Y
            };
            const Vec2 worldSize = { sprite.Size.X * world.Scale.X, sprite.Size.Y * world.Scale.Y };
            const Vec2 size = { worldSize.X / halfExtents.X, worldSize.Y / halfExtents.Y };
            const float reach = std::max(std::fabs(size.X), std::fabs(size.Y));
            if (std::fabs(center.X) - reach > 1.0f || std::fabs(center.Y) - reach > 1.0f)
                continue;
            const float angle = world.Rotation.Z;
            if (std::fabs(angle) < 0.0001f && !sprite.FlipX && !sprite.FlipY)
            {
                graphics.DrawSprite(sprite.Texture, center, size, sprite.Tint);
                continue;
            }
            // Rotate in world units, then project, so non-square windows do not skew.
            const float cosine = std::cos(angle);
            const float sine = std::sin(angle);
            const Vec2 half = { worldSize.X * 0.5f, worldSize.Y * 0.5f };
            const Vec2 local[4] = { { -half.X, half.Y }, { half.X, half.Y },
                { half.X, -half.Y }, { -half.X, -half.Y } };
            Vec2 corners[4];
            for (int i = 0; i < 4; ++i)
            {
                const Vec2 rotated = { local[i].X * cosine - local[i].Y * sine,
                    local[i].X * sine + local[i].Y * cosine };
                corners[i] = { center.X + rotated.X / halfExtents.X, center.Y + rotated.Y / halfExtents.Y };
            }
            graphics.DrawSpriteQuad(sprite.Texture, corners, sprite.Tint, sprite.FlipX, sprite.FlipY);
        }

        std::stable_sort(uiElements.begin(), uiElements.end(),
            [&](const SceneEntity* left, const SceneEntity* right)
            {
                const CanvasComponent* a = OwningCanvas(*this, *left);
                const CanvasComponent* b = OwningCanvas(*this, *right);
                return (a ? a->SortingOrder : 0) < (b ? b->SortingOrder : 0);
            });
        for (const SceneEntity* entity : uiElements)
        {
            const CanvasComponent* canvas = OwningCanvas(*this, *entity);
            if (!canvas || canvas->RenderMode == CanvasRenderMode::WorldSpace) continue;
            const auto rect = CalculateUIRect(*entity->RectTransform, *canvas);
            const Vec2 resolution = {
                std::max(1.0f, canvas->ReferenceResolution.X),
                std::max(1.0f, canvas->ReferenceResolution.Y)
            };
            if (entity->UIImage)
            {
                Color color = entity->UIImage->Color;
                if (entity->UIButton)
                {
                    const UIButtonComponent& button = *entity->UIButton;
                    Color state = button.NormalColor;
                    if (!button.Interactable) state.A *= 0.5f;
                    else if (button.Pressed) state = button.PressedColor;
                    else if (button.Hovered) state = button.HighlightedColor;
                    color = Multiply(color, state);
                }
                graphics.DrawSprite(entity->UIImage->Texture, rect.Center, rect.Size, color);
            }
            if (entity->UIText)
                graphics.DrawText2D(entity->UIText->Text, rect.Center,
                    entity->UIText->FontSize * 2.0f / resolution.Y,
                    entity->UIText->Color, entity->UIText->FontAsset.get());
        }
    }

    void Scene::RenderGUI(Graphics2D& graphics)
    {
        GetBehaviourRuntime().GUI(*this, graphics);
    }

    void Scene::UpdateUIButtons()
    {
        const int width = Screen::Width();
        const int height = Screen::Height();
        if (width <= 0 || height <= 0) return;
        const Vec2 mouse = Input::GetMousePosition();
        const Vec2 ndc = {
            mouse.X / static_cast<float>(width) * 2.0f - 1.0f,
            1.0f - mouse.Y / static_cast<float>(height) * 2.0f
        };
        const bool pressed = Input::IsMouseButtonPressed(MouseButton::Left);
        const bool released = Input::IsMouseButtonReleased(MouseButton::Left);
        std::vector<EntityId> clicked;
        for (SceneEntity& entity : m_entities)
        {
            if (!entity.UIButton || !entity.RectTransform) continue;
            UIButtonComponent& button = *entity.UIButton;
            const CanvasComponent* canvas = OwningCanvas(*this, entity);
            if (!canvas || canvas->RenderMode == CanvasRenderMode::WorldSpace ||
                !IsActiveInHierarchy(entity.Id))
            {
                button.Hovered = button.Pressed = false;
                continue;
            }
            const auto rect = CalculateUIRect(*entity.RectTransform, *canvas);
            button.Hovered = button.Interactable &&
                std::fabs(ndc.X - rect.Center.X) <= rect.Size.X * 0.5f &&
                std::fabs(ndc.Y - rect.Center.Y) <= rect.Size.Y * 0.5f;
            if (pressed && button.Hovered) button.Pressed = true;
            if (released)
            {
                if (button.Pressed && button.Hovered) clicked.push_back(entity.Id);
                button.Pressed = false;
            }
        }
        for (EntityId id : clicked) GetBehaviourRuntime().DispatchClick(id);
    }

    void Scene::UpdateAnimators(float deltaTime)
    {
        for (SceneEntity& entity : m_entities)
        {
            if (!entity.SpriteAnimator || !IsActiveInHierarchy(entity.Id)) continue;
            SpriteAnimatorComponent& animator = *entity.SpriteAnimator;
            const int frameCount = static_cast<int>(animator.Frames.size());
            if (frameCount == 0) continue;
            if (animator.Playing && animator.FramesPerSecond > 0.0f)
            {
                animator.Time += deltaTime;
                int frame = static_cast<int>(animator.Time * animator.FramesPerSecond);
                if (animator.Loop) frame %= frameCount;
                else if (frame >= frameCount)
                {
                    frame = frameCount - 1;
                    animator.Playing = false;
                }
                animator.CurrentFrame = std::max(0, frame);
            }
            animator.CurrentFrame = std::clamp(animator.CurrentFrame, 0, frameCount - 1);
            if (!entity.SpriteRenderer2D) entity.SpriteRenderer2D.emplace();
            entity.SpriteRenderer2D->Texture = animator.Frames[static_cast<std::size_t>(animator.CurrentFrame)];
        }
    }

    void Scene::Render(Graphics3D& graphics, const PerspectiveCamera* cameraOverride)
    {
        if (cameraOverride)
        {
            graphics.SetCamera(*cameraOverride);
            if (m_skybox) graphics.DrawSkybox(*m_skybox);
        }
        else
        {
        const SceneEntity* primaryCamera = nullptr;

        for (const SceneEntity& entity : m_entities)
        {
            if (entity.Camera && !IsActiveInHierarchy(entity.Id)) continue;
            if (entity.Camera && !primaryCamera)
            {
                primaryCamera = &entity;
            }
            if (entity.Camera && entity.Camera->Primary)
            {
                primaryCamera = &entity;
                break;
            }
        }

        if (primaryCamera)
        {
            PerspectiveCamera camera = primaryCamera->Camera->Camera;
            const Transform cameraTransform = GetWorldTransform(primaryCamera->Id);
            camera.Position = cameraTransform.Position;
            const Mat4 rotation = Mat4::RotationX(cameraTransform.Rotation.X) *
                Mat4::RotationY(cameraTransform.Rotation.Y) *
                Mat4::RotationZ(cameraTransform.Rotation.Z);
            const Vec3 forward{ rotation.M[2][0], rotation.M[2][1], rotation.M[2][2] };
            const Vec3 up{ rotation.M[1][0], rotation.M[1][1], rotation.M[1][2] };
            camera.Target = camera.Position + forward;
            camera.Up = up;
            graphics.SetCamera(camera);
            if (m_skybox) graphics.DrawSkybox(*m_skybox);
        }
        else
        {
            static bool warnedMissingPrimaryCamera = false;

            if (!warnedMissingPrimaryCamera)
            {
                Internal::Logger::Warning(
                    "[Jevaing][Scene][WARNING] 3D Scene render skipped because no CameraComponent exists."
                );
                warnedMissingPrimaryCamera = true;
            }

            return;
        }
        }

        for (const SceneEntity& entity : m_entities)
        {
            if (!entity.Light || !IsActiveInHierarchy(entity.Id)) continue;
            const Vec3 rotation = GetWorldTransform(entity.Id).Rotation;
            const Mat4 lightRotation = Mat4::RotationX(rotation.X) *
                Mat4::RotationY(rotation.Y) * Mat4::RotationZ(rotation.Z);
            DirectionalLight light;
            light.Direction = Normalize({ lightRotation.M[2][0], lightRotation.M[2][1], lightRotation.M[2][2] });
            light.Color = entity.Light->Color;
            light.Intensity = entity.Light->Intensity;
            graphics.SetDirectionalLight(light);
            break;
        }

        for (const SceneEntity& entity : m_entities)
        {
            if (!entity.MeshRenderer || !IsActiveInHierarchy(entity.Id))
            {
                continue;
            }

            const Transform world = GetWorldTransform(entity.Id);
            if (!entity.MeshRenderer->ModelAsset)
            {
                Material material;
                if (entity.MeshRenderer->HasMaterialOverride)
                {
                    material = entity.MeshRenderer->MaterialOverride;
                }
                else
                {
                    material.BaseColor = { 0.25f, 0.72f, 1.0f, 1.0f };
                }

                if (const Mesh* primitive = RuntimePrimitiveMeshForEntity(entity))
                {
                    graphics.DrawMesh(*primitive, world, material);
                    continue;
                }

                const Color color =
                    entity.MeshRenderer->HasMaterialOverride
                        ? entity.MeshRenderer->MaterialOverride.BaseColor
                        : Color{ 0.25f, 0.72f, 1.0f, 1.0f };
                graphics.DrawCube(world, color);
                continue;
            }

            for (const Mesh& mesh : entity.MeshRenderer->ModelAsset->Meshes)
            {
                Material material;

                if (entity.MeshRenderer->HasMaterialOverride)
                {
                    material = entity.MeshRenderer->MaterialOverride;
                }
                else if (mesh.MaterialIndex < entity.MeshRenderer->ModelAsset->Materials.size())
                {
                    material = entity.MeshRenderer->ModelAsset->Materials[mesh.MaterialIndex];
                }

                graphics.DrawMesh(mesh, world, material);
            }
        }
    }

    void Scene::OnUnload()
    {
        // Unity sends OnDestroy to every object when its scene unloads.
        if (m_behaviours)
        {
            m_behaviours->Bind(*this);
            m_behaviours->DestroyAll();
        }
        for (SceneEntity& entity : m_entities)
        {
            if (entity.AudioSource)
            {
                if (entity.AudioSource->Handle != 0) Audio::Stop(entity.AudioSource->Handle);
                entity.AudioSource->Handle = 0;
                entity.AudioSource->Started = false;
            }
        }
        m_pendingDestroy.clear();
        m_started = false;
        m_physicsAccumulator = 0.0;
        m_physics2D.Clear();
        m_physics3D.Clear();
    }

    bool Scene::Load(
        const std::string& path,
        const std::string& assetRoot,
        std::string& error
    )
    {
        const bool loaded = LoadFromFile(path, assetRoot, *this, error);
        // Audio::Play("Audio/jump.wav") resolves against the loaded scene's assets.
        if (loaded && !assetRoot.empty()) Audio::SetSearchRoot(assetRoot);
        return loaded;
    }

    std::string Scene::SerializeToText() const
    {
        std::ostringstream file;

        file << "scene=" << m_name << "\n";
        if (m_skybox)
        {
            file << "skybox.enabled=1\n"
                 << "skybox.zenith=" << ColorToString(m_skybox->Zenith) << "\n"
                 << "skybox.horizon=" << ColorToString(m_skybox->Horizon) << "\n"
                 << "skybox.nadir=" << ColorToString(m_skybox->Nadir) << "\n";
        }
        else file << "skybox.enabled=0\n";
        file << "\n";

        for (const SceneEntity& entity : m_entities)
        {
            const Transform& transform = entity.Transform.LocalTransform;
            file
                << "[entity]\n"
                << "id=" << entity.Id << "\n"
                << "name=" << entity.Name << "\n"
                << "parent=" << entity.Parent << "\n"
                << "position=" << Vec3ToString(transform.Position) << "\n"
                << "rotation=" << Vec3ToString(transform.Rotation) << "\n"
                << "scale=" << Vec3ToString(transform.Scale) << "\n";
            // Written only when they differ from the defaults so older files stay unchanged.
            if (!entity.Active) file << "active=0\n";
            if (entity.Tag != "Untagged") file << "tag=" << entity.Tag << "\n";
            if (entity.Layer != 0) file << "layer=" << entity.Layer << "\n";
            for (const std::string& script : entity.Scripts)
                file << "script=" << script << "\n";
            for (const ScriptFieldValue& field : entity.ScriptFieldValues)
                file << "scriptfield=" << field.ScriptPath << "|" << field.FieldName << "|" << field.Value << "\n";

            if (entity.Camera2D)
            {
                file << "camera2d.size=" << entity.Camera2D->OrthographicSize << "\n"
                     << "camera2d.background=" << ColorToString(entity.Camera2D->Background) << "\n"
                     << "camera2d.clear=" << (entity.Camera2D->ClearBackground ? 1 : 0) << "\n"
                     << "camera2d.primary=" << (entity.Camera2D->Primary ? 1 : 0) << "\n";
            }
            if (entity.Light)
            {
                file << "light.color=" << ColorToString(entity.Light->Color) << "\n"
                     << "light.intensity=" << entity.Light->Intensity << "\n";
            }
            if (entity.AudioSource)
            {
                file << "audio.clip=" << entity.AudioSource->ClipPath << "\n"
                     << "audio.volume=" << entity.AudioSource->Volume << "\n"
                     << "audio.loop=" << (entity.AudioSource->Loop ? 1 : 0) << "\n"
                     << "audio.playOnAwake=" << (entity.AudioSource->PlayOnAwake ? 1 : 0) << "\n";
            }
            if (entity.SpriteAnimator)
            {
                file << "animator.frames=";
                for (std::size_t i = 0; i < entity.SpriteAnimator->FramePaths.size(); ++i)
                    file << (i ? ";" : "") << entity.SpriteAnimator->FramePaths[i];
                file << "\n"
                     << "animator.fps=" << entity.SpriteAnimator->FramesPerSecond << "\n"
                     << "animator.loop=" << (entity.SpriteAnimator->Loop ? 1 : 0) << "\n"
                     << "animator.playing=" << (entity.SpriteAnimator->Playing ? 1 : 0) << "\n";
            }

            if (entity.Camera)
            {
                file
                    << "camera.primary=" << (entity.Camera->Primary ? 1 : 0) << "\n"
                    << "camera.fov=" << entity.Camera->Camera.VerticalFovRadians << "\n"
                    << "camera.near=" << entity.Camera->Camera.NearPlane << "\n"
                    << "camera.far=" << entity.Camera->Camera.FarPlane << "\n";
            }

            if (entity.MeshRenderer)
            {
                file << "mesh.model=" << entity.MeshRenderer->ModelPath << "\n";

                if (entity.MeshRenderer->HasMaterialOverride)
                {
                    file
                        << "mesh.color="
                        << ColorToString(entity.MeshRenderer->MaterialOverride.BaseColor)
                        << "\n";
                    if (!entity.MeshRenderer->MaterialOverride.BaseColorTexturePath.empty())
                        file << "mesh.texture="
                             << entity.MeshRenderer->MaterialOverride.BaseColorTexturePath << "\n";
                }
            }

            if (entity.SpriteRenderer2D)
            {
                file
                    << "sprite.texture=" << entity.SpriteRenderer2D->TexturePath << "\n"
                    << "sprite.size=" << Vec2ToString(entity.SpriteRenderer2D->Size) << "\n"
                    << "sprite.tint=" << ColorToString(entity.SpriteRenderer2D->Tint) << "\n"
                    << "sprite.layer=" << entity.SpriteRenderer2D->Layer << "\n";
                if (entity.SpriteRenderer2D->FlipX) file << "sprite.flipX=1\n";
                if (entity.SpriteRenderer2D->FlipY) file << "sprite.flipY=1\n";
            }

            if (entity.Canvas)
            {
                file << "canvas.mode=" << static_cast<int>(entity.Canvas->RenderMode) << "\n"
                     << "canvas.referenceResolution=" << Vec2ToString(entity.Canvas->ReferenceResolution) << "\n"
                     << "canvas.match=" << entity.Canvas->MatchWidthOrHeight << "\n"
                     << "canvas.pixelPerfect=" << (entity.Canvas->PixelPerfect ? 1 : 0) << "\n"
                     << "canvas.sortingOrder=" << entity.Canvas->SortingOrder << "\n";
            }
            if (entity.RectTransform)
            {
                file << "rect.anchorMin=" << Vec2ToString(entity.RectTransform->AnchorMin) << "\n"
                     << "rect.anchorMax=" << Vec2ToString(entity.RectTransform->AnchorMax) << "\n"
                     << "rect.pivot=" << Vec2ToString(entity.RectTransform->Pivot) << "\n"
                     << "rect.position=" << Vec2ToString(entity.RectTransform->AnchoredPosition) << "\n"
                     << "rect.size=" << Vec2ToString(entity.RectTransform->SizeDelta) << "\n";
            }
            if (entity.UIImage)
            {
                file << "uiimage.texture=" << entity.UIImage->TexturePath << "\n"
                     << "uiimage.color=" << ColorToString(entity.UIImage->Color) << "\n"
                     << "uiimage.preserveAspect=" << (entity.UIImage->PreserveAspect ? 1 : 0) << "\n"
                     << "uiimage.raycast=" << (entity.UIImage->RaycastTarget ? 1 : 0) << "\n";
            }
            if (entity.UIText)
            {
                file << "uitext.text=" << entity.UIText->Text << "\n"
                     << "uitext.color=" << ColorToString(entity.UIText->Color) << "\n"
                     << "uitext.fontSize=" << entity.UIText->FontSize << "\n"
                     << "uitext.raycast=" << (entity.UIText->RaycastTarget ? 1 : 0) << "\n";
                if (!entity.UIText->FontPath.empty())
                    file << "uitext.font=" << entity.UIText->FontPath << "\n";
            }
            if (entity.UIButton)
            {
                file << "uibutton.interactable=" << (entity.UIButton->Interactable ? 1 : 0) << "\n"
                     << "uibutton.normalColor=" << ColorToString(entity.UIButton->NormalColor) << "\n"
                     << "uibutton.highlightedColor=" << ColorToString(entity.UIButton->HighlightedColor) << "\n"
                     << "uibutton.pressedColor=" << ColorToString(entity.UIButton->PressedColor) << "\n";
            }

            if (entity.RigidBody2D)
            {
                file
                    << "rigidbody2d.type=" << BodyTypeToString(entity.RigidBody2D->Type) << "\n"
                    << "rigidbody2d.gravityScale=" << entity.RigidBody2D->GravityScale << "\n"
                    << "rigidbody2d.linearDamping=" << entity.RigidBody2D->LinearDamping << "\n"
                    << "rigidbody2d.angularDamping=" << entity.RigidBody2D->AngularDamping << "\n"
                    << "rigidbody2d.enabled=" << (entity.RigidBody2D->Enabled ? 1 : 0) << "\n";
                if (entity.RigidBody2D->FixedRotation) file << "rigidbody2d.fixedRotation=1\n";
            }

            if (entity.BoxCollider2D)
            {
                file
                    << "boxcollider2d.offset=" << Vec2ToString(entity.BoxCollider2D->Offset) << "\n"
                    << "boxcollider2d.size=" << Vec2ToString(entity.BoxCollider2D->Size) << "\n"
                    << "boxcollider2d.friction=" << entity.BoxCollider2D->Material.Friction << "\n"
                    << "boxcollider2d.restitution=" << entity.BoxCollider2D->Material.Restitution << "\n"
                    << "boxcollider2d.density=" << entity.BoxCollider2D->Material.Density << "\n"
                    << "boxcollider2d.trigger=" << (entity.BoxCollider2D->IsTrigger ? 1 : 0) << "\n";
            }

            if (entity.CircleCollider2D)
            {
                file
                    << "circlecollider2d.offset=" << Vec2ToString(entity.CircleCollider2D->Offset) << "\n"
                    << "circlecollider2d.radius=" << entity.CircleCollider2D->Radius << "\n"
                    << "circlecollider2d.friction=" << entity.CircleCollider2D->Material.Friction << "\n"
                    << "circlecollider2d.restitution=" << entity.CircleCollider2D->Material.Restitution << "\n"
                    << "circlecollider2d.density=" << entity.CircleCollider2D->Material.Density << "\n"
                    << "circlecollider2d.trigger=" << (entity.CircleCollider2D->IsTrigger ? 1 : 0) << "\n";
            }

            if (entity.RigidBody3D)
            {
                file
                    << "rigidbody3d.type=" << BodyTypeToString(entity.RigidBody3D->Type) << "\n"
                    << "rigidbody3d.gravityFactor=" << entity.RigidBody3D->GravityFactor << "\n"
                    << "rigidbody3d.linearDamping=" << entity.RigidBody3D->LinearDamping << "\n"
                    << "rigidbody3d.angularDamping=" << entity.RigidBody3D->AngularDamping << "\n"
                    << "rigidbody3d.enabled=" << (entity.RigidBody3D->Enabled ? 1 : 0) << "\n";
            }

            if (entity.BoxCollider3D)
            {
                file
                    << "boxcollider3d.offset=" << Vec3ToString(entity.BoxCollider3D->Offset) << "\n"
                    << "boxcollider3d.size=" << Vec3ToString(entity.BoxCollider3D->Size) << "\n"
                    << "boxcollider3d.friction=" << entity.BoxCollider3D->Material.Friction << "\n"
                    << "boxcollider3d.restitution=" << entity.BoxCollider3D->Material.Restitution << "\n"
                    << "boxcollider3d.density=" << entity.BoxCollider3D->Material.Density << "\n"
                    << "boxcollider3d.trigger=" << (entity.BoxCollider3D->IsTrigger ? 1 : 0) << "\n";
            }

            if (entity.SphereCollider3D)
            {
                file
                    << "spherecollider3d.offset=" << Vec3ToString(entity.SphereCollider3D->Offset) << "\n"
                    << "spherecollider3d.radius=" << entity.SphereCollider3D->Radius << "\n"
                    << "spherecollider3d.friction=" << entity.SphereCollider3D->Material.Friction << "\n"
                    << "spherecollider3d.restitution=" << entity.SphereCollider3D->Material.Restitution << "\n"
                    << "spherecollider3d.density=" << entity.SphereCollider3D->Material.Density << "\n"
                    << "spherecollider3d.trigger=" << (entity.SphereCollider3D->IsTrigger ? 1 : 0) << "\n";
            }

            if (entity.CapsuleCollider3D)
            {
                file
                    << "capsulecollider3d.offset=" << Vec3ToString(entity.CapsuleCollider3D->Offset) << "\n"
                    << "capsulecollider3d.radius=" << entity.CapsuleCollider3D->Radius << "\n"
                    << "capsulecollider3d.height=" << entity.CapsuleCollider3D->Height << "\n"
                    << "capsulecollider3d.friction=" << entity.CapsuleCollider3D->Material.Friction << "\n"
                    << "capsulecollider3d.restitution=" << entity.CapsuleCollider3D->Material.Restitution << "\n"
                    << "capsulecollider3d.density=" << entity.CapsuleCollider3D->Material.Density << "\n"
                    << "capsulecollider3d.trigger=" << (entity.CapsuleCollider3D->IsTrigger ? 1 : 0) << "\n";
            }

            file << "[/entity]\n\n";
        }

        return file.str();
    }

    bool Scene::Save(const std::string& path, std::string& error) const
    {
        error.clear();
        const std::string content = SerializeToText();
        return Internal::WriteAtomicFile(path, [&](std::ostream& output)
        { output << content; }, error);
    }

    std::string Scene::SaveToString() const
    {
        return SerializeToText();
    }

    bool Scene::LoadFromFile(
        const std::string& path,
        const std::string& assetRoot,
        Scene& scene,
        std::string& error
    )
    {
        if (LoadFromFileSingle(path, assetRoot, scene, error)) return true;

        const std::string primaryError = error;
        const std::filesystem::path backup(path + ".bak");
        std::error_code ec;
        if (std::filesystem::is_symlink(backup, ec) || ec ||
            !std::filesystem::is_regular_file(backup, ec))
        {
            error = primaryError;
            return false;
        }

        if (LoadFromFileSingle(backup.string(), assetRoot, scene, error)) return true;
        error = primaryError + " Backup recovery failed: " + error;
        return false;
    }

    bool Scene::LoadFromFileSingle(
        const std::string& path,
        const std::string& assetRoot,
        Scene& scene,
        std::string& error
    )
    {
        std::ifstream file(path);

        if (!file)
        {
            error.clear();
            error = "Failed to open scene file: " + path;
            return false;
        }

        return LoadFromStream(file, path, assetRoot, scene, error);
    }

    bool Scene::LoadFromString(
        const std::string& content,
        const std::string& assetRoot,
        Scene& scene,
        std::string& error
    )
    {
        std::istringstream stream(content);
        return LoadFromStream(stream, "<memory>", assetRoot, scene, error);
    }

    // label identifies the source in error messages only (a file path, or
    // "<memory>" for an in-memory snapshot); the parsing logic itself only
    // ever reads from the generic stream.
    bool Scene::LoadFromStream(
        std::istream& file,
        const std::string& path,
        const std::string& assetRoot,
        Scene& scene,
        std::string& error
    )
    {
        error.clear();

        Scene loaded;
        SceneEntity* current = nullptr;
        bool sawSceneName = false;
        std::vector<std::pair<EntityId, EntityId>> parentLinks;

        std::string line;
        int lineNumber = 0;

        while (std::getline(file, line))
        {
            ++lineNumber;
            line = Trim(line);

            if (line.empty() || line[0] == '#')
            {
                continue;
            }

            if (line == "[entity]")
            {
                loaded.m_entities.push_back({});
                current = &loaded.m_entities.back();
                current->Transform.LocalTransform.Scale = { 1.0f, 1.0f, 1.0f };
                continue;
            }

            if (line == "[/entity]")
            {
                if (!current || current->Id == InvalidEntityId)
                {
                    error =
                        "Scene entity missing id near line " +
                        std::to_string(lineNumber) +
                        " in " +
                        path;
                    return false;
                }

                loaded.m_nextEntityId = std::max(loaded.m_nextEntityId, current->Id + 1);
                current = nullptr;
                continue;
            }

            std::string key;
            std::string value;

            if (!SplitKeyValue(line, key, value))
            {
                error =
                    "Invalid scene line " +
                    std::to_string(lineNumber) +
                    " in " +
                    path;
                return false;
            }

            if (!current)
            {
                if (key == "scene")
                {
                    loaded.m_name = value;
                    sawSceneName = !value.empty();
                    continue;
                }

                if (key == "skybox.enabled")
                {
                    bool enabled = true;
                    if (!ParseBool(value, enabled))
                    {
                        error = ParseError(key, lineNumber, path);
                        return false;
                    }
                    if (enabled) loaded.m_skybox = Skybox{};
                    else loaded.m_skybox.reset();
                    continue;
                }

                if (key == "skybox.zenith" || key == "skybox.horizon" || key == "skybox.nadir")
                {
                    if (!loaded.m_skybox) loaded.m_skybox.emplace();
                    Skybox& skybox = *loaded.m_skybox;
                    Color& color = key == "skybox.zenith" ? skybox.Zenith :
                        (key == "skybox.horizon" ? skybox.Horizon : skybox.Nadir);
                    if (!ParseColor(value, color))
                    {
                        error = ParseError(key, lineNumber, path);
                        return false;
                    }
                    continue;
                }

                error =
                    "Scene key outside entity near line " +
                    std::to_string(lineNumber) +
                    " in " +
                    path;
                return false;
            }

            if (key == "id")
            {
                if (!ParseEntityId(value, current->Id))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "name")
            {
                current->Name = value;
            }
            else if (key == "active")
            {
                if (!ParseBool(value, current->Active))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "tag")
            {
                current->Tag = value.empty() ? std::string("Untagged") : value;
            }
            else if (key == "layer")
            {
                if (!ParseInt(value, current->Layer) || current->Layer < 0 || current->Layer > 31)
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key.rfind("camera2d.", 0) == 0)
            {
                current->Camera2D = current->Camera2D.value_or(Camera2DComponent{});
                bool ok = false;
                if (key == "camera2d.size") ok = ParseFloat(value, current->Camera2D->OrthographicSize);
                else if (key == "camera2d.background") ok = ParseColor(value, current->Camera2D->Background);
                else if (key == "camera2d.clear") ok = ParseBool(value, current->Camera2D->ClearBackground);
                else if (key == "camera2d.primary") ok = ParseBool(value, current->Camera2D->Primary);
                if (!ok) { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key.rfind("light.", 0) == 0)
            {
                current->Light = current->Light.value_or(LightComponent{});
                bool ok = false;
                if (key == "light.color") ok = ParseColor(value, current->Light->Color);
                else if (key == "light.intensity") ok = ParseFloat(value, current->Light->Intensity);
                if (!ok) { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key.rfind("audio.", 0) == 0)
            {
                current->AudioSource = current->AudioSource.value_or(AudioSourceComponent{});
                bool ok = false;
                if (key == "audio.clip") { current->AudioSource->ClipPath = value; ok = true; }
                else if (key == "audio.volume") ok = ParseFloat(value, current->AudioSource->Volume);
                else if (key == "audio.loop") ok = ParseBool(value, current->AudioSource->Loop);
                else if (key == "audio.playOnAwake") ok = ParseBool(value, current->AudioSource->PlayOnAwake);
                if (!ok) { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key.rfind("animator.", 0) == 0)
            {
                current->SpriteAnimator = current->SpriteAnimator.value_or(SpriteAnimatorComponent{});
                bool ok = false;
                if (key == "animator.frames")
                {
                    current->SpriteAnimator->FramePaths.clear();
                    std::stringstream frames(value);
                    std::string frame;
                    while (std::getline(frames, frame, ';'))
                    {
                        frame = Trim(frame);
                        if (!frame.empty()) current->SpriteAnimator->FramePaths.push_back(frame);
                    }
                    ok = true;
                }
                else if (key == "animator.fps") ok = ParseFloat(value, current->SpriteAnimator->FramesPerSecond);
                else if (key == "animator.loop") ok = ParseBool(value, current->SpriteAnimator->Loop);
                else if (key == "animator.playing") ok = ParseBool(value, current->SpriteAnimator->Playing);
                if (!ok) { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "parent")
            {
                EntityId parent = InvalidEntityId;
                if (!ParseEntityId(value, parent))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }

                parentLinks.push_back({
                    current->Id,
                    parent
                });
            }
            else if (key == "position")
            {
                if (!ParseVec3(value, current->Transform.LocalTransform.Position))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rotation")
            {
                if (!ParseVec3(value, current->Transform.LocalTransform.Rotation))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "scale")
            {
                if (!ParseVec3(value, current->Transform.LocalTransform.Scale))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "script")
            {
                const std::filesystem::path script(value);
                if (value.empty() || script.is_absolute() ||
                    script.lexically_normal().generic_string() != value ||
                    std::find(script.begin(), script.end(), "..") != script.end() ||
                    script.extension() != ".cpp" ||
                    std::find(current->Scripts.begin(), current->Scripts.end(), value) !=
                        current->Scripts.end())
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
                current->Scripts.push_back(value);
            }
            else if (key == "scriptfield")
            {
                const std::size_t firstBar = value.find('|');
                const std::size_t secondBar = firstBar == std::string::npos
                    ? std::string::npos : value.find('|', firstBar + 1);
                if (firstBar == std::string::npos || secondBar == std::string::npos)
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
                const std::string scriptPath = value.substr(0, firstBar);
                const std::string fieldName = value.substr(firstBar + 1, secondBar - firstBar - 1);
                const std::filesystem::path script(scriptPath);
                if (scriptPath.empty() || fieldName.empty() || script.is_absolute() ||
                    script.lexically_normal().generic_string() != scriptPath ||
                    std::find(script.begin(), script.end(), "..") != script.end() ||
                    script.extension() != ".cpp")
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
                ScriptFieldValue field;
                field.ScriptPath = scriptPath;
                field.FieldName = fieldName;
                field.Value = value.substr(secondBar + 1);
                current->ScriptFieldValues.push_back(std::move(field));
            }
            else if (key == "camera.primary")
            {
                current->Camera = current->Camera.value_or(CameraComponent{});
                if (!ParseBool(value, current->Camera->Primary))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "camera.fov")
            {
                current->Camera = current->Camera.value_or(CameraComponent{});
                if (!ParseFloat(value, current->Camera->Camera.VerticalFovRadians))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "camera.near")
            {
                current->Camera = current->Camera.value_or(CameraComponent{});
                if (!ParseFloat(value, current->Camera->Camera.NearPlane))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "camera.far")
            {
                current->Camera = current->Camera.value_or(CameraComponent{});
                if (!ParseFloat(value, current->Camera->Camera.FarPlane))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "mesh.model")
            {
                current->MeshRenderer = current->MeshRenderer.value_or(MeshRendererComponent{});
                current->MeshRenderer->ModelPath = value;
            }
            else if (key == "mesh.color")
            {
                current->MeshRenderer = current->MeshRenderer.value_or(MeshRendererComponent{});
                current->MeshRenderer->HasMaterialOverride = true;
                if (!ParseColor(value, current->MeshRenderer->MaterialOverride.BaseColor))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "mesh.texture")
            {
                current->MeshRenderer = current->MeshRenderer.value_or(MeshRendererComponent{});
                current->MeshRenderer->HasMaterialOverride = true;
                current->MeshRenderer->MaterialOverride.BaseColorTexturePath = value;
            }
            else if (key == "sprite.texture")
            {
                current->SpriteRenderer2D =
                    current->SpriteRenderer2D.value_or(SpriteRenderer2DComponent{});
                current->SpriteRenderer2D->TexturePath = value;
            }
            else if (key == "sprite.size")
            {
                current->SpriteRenderer2D =
                    current->SpriteRenderer2D.value_or(SpriteRenderer2DComponent{});
                if (!ParseVec2(value, current->SpriteRenderer2D->Size))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "sprite.tint")
            {
                current->SpriteRenderer2D =
                    current->SpriteRenderer2D.value_or(SpriteRenderer2DComponent{});
                if (!ParseColor(value, current->SpriteRenderer2D->Tint))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "sprite.layer")
            {
                current->SpriteRenderer2D =
                    current->SpriteRenderer2D.value_or(SpriteRenderer2DComponent{});
                if (!ParseInt(value, current->SpriteRenderer2D->Layer))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "sprite.flipX" || key == "sprite.flipY")
            {
                current->SpriteRenderer2D =
                    current->SpriteRenderer2D.value_or(SpriteRenderer2DComponent{});
                bool* target = key == "sprite.flipX"
                    ? &current->SpriteRenderer2D->FlipX : &current->SpriteRenderer2D->FlipY;
                if (!ParseBool(value, *target))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "canvas.mode")
            {
                current->Canvas = current->Canvas.value_or(CanvasComponent{});
                int mode = 0;
                if (!ParseInt(value, mode) || mode < 0 || mode > 2)
                { error = ParseError(key, lineNumber, path); return false; }
                current->Canvas->RenderMode = static_cast<CanvasRenderMode>(mode);
            }
            else if (key == "canvas.referenceResolution")
            {
                current->Canvas = current->Canvas.value_or(CanvasComponent{});
                if (!ParseVec2(value, current->Canvas->ReferenceResolution))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "canvas.match")
            {
                current->Canvas = current->Canvas.value_or(CanvasComponent{});
                if (!ParseFloat(value, current->Canvas->MatchWidthOrHeight))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "canvas.pixelPerfect")
            {
                current->Canvas = current->Canvas.value_or(CanvasComponent{});
                if (!ParseBool(value, current->Canvas->PixelPerfect))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "canvas.sortingOrder")
            {
                current->Canvas = current->Canvas.value_or(CanvasComponent{});
                if (!ParseInt(value, current->Canvas->SortingOrder))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key.rfind("rect.", 0) == 0)
            {
                current->RectTransform = current->RectTransform.value_or(RectTransformComponent{});
                Vec2* target = key == "rect.anchorMin" ? &current->RectTransform->AnchorMin :
                    key == "rect.anchorMax" ? &current->RectTransform->AnchorMax :
                    key == "rect.pivot" ? &current->RectTransform->Pivot :
                    key == "rect.position" ? &current->RectTransform->AnchoredPosition :
                    key == "rect.size" ? &current->RectTransform->SizeDelta : nullptr;
                if (!target || !ParseVec2(value, *target))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uiimage.texture")
            {
                current->UIImage = current->UIImage.value_or(UIImageComponent{});
                current->UIImage->TexturePath = value;
            }
            else if (key == "uiimage.color")
            {
                current->UIImage = current->UIImage.value_or(UIImageComponent{});
                if (!ParseColor(value, current->UIImage->Color))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uiimage.preserveAspect" || key == "uiimage.raycast")
            {
                current->UIImage = current->UIImage.value_or(UIImageComponent{});
                bool* target = key == "uiimage.preserveAspect"
                    ? &current->UIImage->PreserveAspect : &current->UIImage->RaycastTarget;
                if (!ParseBool(value, *target))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uitext.text")
            {
                current->UIText = current->UIText.value_or(UITextComponent{});
                current->UIText->Text = value;
            }
            else if (key == "uitext.color")
            {
                current->UIText = current->UIText.value_or(UITextComponent{});
                if (!ParseColor(value, current->UIText->Color))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uitext.fontSize")
            {
                current->UIText = current->UIText.value_or(UITextComponent{});
                if (!ParseFloat(value, current->UIText->FontSize))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uitext.raycast")
            {
                current->UIText = current->UIText.value_or(UITextComponent{});
                if (!ParseBool(value, current->UIText->RaycastTarget))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uitext.font")
            {
                current->UIText = current->UIText.value_or(UITextComponent{});
                current->UIText->FontPath = value;
            }
            else if (key == "uibutton.interactable")
            {
                current->UIButton = current->UIButton.value_or(UIButtonComponent{});
                if (!ParseBool(value, current->UIButton->Interactable))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "uibutton.normalColor" || key == "uibutton.highlightedColor" ||
                key == "uibutton.pressedColor")
            {
                current->UIButton = current->UIButton.value_or(UIButtonComponent{});
                Color* target = key == "uibutton.normalColor" ? &current->UIButton->NormalColor :
                    key == "uibutton.highlightedColor" ? &current->UIButton->HighlightedColor :
                    &current->UIButton->PressedColor;
                if (!ParseColor(value, *target))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "rigidbody2d.type")
            {
                current->RigidBody2D = current->RigidBody2D.value_or(RigidBody2DComponent{});
                if (!BodyTypeFromString(value, current->RigidBody2D->Type))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody2d.gravityScale")
            {
                current->RigidBody2D = current->RigidBody2D.value_or(RigidBody2DComponent{});
                if (!ParseFloat(value, current->RigidBody2D->GravityScale))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody2d.linearDamping")
            {
                current->RigidBody2D = current->RigidBody2D.value_or(RigidBody2DComponent{});
                if (!ParseFloat(value, current->RigidBody2D->LinearDamping))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody2d.angularDamping")
            {
                current->RigidBody2D = current->RigidBody2D.value_or(RigidBody2DComponent{});
                if (!ParseFloat(value, current->RigidBody2D->AngularDamping))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody2d.fixedRotation")
            {
                current->RigidBody2D = current->RigidBody2D.value_or(RigidBody2DComponent{});
                if (!ParseBool(value, current->RigidBody2D->FixedRotation))
                { error = ParseError(key, lineNumber, path); return false; }
            }
            else if (key == "rigidbody2d.enabled")
            {
                current->RigidBody2D = current->RigidBody2D.value_or(RigidBody2DComponent{});
                if (!ParseBool(value, current->RigidBody2D->Enabled))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider2d.offset")
            {
                current->BoxCollider2D = current->BoxCollider2D.value_or(BoxCollider2DComponent{});
                if (!ParseVec2(value, current->BoxCollider2D->Offset))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider2d.size")
            {
                current->BoxCollider2D = current->BoxCollider2D.value_or(BoxCollider2DComponent{});
                if (!ParseVec2(value, current->BoxCollider2D->Size))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider2d.friction")
            {
                current->BoxCollider2D = current->BoxCollider2D.value_or(BoxCollider2DComponent{});
                if (!ParseFloat(value, current->BoxCollider2D->Material.Friction))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider2d.restitution")
            {
                current->BoxCollider2D = current->BoxCollider2D.value_or(BoxCollider2DComponent{});
                if (!ParseFloat(value, current->BoxCollider2D->Material.Restitution))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider2d.density")
            {
                current->BoxCollider2D = current->BoxCollider2D.value_or(BoxCollider2DComponent{});
                if (!ParseFloat(value, current->BoxCollider2D->Material.Density))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider2d.trigger")
            {
                current->BoxCollider2D = current->BoxCollider2D.value_or(BoxCollider2DComponent{});
                if (!ParseBool(value, current->BoxCollider2D->IsTrigger))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "circlecollider2d.offset")
            {
                current->CircleCollider2D = current->CircleCollider2D.value_or(CircleCollider2DComponent{});
                if (!ParseVec2(value, current->CircleCollider2D->Offset))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "circlecollider2d.radius")
            {
                current->CircleCollider2D = current->CircleCollider2D.value_or(CircleCollider2DComponent{});
                if (!ParseFloat(value, current->CircleCollider2D->Radius))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "circlecollider2d.friction")
            {
                current->CircleCollider2D = current->CircleCollider2D.value_or(CircleCollider2DComponent{});
                if (!ParseFloat(value, current->CircleCollider2D->Material.Friction))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "circlecollider2d.restitution")
            {
                current->CircleCollider2D = current->CircleCollider2D.value_or(CircleCollider2DComponent{});
                if (!ParseFloat(value, current->CircleCollider2D->Material.Restitution))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "circlecollider2d.density")
            {
                current->CircleCollider2D = current->CircleCollider2D.value_or(CircleCollider2DComponent{});
                if (!ParseFloat(value, current->CircleCollider2D->Material.Density))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "circlecollider2d.trigger")
            {
                current->CircleCollider2D = current->CircleCollider2D.value_or(CircleCollider2DComponent{});
                if (!ParseBool(value, current->CircleCollider2D->IsTrigger))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody3d.type")
            {
                current->RigidBody3D = current->RigidBody3D.value_or(RigidBody3DComponent{});
                if (!BodyTypeFromString(value, current->RigidBody3D->Type))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody3d.gravityFactor")
            {
                current->RigidBody3D = current->RigidBody3D.value_or(RigidBody3DComponent{});
                if (!ParseFloat(value, current->RigidBody3D->GravityFactor))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody3d.linearDamping")
            {
                current->RigidBody3D = current->RigidBody3D.value_or(RigidBody3DComponent{});
                if (!ParseFloat(value, current->RigidBody3D->LinearDamping))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody3d.angularDamping")
            {
                current->RigidBody3D = current->RigidBody3D.value_or(RigidBody3DComponent{});
                if (!ParseFloat(value, current->RigidBody3D->AngularDamping))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "rigidbody3d.enabled")
            {
                current->RigidBody3D = current->RigidBody3D.value_or(RigidBody3DComponent{});
                if (!ParseBool(value, current->RigidBody3D->Enabled))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider3d.offset")
            {
                current->BoxCollider3D = current->BoxCollider3D.value_or(BoxCollider3DComponent{});
                if (!ParseVec3(value, current->BoxCollider3D->Offset))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider3d.size")
            {
                current->BoxCollider3D = current->BoxCollider3D.value_or(BoxCollider3DComponent{});
                if (!ParseVec3(value, current->BoxCollider3D->Size))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider3d.friction")
            {
                current->BoxCollider3D = current->BoxCollider3D.value_or(BoxCollider3DComponent{});
                if (!ParseFloat(value, current->BoxCollider3D->Material.Friction))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider3d.restitution")
            {
                current->BoxCollider3D = current->BoxCollider3D.value_or(BoxCollider3DComponent{});
                if (!ParseFloat(value, current->BoxCollider3D->Material.Restitution))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider3d.density")
            {
                current->BoxCollider3D = current->BoxCollider3D.value_or(BoxCollider3DComponent{});
                if (!ParseFloat(value, current->BoxCollider3D->Material.Density))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "boxcollider3d.trigger")
            {
                current->BoxCollider3D = current->BoxCollider3D.value_or(BoxCollider3DComponent{});
                if (!ParseBool(value, current->BoxCollider3D->IsTrigger))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "spherecollider3d.offset")
            {
                current->SphereCollider3D = current->SphereCollider3D.value_or(SphereCollider3DComponent{});
                if (!ParseVec3(value, current->SphereCollider3D->Offset))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "spherecollider3d.radius")
            {
                current->SphereCollider3D = current->SphereCollider3D.value_or(SphereCollider3DComponent{});
                if (!ParseFloat(value, current->SphereCollider3D->Radius))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "spherecollider3d.friction")
            {
                current->SphereCollider3D = current->SphereCollider3D.value_or(SphereCollider3DComponent{});
                if (!ParseFloat(value, current->SphereCollider3D->Material.Friction))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "spherecollider3d.restitution")
            {
                current->SphereCollider3D = current->SphereCollider3D.value_or(SphereCollider3DComponent{});
                if (!ParseFloat(value, current->SphereCollider3D->Material.Restitution))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "spherecollider3d.density")
            {
                current->SphereCollider3D = current->SphereCollider3D.value_or(SphereCollider3DComponent{});
                if (!ParseFloat(value, current->SphereCollider3D->Material.Density))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "spherecollider3d.trigger")
            {
                current->SphereCollider3D = current->SphereCollider3D.value_or(SphereCollider3DComponent{});
                if (!ParseBool(value, current->SphereCollider3D->IsTrigger))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.offset")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseVec3(value, current->CapsuleCollider3D->Offset))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.radius")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseFloat(value, current->CapsuleCollider3D->Radius))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.height")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseFloat(value, current->CapsuleCollider3D->Height))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.friction")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseFloat(value, current->CapsuleCollider3D->Material.Friction))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.restitution")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseFloat(value, current->CapsuleCollider3D->Material.Restitution))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.density")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseFloat(value, current->CapsuleCollider3D->Material.Density))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
            else if (key == "capsulecollider3d.trigger")
            {
                current->CapsuleCollider3D = current->CapsuleCollider3D.value_or(CapsuleCollider3DComponent{});
                if (!ParseBool(value, current->CapsuleCollider3D->IsTrigger))
                {
                    error = ParseError(key, lineNumber, path);
                    return false;
                }
            }
        }

        if (!sawSceneName || current)
        {
            error = "Scene file is incomplete: " + path;
            return false;
        }

        for (const auto& link : parentLinks)
        {
            if (link.second != InvalidEntityId)
            {
                if (!loaded.SetParent(link.first, link.second, &error))
                {
                    error = "Invalid scene parent link in " + path + ": " + error;
                    return false;
                }
            }
        }

        loaded.m_assetRoot = assetRoot;
        loaded.AttachLoadedAssets(assetRoot, error);

        if (!error.empty())
        {
            return false;
        }

        scene = std::move(loaded);
        scene.OnLoad();
        return true;
    }

    const std::string& Scene::GetName() const
    {
        return m_name;
    }

    void Scene::SetName(const std::string& name)
    {
        m_name = name;
    }

    const std::vector<SceneEntity>& Scene::GetEntities() const
    {
        return m_entities;
    }

    std::vector<SceneEntity>& Scene::GetEntities()
    {
        return m_entities;
    }

    PhysicsWorld2D& Scene::Physics2D()
    {
        EnsurePhysicsInitialized();
        return m_physics2D;
    }

    const PhysicsWorld2D& Scene::Physics2D() const
    {
        return m_physics2D;
    }

    PhysicsWorld3D& Scene::Physics3D()
    {
        EnsurePhysicsInitialized();
        return m_physics3D;
    }

    const PhysicsWorld3D& Scene::Physics3D() const
    {
        return m_physics3D;
    }

    void Scene::SetPhysicsSettings(const PhysicsSettings& settings)
    {
        m_physicsSettings = settings;
    }

    const PhysicsSettings& Scene::GetPhysicsSettings() const
    {
        return m_physicsSettings;
    }

    const std::vector<CollisionEvent2D>& Scene::GetCollisionEvents2D() const
    {
        return m_physics2D.GetCollisionEvents();
    }

    const std::vector<CollisionEvent2D>& Scene::GetTriggerEvents2D() const
    {
        return m_physics2D.GetTriggerEvents();
    }

    const std::vector<CollisionEvent3D>& Scene::GetCollisionEvents3D() const
    {
        return m_physics3D.GetCollisionEvents();
    }

    const std::vector<CollisionEvent3D>& Scene::GetTriggerEvents3D() const
    {
        return m_physics3D.GetTriggerEvents();
    }

    void Scene::SetSkybox(const Skybox& skybox)
    {
        m_skybox = skybox;
    }

    void Scene::ClearSkybox()
    {
        m_skybox.reset();
    }

    const std::optional<Skybox>& Scene::GetSkybox() const
    {
        return m_skybox;
    }

    EntityId Scene::AllocateEntityId()
    {
        while (FindEntity(m_nextEntityId))
        {
            ++m_nextEntityId;
        }

        return m_nextEntityId++;
    }

    bool Scene::WouldCreateCycle(EntityId child, EntityId parent) const
    {
        EntityId current = parent;

        while (current != InvalidEntityId)
        {
            if (current == child)
            {
                return true;
            }

            const SceneEntity* entity = FindEntity(current);

            if (!entity)
            {
                return false;
            }

            current = entity->Parent;
        }

        return false;
    }

    void Scene::RemoveChildLink(EntityId parent, EntityId child)
    {
        SceneEntity* parentEntity = FindEntity(parent);

        if (!parentEntity)
        {
            return;
        }

        parentEntity->Children.erase(
            std::remove(
                parentEntity->Children.begin(),
                parentEntity->Children.end(),
                child
            ),
            parentEntity->Children.end()
        );
    }

    void Scene::AttachLoadedAssets(const std::string& assetRoot, std::string& error)
    {
        m_assetRoot = assetRoot;
        for (SceneEntity& entity : m_entities)
        {
            AttachEntityAssets(entity, error);
            if (!error.empty()) return;
        }
    }

    void Scene::AttachEntityAssets(SceneEntity& target, std::string& error)
    {
        const std::string& assetRoot = m_assetRoot;
        namespace fs = std::filesystem;
        auto assetPath = [&](const std::string& relative) -> fs::path
        {
            if (assetRoot.empty() || relative.empty() || fs::path(relative).is_absolute())
                return {};
            std::error_code ec;
            const fs::path root = fs::weakly_canonical(assetRoot, ec);
            if (ec) return {};
            const fs::path candidate = fs::weakly_canonical(root / relative, ec);
            if (ec) return {};
            auto a = root.begin(), b = candidate.begin();
            while (a != root.end() && b != candidate.end() && *a == *b) { ++a; ++b; }
            return a == root.end() && candidate != root ? candidate : fs::path{};
        };

        {
            SceneEntity& entity = target;
            if (entity.MeshRenderer && !entity.MeshRenderer->ModelPath.empty())
            {
                const fs::path modelPath = assetPath(entity.MeshRenderer->ModelPath);
                if (modelPath.empty())
                {
                    error = "Model path escapes asset directory: " + entity.MeshRenderer->ModelPath;
                    return;
                }
                std::string loadError;
                entity.MeshRenderer->ModelAsset =
                    Assets::LoadModel(modelPath.string(), &loadError);

                if (!entity.MeshRenderer->ModelAsset)
                {
                    error =
                        "Entity " +
                        std::to_string(entity.Id) +
                        " references missing model: " +
                        entity.MeshRenderer->ModelPath +
                        " (" +
                        loadError +
                        ")";
                    return;
                }
            }

            if (entity.MeshRenderer && entity.MeshRenderer->HasMaterialOverride &&
                !entity.MeshRenderer->MaterialOverride.BaseColorTexturePath.empty())
            {
                const fs::path texturePath = assetPath(
                    entity.MeshRenderer->MaterialOverride.BaseColorTexturePath);
                if (texturePath.empty())
                {
                    error = "Material texture path escapes asset directory: " +
                        entity.MeshRenderer->MaterialOverride.BaseColorTexturePath;
                    return;
                }
                std::string loadError;
                entity.MeshRenderer->MaterialOverride.BaseColorTexture =
                    Assets::LoadTexture2D(texturePath.string(), &loadError);
                if (!entity.MeshRenderer->MaterialOverride.BaseColorTexture)
                {
                    error = "Entity " + std::to_string(entity.Id) +
                        " references missing material texture: " +
                        entity.MeshRenderer->MaterialOverride.BaseColorTexturePath +
                        " (" + loadError + ")";
                    return;
                }
            }

            if (entity.SpriteRenderer2D && !entity.SpriteRenderer2D->TexturePath.empty())
            {
                const fs::path texturePath = assetPath(entity.SpriteRenderer2D->TexturePath);
                if (texturePath.empty())
                {
                    error = "Texture path escapes asset directory: " + entity.SpriteRenderer2D->TexturePath;
                    return;
                }
                std::string loadError;
                entity.SpriteRenderer2D->Texture =
                    Assets::LoadTexture2D(texturePath.string(), &loadError);

                if (!entity.SpriteRenderer2D->Texture)
                {
                    error =
                        "Entity " +
                        std::to_string(entity.Id) +
                        " references missing sprite texture: " +
                        entity.SpriteRenderer2D->TexturePath +
                        " (" +
                        loadError +
                        ")";
                    return;
                }
            }


            if (entity.UIImage && !entity.UIImage->TexturePath.empty())
            {
                const fs::path texturePath = assetPath(entity.UIImage->TexturePath);
                if (texturePath.empty())
                {
                    error = "UI image path escapes asset directory: " + entity.UIImage->TexturePath;
                    return;
                }
                std::string loadError;
                entity.UIImage->Texture = Assets::LoadTexture2D(texturePath.string(), &loadError);
                if (!entity.UIImage->Texture)
                {
                    error = "Entity " + std::to_string(entity.Id) +
                        " references missing UI texture: " + entity.UIImage->TexturePath +
                        " (" + loadError + ")";
                    return;
                }
            }

            if (entity.UIText && !entity.UIText->FontPath.empty())
            {
                const fs::path fontPath = assetPath(entity.UIText->FontPath);
                if (fontPath.empty())
                {
                    error = "UI text font path escapes asset directory: " + entity.UIText->FontPath;
                    return;
                }
                std::string loadError;
                // Baked at a fixed, reasonably large pixel height; DrawText2D
                // scales the atlas to whatever FontSize is set at draw time,
                // same as the built-in bitmap font.
                entity.UIText->FontAsset = Assets::LoadFont(fontPath.string(), 48.0f, &loadError);
                if (!entity.UIText->FontAsset)
                {
                    error = "Entity " + std::to_string(entity.Id) +
                        " references missing/invalid UI text font: " + entity.UIText->FontPath +
                        " (" + loadError + ")";
                    return;
                }
            }

            if (entity.SpriteAnimator)
            {
                entity.SpriteAnimator->Frames.clear();
                for (const std::string& frame : entity.SpriteAnimator->FramePaths)
                {
                    const fs::path texturePath = assetPath(frame);
                    std::string loadError;
                    std::shared_ptr<const Texture2D> texture = texturePath.empty()
                        ? nullptr : Assets::LoadTexture2D(texturePath.string(), &loadError);
                    if (!texture)
                    {
                        error = "Entity " + std::to_string(entity.Id) +
                            " references missing animation frame: " + frame +
                            (loadError.empty() ? std::string{} : " (" + loadError + ")");
                        return;
                    }
                    entity.SpriteAnimator->Frames.push_back(texture);
                }
            }
        }
    }

    void Scene::EnsurePhysicsInitialized()
    {
        if (!m_physics2D.IsAvailable())
        {
            m_physics2D.Initialize(Physics2DBackend::Box2D);
        }

        if (!m_physics3D.IsAvailable())
        {
            m_physics3D.Initialize(Physics3DBackend::Jolt);
        }
    }

    void Scene::SyncSceneToPhysics()
    {
        std::vector<EntityId> active2D;
        std::vector<EntityId> active3D;

        for (const SceneEntity& entity : m_entities)
        {
            // Inactive objects leave the physics world (pruned below).
            if (!IsActiveInHierarchy(entity.Id)) continue;
            const Transform world = GetWorldTransform(entity.Id);

            if (entity.BoxCollider2D || entity.CircleCollider2D)
            {
                active2D.push_back(entity.Id);
                m_physics2D.CreateOrUpdateBody(
                    entity.Id,
                    world,
                    entity.RigidBody2D ? &*entity.RigidBody2D : nullptr,
                    entity.BoxCollider2D ? &*entity.BoxCollider2D : nullptr,
                    entity.CircleCollider2D ? &*entity.CircleCollider2D : nullptr,
                    entity.Parent != InvalidEntityId
                );
            }

            if (entity.BoxCollider3D || entity.SphereCollider3D || entity.CapsuleCollider3D)
            {
                active3D.push_back(entity.Id);
                m_physics3D.CreateOrUpdateBody(
                    entity.Id,
                    world,
                    entity.RigidBody3D ? &*entity.RigidBody3D : nullptr,
                    entity.BoxCollider3D ? &*entity.BoxCollider3D : nullptr,
                    entity.SphereCollider3D ? &*entity.SphereCollider3D : nullptr,
                    entity.CapsuleCollider3D ? &*entity.CapsuleCollider3D : nullptr,
                    entity.Parent != InvalidEntityId
                );
            }
        }

        m_physics2D.Prune(active2D);
        m_physics3D.Prune(active3D);
    }

    void Scene::SyncPhysicsToScene()
    {
        for (SceneEntity& entity : m_entities)
        {
            if (
                entity.RigidBody2D &&
                entity.RigidBody2D->Type == BodyType::Dynamic &&
                entity.RigidBody2D->Enabled &&
                entity.Parent == InvalidEntityId
            )
            {
                Transform transform;

                if (m_physics2D.GetBodyTransform(entity.Id, transform))
                {
                    entity.Transform.LocalTransform.Position.X = transform.Position.X;
                    entity.Transform.LocalTransform.Position.Y = transform.Position.Y;
                    entity.Transform.LocalTransform.Rotation.Z = transform.Rotation.Z;
                }
            }

            if (
                entity.RigidBody3D &&
                entity.RigidBody3D->Type == BodyType::Dynamic &&
                entity.RigidBody3D->Enabled &&
                entity.Parent == InvalidEntityId
            )
            {
                Transform transform;

                if (m_physics3D.GetBodyTransform(entity.Id, transform))
                {
                    entity.Transform.LocalTransform = transform;
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // Unity-style gameplay helpers
    // ------------------------------------------------------------------------

    BehaviourRuntime& Scene::GetBehaviourRuntime()
    {
        if (!m_behaviours) m_behaviours = std::make_shared<BehaviourRuntime>();
        return *m_behaviours;
    }

    std::vector<EntityId> Scene::GetDescendants(EntityId id) const
    {
        std::vector<EntityId> result;
        const SceneEntity* root = FindEntity(id);
        if (!root) return result;
        std::vector<EntityId> stack(root->Children.rbegin(), root->Children.rend());
        while (!stack.empty() && result.size() <= m_entities.size())
        {
            const EntityId current = stack.back();
            stack.pop_back();
            const SceneEntity* entity = FindEntity(current);
            if (!entity) continue;
            result.push_back(current);
            for (auto child = entity->Children.rbegin(); child != entity->Children.rend(); ++child)
                stack.push_back(*child);
        }
        return result;
    }

    bool Scene::IsActiveInHierarchy(EntityId id) const
    {
        const SceneEntity* current = FindEntity(id);
        if (!current) return false;
        for (std::size_t depth = 0; current && depth <= m_entities.size(); ++depth)
        {
            if (!current->Active) return false;
            current = current->Parent == InvalidEntityId ? nullptr : FindEntity(current->Parent);
        }
        return true;
    }

    void Scene::SetActive(EntityId id, bool active)
    {
        SceneEntity* entity = FindEntity(id);
        if (!entity || entity->Active == active) return;
        entity->Active = active;
        if (!m_behaviours) return;
        // OnEnable/OnDisable run immediately, like GameObject.SetActive.
        std::vector<EntityId> affected = { id };
        const std::vector<EntityId> descendants = GetDescendants(id);
        affected.insert(affected.end(), descendants.begin(), descendants.end());
        for (EntityId target : affected) m_behaviours->SyncEntity(*this, target);
    }

    SceneEntity* Scene::FindEntityWithTag(const std::string& tag)
    {
        for (SceneEntity& entity : m_entities)
            if (entity.Tag == tag) return &entity;
        return nullptr;
    }

    std::vector<EntityId> Scene::FindEntitiesWithTag(const std::string& tag) const
    {
        std::vector<EntityId> result;
        for (const SceneEntity& entity : m_entities)
            if (entity.Tag == tag) result.push_back(entity.Id);
        return result;
    }

    const std::string& Scene::GetAssetRoot() const
    {
        return m_assetRoot;
    }

    void Scene::SetAssetRoot(const std::string& assetRoot)
    {
        m_assetRoot = assetRoot;
    }

    std::string Scene::ResolveAssetPath(const std::string& relativePath) const
    {
        const std::filesystem::path path(relativePath);
        if (relativePath.empty() || path.is_absolute() || m_assetRoot.empty()) return relativePath;
        return (std::filesystem::path(m_assetRoot) / path).lexically_normal().string();
    }

    bool Scene::RefreshAssets(EntityId id, std::string* error)
    {
        SceneEntity* entity = FindEntity(id);
        if (!entity)
        {
            if (error) *error = "RefreshAssets: entity does not exist.";
            return false;
        }
        std::string localError;
        AttachEntityAssets(*entity, localError);
        if (error) *error = localError;
        return localError.empty();
    }

    std::vector<EntityId> Scene::ImportEntities(const std::vector<SceneEntity>& source,
        EntityId newParent)
    {
        std::unordered_map<EntityId, EntityId> remap;
        for (const SceneEntity& entity : source) remap[entity.Id] = AllocateEntityId();

        if (newParent != InvalidEntityId && !FindEntity(newParent)) newParent = InvalidEntityId;
        std::vector<EntityId> created;
        created.reserve(source.size());
        for (const SceneEntity& original : source)
        {
            SceneEntity copy = original;
            copy.Id = remap[original.Id];
            copy.Children.clear();
            const auto parent = remap.find(original.Parent);
            copy.Parent = parent != remap.end() ? parent->second : newParent;
            if (copy.AudioSource)
            {
                copy.AudioSource->Handle = 0;
                copy.AudioSource->Started = false;
            }
            if (copy.UIButton) copy.UIButton->Hovered = copy.UIButton->Pressed = false;
            m_entities.push_back(std::move(copy));
            created.push_back(remap[original.Id]);
        }
        for (EntityId id : created)
        {
            const SceneEntity* entity = FindEntity(id);
            if (!entity || entity->Parent == InvalidEntityId) continue;
            const EntityId parentId = entity->Parent;
            if (SceneEntity* parent = FindEntity(parentId)) parent->Children.push_back(id);
        }
        // Awake runs immediately for the new objects (Object.Instantiate).
        bool anyScripts = false;
        for (EntityId id : created)
            if (const SceneEntity* entity = FindEntity(id)) anyScripts = anyScripts || !entity->Scripts.empty();
        if (anyScripts)
            for (EntityId id : created) GetBehaviourRuntime().SyncEntity(*this, id);
        return created;
    }

    EntityId Scene::Instantiate(EntityId original, EntityId parent)
    {
        const SceneEntity* root = FindEntity(original);
        if (!root) return InvalidEntityId;
        std::vector<SceneEntity> source;
        source.push_back(*root);
        if (parent == InvalidEntityId)
            source.front().Transform.LocalTransform = GetWorldTransform(original);
        source.front().Parent = InvalidEntityId;
        source.front().Name += " (Clone)";
        for (EntityId id : GetDescendants(original))
            if (const SceneEntity* entity = FindEntity(id)) source.push_back(*entity);
        const std::vector<EntityId> created = ImportEntities(source, parent);
        return created.empty() ? InvalidEntityId : created.front();
    }

    EntityId Scene::InstantiatePrefab(const std::string& prefabPath, std::string* error)
    {
        namespace fs = std::filesystem;
        std::vector<fs::path> candidates;
        const fs::path requested(prefabPath);
        if (!requested.is_absolute() && !m_assetRoot.empty())
            candidates.push_back(fs::path(m_assetRoot) / requested);
        candidates.push_back(requested);
        std::error_code ec;
        fs::path found;
        for (const fs::path& candidate : candidates)
            if (fs::is_regular_file(candidate, ec)) { found = candidate; break; }
        if (found.empty())
        {
            if (error) *error = "Prefab not found: " + prefabPath;
            return InvalidEntityId;
        }

        Scene prefab;
        std::string loadError;
        if (!LoadFromFile(found.string(), m_assetRoot, prefab, loadError))
        {
            if (error) *error = loadError;
            return InvalidEntityId;
        }
        // Roots first so the returned id is the prefab root.
        std::vector<SceneEntity> source;
        for (const SceneEntity& entity : prefab.m_entities)
            if (entity.Parent == InvalidEntityId) source.push_back(entity);
        for (const SceneEntity& entity : prefab.m_entities)
            if (entity.Parent != InvalidEntityId) source.push_back(entity);
        const std::vector<EntityId> created = ImportEntities(source, InvalidEntityId);
        if (created.empty() && error) *error = "Prefab is empty: " + prefabPath;
        return created.empty() ? InvalidEntityId : created.front();
    }

    bool Scene::SavePrefab(EntityId root, const std::string& path, std::string& error) const
    {
        const SceneEntity* rootEntity = FindEntity(root);
        if (!rootEntity)
        {
            error = "SavePrefab: entity does not exist.";
            return false;
        }
        Scene prefab(rootEntity->Name.empty() ? std::string("Prefab") : rootEntity->Name);
        prefab.m_skybox.reset();
        SceneEntity copy = *rootEntity;
        copy.Parent = InvalidEntityId;
        prefab.m_entities.push_back(copy);
        for (EntityId id : GetDescendants(root))
            if (const SceneEntity* entity = FindEntity(id)) prefab.m_entities.push_back(*entity);
        return prefab.Save(path, error);
    }

    void Scene::Destroy(EntityId id, float delaySeconds)
    {
        if (!FindEntity(id)) return;
        for (auto& pending : m_pendingDestroy)
        {
            if (pending.first == id)
            {
                pending.second = std::min(pending.second, std::max(0.0f, delaySeconds));
                return;
            }
        }
        m_pendingDestroy.emplace_back(id, std::max(0.0f, delaySeconds));
    }

    bool Scene::IsPendingDestroy(EntityId id) const
    {
        for (const auto& pending : m_pendingDestroy)
            if (pending.second <= 0.0f)
            {
                if (pending.first == id) return true;
                // Children of an object being destroyed go with it.
                const SceneEntity* current = FindEntity(id);
                for (std::size_t depth = 0; current && depth <= m_entities.size(); ++depth)
                {
                    if (current->Id == pending.first) return true;
                    current = current->Parent == InvalidEntityId ? nullptr : FindEntity(current->Parent);
                }
            }
        return false;
    }

    void Scene::DestroyImmediate(EntityId id)
    {
        if (!FindEntity(id)) return;
        std::vector<EntityId> doomed = { id };
        const std::vector<EntityId> descendants = GetDescendants(id);
        doomed.insert(doomed.end(), descendants.begin(), descendants.end());

        if (m_behaviours)
        {
            m_behaviours->Bind(*this);
            for (EntityId target : doomed) m_behaviours->OnEntityDestroyed(target);
        }
        for (EntityId target : doomed)
        {
            SceneEntity* entity = FindEntity(target);
            if (entity && entity->AudioSource && entity->AudioSource->Handle != 0)
            {
                Audio::Stop(entity->AudioSource->Handle);
                entity->AudioSource->Handle = 0;
            }
            m_physics2D.RemoveEntity(target);
            m_physics3D.RemoveEntity(target);
        }
        if (const SceneEntity* root = FindEntity(id))
            if (root->Parent != InvalidEntityId) RemoveChildLink(root->Parent, id);

        m_entities.erase(std::remove_if(m_entities.begin(), m_entities.end(),
            [&](const SceneEntity& entity)
            {
                return std::find(doomed.begin(), doomed.end(), entity.Id) != doomed.end();
            }), m_entities.end());
        m_pendingDestroy.erase(std::remove_if(m_pendingDestroy.begin(), m_pendingDestroy.end(),
            [&](const std::pair<EntityId, float>& pending)
            {
                return std::find(doomed.begin(), doomed.end(), pending.first) != doomed.end();
            }), m_pendingDestroy.end());
    }

    void Scene::ProcessPendingDestroys(float deltaTime)
    {
        if (m_pendingDestroy.empty()) return;
        std::vector<EntityId> ready;
        for (auto& pending : m_pendingDestroy)
        {
            if (pending.second > 0.0f) pending.second -= deltaTime;
            else ready.push_back(pending.first);
        }
        for (EntityId id : ready) DestroyImmediate(id);
    }
}
