#pragma once

#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Graphics2D.h"
#include "Scene.h"

// Unity-style scripting: GameObject handles and Behaviour (MonoBehaviour).
//
//   class Player : public Jevaing::Behaviour
//   {
//   public:
//       float Speed = 5.0f;
//       void Update(float dt) override
//       {
//           gameObject.Translate({ Jevaing::Input::GetAxis("Horizontal") * Speed * dt, 0, 0 });
//       }
//   };
//   JEVAING_BEHAVIOUR(Player)
//
// Attach Source/Player.cpp to an entity in the editor (or "script=Source/Player.cpp"
// in the .scene file) and the engine creates one Player per entity.
namespace Jevaing
{
    class Behaviour;
    class GameObject;

    // Maps a component type to its slot in SceneEntity, so GameObject can offer
    // GetComponent<T>() / AddComponent<T>() like Unity.
    template <typename T>
    struct ComponentSlot;

#define JEVAING_COMPONENT_SLOT(Type, Member) \
    template <> struct ComponentSlot<Type> \
    { \
        static std::optional<Type>& Get(SceneEntity& entity) { return entity.Member; } \
        static const std::optional<Type>& Get(const SceneEntity& entity) { return entity.Member; } \
    };

    JEVAING_COMPONENT_SLOT(CameraComponent, Camera)
    JEVAING_COMPONENT_SLOT(MeshRendererComponent, MeshRenderer)
    JEVAING_COMPONENT_SLOT(SpriteRenderer2DComponent, SpriteRenderer2D)
    JEVAING_COMPONENT_SLOT(CanvasComponent, Canvas)
    JEVAING_COMPONENT_SLOT(RectTransformComponent, RectTransform)
    JEVAING_COMPONENT_SLOT(UIImageComponent, UIImage)
    JEVAING_COMPONENT_SLOT(UITextComponent, UIText)
    JEVAING_COMPONENT_SLOT(UIButtonComponent, UIButton)
    JEVAING_COMPONENT_SLOT(RigidBody2DComponent, RigidBody2D)
    JEVAING_COMPONENT_SLOT(BoxCollider2DComponent, BoxCollider2D)
    JEVAING_COMPONENT_SLOT(CircleCollider2DComponent, CircleCollider2D)
    JEVAING_COMPONENT_SLOT(RigidBody3DComponent, RigidBody3D)
    JEVAING_COMPONENT_SLOT(BoxCollider3DComponent, BoxCollider3D)
    JEVAING_COMPONENT_SLOT(SphereCollider3DComponent, SphereCollider3D)
    JEVAING_COMPONENT_SLOT(CapsuleCollider3DComponent, CapsuleCollider3D)
    JEVAING_COMPONENT_SLOT(Camera2DComponent, Camera2D)
    JEVAING_COMPONENT_SLOT(LightComponent, Light)
    JEVAING_COMPONENT_SLOT(AudioSourceComponent, AudioSource)
    JEVAING_COMPONENT_SLOT(SpriteAnimatorComponent, SpriteAnimator)

#undef JEVAING_COMPONENT_SLOT

    // Lightweight handle to an entity (Unity's GameObject + Transform). It
    // stores the scene and id, so it stays valid when other entities are added.
    class GameObject
    {
    public:
        GameObject() = default;
        GameObject(Scene* scene, EntityId id) : m_scene(scene), m_id(id) {}

        bool IsValid() const;
        explicit operator bool() const { return IsValid(); }
        bool operator==(const GameObject& other) const { return m_scene == other.m_scene && m_id == other.m_id; }
        bool operator!=(const GameObject& other) const { return !(*this == other); }

        EntityId GetId() const { return m_id; }
        Scene* GetScene() const { return m_scene; }
        // Raw data. The pointer is invalidated when entities are created or destroyed.
        SceneEntity* GetEntity() const;

        std::string GetName() const;
        void SetName(const std::string& name);
        std::string GetTag() const;
        void SetTag(const std::string& tag);
        bool CompareTag(const std::string& tag) const;
        int GetLayer() const;
        void SetLayer(int layer);

        bool IsActiveSelf() const;
        bool IsActiveInHierarchy() const;
        void SetActive(bool active);

        // --- Transform --------------------------------------------------------
        // World position (transform.position).
        Vec3 GetPosition() const;
        void SetPosition(const Vec3& worldPosition);
        // Local position relative to the parent (transform.localPosition).
        Vec3 GetLocalPosition() const;
        void SetLocalPosition(const Vec3& localPosition);
        // Local rotation in radians (X pitch, Y yaw, Z roll).
        Vec3 GetRotation() const;
        void SetRotation(const Vec3& radians);
        // Local rotation in degrees (transform.localEulerAngles).
        Vec3 GetEulerAngles() const;
        void SetEulerAngles(const Vec3& degrees);
        Vec3 GetScale() const;
        void SetScale(const Vec3& scale);

