#pragma once

#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Components.h"
#include "Entity.h"
#include "Graphics2D.h"
#include "Graphics3D.h"

namespace Jevaing
{
    class BehaviourRuntime;

    // A serialized value for a Behaviour's reflected field (see
    // JEVAING_FIELD in Behaviour.h), saved with the scene and applied to
    // the Behaviour instance right after construction, before Awake. Lets
    // the Inspector edit script fields (Unity's public-field-in-Inspector
    // workflow) without a live script instance to read/write in Edit mode.
    struct ScriptFieldValue
    {
        std::string ScriptPath;
        std::string FieldName;
        std::string Value;
    };

    struct SceneEntity
    {
        EntityId Id = InvalidEntityId;
        std::string Name;
        // Unity's GameObject.activeSelf / tag / layer.
        bool Active = true;
        std::string Tag = "Untagged";
        int Layer = 0;
        EntityId Parent = InvalidEntityId;
        std::vector<EntityId> Children;
        TransformComponent Transform;
        std::optional<CameraComponent> Camera;
        std::vector<std::string> Scripts;
        std::vector<ScriptFieldValue> ScriptFieldValues;
        std::optional<MeshRendererComponent> MeshRenderer;
        std::optional<SpriteRenderer2DComponent> SpriteRenderer2D;
        std::optional<CanvasComponent> Canvas;
        std::optional<RectTransformComponent> RectTransform;
        std::optional<UIImageComponent> UIImage;
        std::optional<UITextComponent> UIText;
        std::optional<UIButtonComponent> UIButton;
        std::optional<RigidBody2DComponent> RigidBody2D;
        std::optional<BoxCollider2DComponent> BoxCollider2D;
        std::optional<CircleCollider2DComponent> CircleCollider2D;
        std::optional<RigidBody3DComponent> RigidBody3D;
        std::optional<BoxCollider3DComponent> BoxCollider3D;
        std::optional<SphereCollider3DComponent> SphereCollider3D;
        std::optional<CapsuleCollider3DComponent> CapsuleCollider3D;
        std::optional<Camera2DComponent> Camera2D;
        std::optional<LightComponent> Light;
        std::optional<AudioSourceComponent> AudioSource;
        std::optional<SpriteAnimatorComponent> SpriteAnimator;
    };

    class Scene
    {
    public:
        explicit Scene(std::string name = {});

        EntityId CreateEntity(const std::string& name);
        EntityId CreateEntityWithId(EntityId id, const std::string& name);
        bool DestroyEntity(EntityId id);

        SceneEntity* FindEntity(EntityId id);
        const SceneEntity* FindEntity(EntityId id) const;
        SceneEntity* FindEntityByName(const std::string& name);
        const SceneEntity* FindEntityByName(const std::string& name) const;

        bool SetParent(EntityId child, EntityId parent, std::string* error = nullptr);
        bool RemoveParent(EntityId child);

        Transform GetWorldTransform(EntityId id) const;

        void OnLoad();
        void OnStart();
        void Update(double deltaTime);
        // Optional camera used instead of the scene's own primary
        // Camera2D/Camera component, e.g. for the editor's free-roaming
        // Scene View camera. Null (the default) preserves the original
        // behaviour used by every compiled game.
        struct Camera2DOverride
        {
            Vec2 Position = {};
            float OrthographicSize = 5.0f;
            bool ClearBackground = false;
            Color Background = Color::Black();
        };
        void Render(Graphics2D& graphics, const Camera2DOverride* cameraOverride = nullptr);
        void Render(Graphics3D& graphics, const PerspectiveCamera* cameraOverride = nullptr);
        void OnUnload();

        // An entity's RectTransform rectangle in NDC (-1..1, matching how it
        // is actually rendered by Render(Graphics2D&, ...)); used by the
        // editor's visual Canvas gizmo so it always lines up pixel for pixel
        // with the real render. nullopt if the entity has no RectTransform
        // or no owning Canvas (e.g. detached, or the Canvas is World Space).
        struct UIRect
        {
            Vec2 Center;
            Vec2 Size;
            // The owning Canvas's reference resolution, needed to convert a
            // screen-pixel drag into the same pixel units
            // AnchoredPosition/SizeDelta are stored in.
            Vec2 ReferenceResolution;
        };
        std::optional<UIRect> ComputeUIRect(EntityId id) const;

        bool Load(const std::string& path, const std::string& assetRoot, std::string& error);
        bool Save(const std::string& path, std::string& error) const;

        // In-memory variants of the same .scene text format, with no disk
        // I/O at all: used by the editor's Undo/Redo history, which needs a
        // full scene snapshot without touching the filesystem every time.
        std::string SaveToString() const;
        static bool LoadFromString(const std::string& content,
            const std::string& assetRoot, Scene& scene, std::string& error);

        static bool LoadFromFile(
            const std::string& path,
            const std::string& assetRoot,
            Scene& scene,
            std::string& error
        );