        // Moves in world space (transform.Translate with Space.World).
        void Translate(const Vec3& delta);
        void Translate(float x, float y, float z = 0.0f) { Translate(Vec3{ x, y, z }); }
        // Adds to the local rotation, in radians.
        void Rotate(const Vec3& radians);
        void RotateDegrees(const Vec3& degrees);
        // Turns the object so its forward (+Z) axis points at a world position.
        void LookAt(const Vec3& worldTarget);
        Vec3 Forward() const;
        Vec3 Right() const;
        Vec3 Up() const;

        // 2D shortcuts (X/Y of the position, Z rotation in radians).
        Vec2 GetPosition2D() const;
        void SetPosition2D(const Vec2& position);
        float GetRotation2D() const;
        void SetRotation2D(float radians);

        // --- Hierarchy ----------------------------------------------------------
        GameObject GetParent() const;
        void SetParent(const GameObject& parent);
        void ClearParent();
        std::vector<GameObject> GetChildren() const;
        GameObject FindChild(const std::string& name) const;

        // --- Components ---------------------------------------------------------
        template <typename T>
        T* GetComponent() const
        {
            SceneEntity* entity = GetEntity();
            if (!entity) return nullptr;
            auto& slot = ComponentSlot<T>::Get(*entity);
            return slot ? &*slot : nullptr;
        }

        template <typename T>
        bool HasComponent() const { return GetComponent<T>() != nullptr; }

        // Adds the component (or returns the existing one). Returns nullptr only
        // when the GameObject is invalid.
        template <typename T>
        T* AddComponent()
        {
            SceneEntity* entity = GetEntity();
            if (!entity) return nullptr;
            auto& slot = ComponentSlot<T>::Get(*entity);
            if (!slot) slot.emplace();
            return &*slot;
        }

        template <typename T>
        void RemoveComponent()
        {
            if (SceneEntity* entity = GetEntity()) ComponentSlot<T>::Get(*entity).reset();
        }

        // --- Behaviours ---------------------------------------------------------
        template <typename B>
        B* GetBehaviour() const
        {
            for (Behaviour* behaviour : GetBehaviours())
                if (B* typed = dynamic_cast<B*>(behaviour)) return typed;
            return nullptr;
        }

        template <typename B, typename... Args>
        B* AddBehaviour(Args&&... args)
        {
            auto created = std::make_unique<B>(std::forward<Args>(args)...);
            B* raw = created.get();
            return AttachBehaviour(std::move(created)) ? raw : nullptr;
        }

        std::vector<Behaviour*> GetBehaviours() const;
        bool AttachBehaviour(std::unique_ptr<Behaviour> behaviour);

        // --- Physics shortcuts (need a RigidBody2D / RigidBody3D) ---------------
        void SetVelocity2D(const Vec2& velocity);
        Vec2 GetVelocity2D() const;
        void AddForce2D(const Vec2& force);
        void AddImpulse2D(const Vec2& impulse);
        void SetVelocity(const Vec3& velocity);
        Vec3 GetVelocity() const;
        void AddForce(const Vec3& force);
        void AddImpulse(const Vec3& impulse);

        // --- Sprites, animation and audio ---------------------------------------
        // Sets SpriteRenderer2D's texture from a path under Assets.
        bool SetSprite(const std::string& assetPath);
        void SetSpriteColor(const Color& color);
        void PlayAnimation();
        void StopAnimation();
        void PlayAudio();
        void StopAudio();

        // Object.Destroy(gameObject, delay).
        void Destroy(float delaySeconds = 0.0f);

    private:
        Scene* m_scene = nullptr;
        EntityId m_id = InvalidEntityId;
    };

    struct Collision2D
    {
        GameObject Other;
        Vec2 Point = {};
        Vec2 Normal = {};
    };

    struct Collision3D
    {
        GameObject Other;
        Vec3 Point = {};
        Vec3 Normal = {};
    };

    // Base class for gameplay scripts (Unity's MonoBehaviour). Override the
    // callbacks you need. All times are in seconds, already scaled by
    // Time::TimeScale().
    class Behaviour
    {
    public:
        virtual ~Behaviour() = default;

        // Disabled behaviours receive no Update/FixedUpdate/LateUpdate/OnGUI.
        bool Enabled = true;

        virtual void Awake() {}
        virtual void OnEnable() {}
        virtual void Start() {}
        virtual void Update(float /*deltaTime*/) {}
        virtual void FixedUpdate(float /*fixedDeltaTime*/) {}
        virtual void LateUpdate(float /*deltaTime*/) {}
        virtual void OnDisable() {}
        virtual void OnDestroy() {}

        // Immediate-mode HUD drawn on top of the scene. Coordinates are -1..1
        // (0,0 is the centre of the window, +Y is up).
        virtual void OnGUI(Graphics2D& /*gui*/) {}

        virtual void OnCollisionEnter2D(const Collision2D& /*collision*/) {}
        virtual void OnCollisionExit2D(const Collision2D& /*collision*/) {}
        virtual void OnTriggerEnter2D(const GameObject& /*other*/) {}
        virtual void OnTriggerExit2D(const GameObject& /*other*/) {}
        virtual void OnCollisionEnter(const Collision3D& /*collision*/) {}
        virtual void OnCollisionExit(const Collision3D& /*collision*/) {}
        virtual void OnTriggerEnter(const GameObject& /*other*/) {}
        virtual void OnTriggerExit(const GameObject& /*other*/) {}

        // Called when a UIButton on this entity is clicked.
        virtual void OnClick() {}

        GameObject& GetGameObject() { return gameObject; }
        const GameObject& GetGameObject() const { return gameObject; }
        Scene& GetScene() const { return *gameObject.GetScene(); }

        template <typename T>
        T* GetComponent() const { return gameObject.GetComponent<T>(); }
        template <typename T>
        T* AddComponent() { return gameObject.AddComponent<T>(); }
        template <typename B>
        B* GetBehaviour() const { return gameObject.GetBehaviour<B>(); }

        // --- Object / GameObject statics -------------------------------------
        GameObject Instantiate(const GameObject& original) const;
        GameObject Instantiate(const GameObject& original, const Vec3& position) const;
        GameObject Instantiate(const std::string& prefabPath) const;
        GameObject Instantiate(const std::string& prefabPath, const Vec3& position) const;
        GameObject CreateGameObject(const std::string& name) const;
        void Destroy(const GameObject& target, float delaySeconds = 0.0f) const;
        GameObject Find(const std::string& name) const;
        GameObject FindWithTag(const std::string& tag) const;
        std::vector<GameObject> FindGameObjectsWithTag(const std::string& tag) const;

        template <typename B>
        B* FindObjectOfType() const
        {
            for (Behaviour* behaviour : FindAllBehaviours())
                if (B* typed = dynamic_cast<B*>(behaviour)) return typed;
            return nullptr;
        }

        template <typename B>
        std::vector<B*> FindObjectsOfType() const
        {
            std::vector<B*> result;
            for (Behaviour* behaviour : FindAllBehaviours())
                if (B* typed = dynamic_cast<B*>(behaviour)) result.push_back(typed);
            return result;
        }

        // --- Timers (MonoBehaviour.Invoke / InvokeRepeating) ------------------
        void Invoke(std::function<void()> action, float delaySeconds);
        void InvokeRepeating(std::function<void()> action, float delaySeconds,
            float repeatRateSeconds);
        void CancelInvoke();

    protected:
        // The entity this behaviour is attached to (Unity's `gameObject`).
        GameObject gameObject;

    private:
        std::vector<Behaviour*> FindAllBehaviours() const;
        friend class BehaviourRuntime;
    };

    using BehaviourFactory = std::unique_ptr<Behaviour> (*)();

    // Registers a behaviour type for a script source file. sourceFile can be a
    // project-relative path ("Source/Player.cpp") or __FILE__.
    bool RegisterBehaviour(const std::string& sourceFile, BehaviourFactory factory,
        const std::string& typeName);
    // Factories registered for a scene script path such as "Source/Player.cpp".
    std::vector<BehaviourFactory> FindBehaviourFactories(const std::string& scriptPath);
    bool IsBehaviourRegistered(const std::string& scriptPath);

    // --- Script properties (0.0.15) --------------------------------------
    // JEVAING_FIELD exposes a Behaviour field to the Inspector and the
    // .scene file (Unity's "public fields show up in the Inspector"),
    // without a live script instance to read in Edit mode: the editor reads
    // and writes the serialized value directly, and it is applied to the
    // real field right after the Behaviour is constructed, before Awake().
    // Only float, int and bool fields are supported for now.
    enum class ScriptFieldType { Float, Int, Bool };

    struct ScriptFieldDescriptor
    {
        std::string Name;
        ScriptFieldType Type = ScriptFieldType::Float;
        std::function<std::string(const Behaviour&)> GetAsString;
        std::function<void(Behaviour&, const std::string&)> SetFromString;
    };

    // Called by JEVAING_FIELD; not meant to be called directly.
    void RegisterBehaviourFieldDescriptor(const std::string& sourceFile, ScriptFieldDescriptor descriptor);
    // Reflected fields registered for a scene script path such as "Source/Player.cpp".
    std::vector<ScriptFieldDescriptor> FindBehaviourFields(const std::string& scriptPath);