        const std::string& GetName() const;
        void SetName(const std::string& name);

        const std::vector<SceneEntity>& GetEntities() const;
        std::vector<SceneEntity>& GetEntities();

        PhysicsWorld2D& Physics2D();
        const PhysicsWorld2D& Physics2D() const;
        PhysicsWorld3D& Physics3D();
        const PhysicsWorld3D& Physics3D() const;

        void SetPhysicsSettings(const PhysicsSettings& settings);
        const PhysicsSettings& GetPhysicsSettings() const;

        const std::vector<CollisionEvent2D>& GetCollisionEvents2D() const;
        const std::vector<CollisionEvent2D>& GetTriggerEvents2D() const;
        const std::vector<CollisionEvent3D>& GetCollisionEvents3D() const;
        const std::vector<CollisionEvent3D>& GetTriggerEvents3D() const;

        void SetSkybox(const Skybox& skybox);
        void ClearSkybox();
        const std::optional<Skybox>& GetSkybox() const;

        // --- Unity-style gameplay helpers (0.0.15) ---------------------------

        // Copies an entity and all of its children (Object.Instantiate). Attached
        // behaviours are created and receive Awake immediately.
        EntityId Instantiate(EntityId original, EntityId parent = InvalidEntityId);
        // Loads a .prefab file (same text format as a scene) and adds its
        // entities. Relative paths are resolved against the asset root first.
        EntityId InstantiatePrefab(const std::string& prefabPath, std::string* error = nullptr);
        // Writes an entity and its children to a .prefab file.
        bool SavePrefab(EntityId root, const std::string& path, std::string& error) const;

        // Object.Destroy: removes the entity and its children at the end of the
        // current frame, or after delaySeconds of scene time.
        void Destroy(EntityId id, float delaySeconds = 0.0f);
        // Removes the entity and its children now (calls OnDestroy first).
        void DestroyImmediate(EntityId id);
        bool IsPendingDestroy(EntityId id) const;

        bool IsActiveInHierarchy(EntityId id) const;
        void SetActive(EntityId id, bool active);

        SceneEntity* FindEntityWithTag(const std::string& tag);
        std::vector<EntityId> FindEntitiesWithTag(const std::string& tag) const;
        std::vector<EntityId> GetDescendants(EntityId id) const;

        // Asset root used by Load(); relative texture/audio/prefab paths use it.
        const std::string& GetAssetRoot() const;
        void SetAssetRoot(const std::string& assetRoot);
        std::string ResolveAssetPath(const std::string& relativePath) const;
        // Loads textures/models/animation frames referenced by one entity's
        // components (use after changing TexturePath or ModelPath at runtime).
        bool RefreshAssets(EntityId id, std::string* error = nullptr);

        // Converts window pixels (Input::GetMousePosition) to 2D world units
        // using the primary Camera2D. Without one, returns -1..1 coordinates.
        Vec2 ScreenToWorld2D(const Vec2& screenPixels) const;
        Vec2 WorldToScreen2D(const Vec2& worldPosition) const;

        // Calls Behaviour::OnGUI on every active behaviour.
        void RenderGUI(Graphics2D& graphics);

        BehaviourRuntime& GetBehaviourRuntime();

    private:
        void AttachEntityAssets(SceneEntity& entity, std::string& error);
        std::vector<EntityId> ImportEntities(const std::vector<SceneEntity>& source,
            EntityId newParent);
        void UpdateAnimators(float deltaTime);
        void UpdateUIButtons();
        void ProcessPendingDestroys(float deltaTime);
        const SceneEntity* FindPrimaryCamera2D() const;

    private:
        std::string SerializeToText() const;
        static bool LoadFromStream(std::istream& input, const std::string& label,
            const std::string& assetRoot, Scene& scene, std::string& error);
        static bool LoadFromFileSingle(const std::string& path,
            const std::string& assetRoot, Scene& scene, std::string& error);
        EntityId AllocateEntityId();
        bool WouldCreateCycle(EntityId child, EntityId parent) const;
        void RemoveChildLink(EntityId parent, EntityId child);
        void AttachLoadedAssets(const std::string& assetRoot, std::string& error);
        void EnsurePhysicsInitialized();
        void SyncSceneToPhysics();
        void SyncPhysicsToScene();

    private:
        std::string m_name;
        std::vector<SceneEntity> m_entities;
        EntityId m_nextEntityId = 1;
        bool m_started = false;
        PhysicsSettings m_physicsSettings;
        std::optional<Skybox> m_skybox;
        PhysicsWorld2D m_physics2D;
        PhysicsWorld3D m_physics3D;
        double m_physicsAccumulator = 0.0;
        std::string m_assetRoot;
        std::vector<std::pair<EntityId, float>> m_pendingDestroy;
        std::shared_ptr<BehaviourRuntime> m_behaviours;
    };
}