    namespace Detail
    {
        template <typename T> struct ScriptFieldTypeOf;
        template <> struct ScriptFieldTypeOf<float> { static constexpr ScriptFieldType Value = ScriptFieldType::Float; };
        template <> struct ScriptFieldTypeOf<int> { static constexpr ScriptFieldType Value = ScriptFieldType::Int; };
        template <> struct ScriptFieldTypeOf<bool> { static constexpr ScriptFieldType Value = ScriptFieldType::Bool; };

        inline std::string ScriptFieldToString(float value) { return std::to_string(value); }
        inline std::string ScriptFieldToString(int value) { return std::to_string(value); }
        inline std::string ScriptFieldToString(bool value) { return value ? "true" : "false"; }

        // No exceptions: malformed/hand-edited values leave the field at
        // its current (default-constructed) value instead of crashing.
        inline void ScriptFieldFromString(const std::string& text, float& out)
        {
            char* end = nullptr;
            const float parsed = std::strtof(text.c_str(), &end);
            if (end != text.c_str()) out = parsed;
        }
        inline void ScriptFieldFromString(const std::string& text, int& out)
        {
            char* end = nullptr;
            const long parsed = std::strtol(text.c_str(), &end, 10);
            if (end != text.c_str()) out = static_cast<int>(parsed);
        }
        inline void ScriptFieldFromString(const std::string& text, bool& out)
        {
            out = (text == "true" || text == "1");
        }
    }

    template <typename Owner, typename FieldT>
    bool RegisterBehaviourField(const std::string& sourceFile, const char* fieldName, FieldT Owner::* member)
    {
        static_assert(std::is_same_v<FieldT, float> || std::is_same_v<FieldT, int> || std::is_same_v<FieldT, bool>,
            "JEVAING_FIELD only supports float, int and bool fields for now.");
        ScriptFieldDescriptor descriptor;
        descriptor.Name = fieldName;
        descriptor.Type = Detail::ScriptFieldTypeOf<FieldT>::Value;
        descriptor.GetAsString = [member](const Behaviour& instance) -> std::string
        {
            return Detail::ScriptFieldToString(static_cast<const Owner&>(instance).*member);
        };
        descriptor.SetFromString = [member](Behaviour& instance, const std::string& text)
        {
            FieldT parsed = static_cast<const Owner&>(instance).*member;
            Detail::ScriptFieldFromString(text, parsed);
            static_cast<Owner&>(instance).*member = parsed;
        };
        RegisterBehaviourFieldDescriptor(sourceFile, std::move(descriptor));
        return true;
    }
}

#define JEVAING_DETAIL_CONCAT_INNER(a, b) a##b
#define JEVAING_DETAIL_CONCAT(a, b) JEVAING_DETAIL_CONCAT_INNER(a, b)

// Registers a Behaviour subclass for the .cpp file it is written in. Put it in
// the same .cpp file that you attach to entities.
#define JEVAING_BEHAVIOUR(Type) \
    static const bool JEVAING_DETAIL_CONCAT(jevaingBehaviourRegistration_, __LINE__) = \
        ::Jevaing::RegisterBehaviour(__FILE__, \
            []() -> std::unique_ptr<::Jevaing::Behaviour> { return std::make_unique<Type>(); }, \
            #Type);

// Same as JEVAING_BEHAVIOUR but with an explicit project-relative script path.
#define JEVAING_BEHAVIOUR_AT(Type, ScriptPath) \
    static const bool JEVAING_DETAIL_CONCAT(jevaingBehaviourRegistration_, __LINE__) = \
        ::Jevaing::RegisterBehaviour(ScriptPath, \
            []() -> std::unique_ptr<::Jevaing::Behaviour> { return std::make_unique<Type>(); }, \
            #Type);

// Exposes a Behaviour field (float, int or bool) to the Inspector and the
// .scene file, like Unity's public fields. Put it in the same .cpp file as
// JEVAING_BEHAVIOUR(Type), after it:
//
//   class Player : public Jevaing::Behaviour
//   {
//   public:
//       float Speed = 5.0f;
//       ...
//   };
//   JEVAING_BEHAVIOUR(Player)
//   JEVAING_FIELD(Player, Speed)
#define JEVAING_FIELD(Type, FieldName) \
    static const bool JEVAING_DETAIL_CONCAT(jevaingFieldRegistration_, __LINE__) = \
        ::Jevaing::RegisterBehaviourField(__FILE__, #FieldName, &Type::FieldName);

// Same as JEVAING_FIELD but with an explicit project-relative script path;
// use it alongside JEVAING_BEHAVIOUR_AT.
#define JEVAING_FIELD_AT(Type, FieldName, ScriptPath) \
    static const bool JEVAING_DETAIL_CONCAT(jevaingFieldRegistration_, __LINE__) = \
        ::Jevaing::RegisterBehaviourField(ScriptPath, #FieldName, &Type::FieldName);
