#include "BehaviourRuntime.h"

#include <Jevaing/Audio.h>
#include <Jevaing/Mathf.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <string>
#include <unordered_map>

#include "Logger.h"

namespace Jevaing
{
    // ---------------------------------------------------------------------
    // Registry
    // ---------------------------------------------------------------------
    namespace
    {
        struct Registration
        {
            std::string NormalizedFile;
            std::string Stem;
            std::string TypeName;
            BehaviourFactory Factory = nullptr;
        };

        std::vector<Registration>& Registrations()
        {
            static std::vector<Registration> registrations;
            return registrations;
        }

        std::string NormalizePath(std::string path)
        {
            std::replace(path.begin(), path.end(), '\\', '/');
            std::transform(path.begin(), path.end(), path.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            while (path.rfind("./", 0) == 0) path.erase(0, 2);
            return path;
        }

        bool EndsWithPath(const std::string& file, const std::string& relative)
        {
            if (relative.empty() || file.size() < relative.size()) return false;
            if (file.compare(file.size() - relative.size(), relative.size(), relative) != 0)
                return false;
            return file.size() == relative.size() || file[file.size() - relative.size() - 1] == '/';
        }

        std::string LowerStem(const std::string& path)
        {
            return NormalizePath(std::filesystem::path(path).stem().string());
        }
    }

    bool RegisterBehaviour(const std::string& sourceFile, BehaviourFactory factory,
        const std::string& typeName)
    {
        if (sourceFile.empty() || !factory) return false;
        Registration registration;
        registration.NormalizedFile = NormalizePath(sourceFile);
        registration.Stem = LowerStem(sourceFile);
        std::string type = typeName;
        const std::size_t scope = type.rfind("::");
        if (scope != std::string::npos) type = type.substr(scope + 2);
        registration.TypeName = NormalizePath(type);
        registration.Factory = factory;
        Registrations().push_back(std::move(registration));
        return true;
    }

    std::vector<BehaviourFactory> FindBehaviourFactories(const std::string& scriptPath)
    {
        const std::string wanted = NormalizePath(scriptPath);
        std::vector<const Registration*> matches;
        for (const Registration& registration : Registrations())
            if (EndsWithPath(registration.NormalizedFile, wanted))
                matches.push_back(&registration);

        // A file may hold helper behaviours; prefer the class named like the file.
        const std::string stem = LowerStem(scriptPath);
        std::vector<BehaviourFactory> preferred;
        for (const Registration* match : matches)
            if (match->TypeName == stem) preferred.push_back(match->Factory);
        if (!preferred.empty()) return preferred;

        std::vector<BehaviourFactory> all;
        for (const Registration* match : matches) all.push_back(match->Factory);
        return all;
    }

    bool IsBehaviourRegistered(const std::string& scriptPath)
    {
        return !FindBehaviourFactories(scriptPath).empty();
    }

    // ---------------------------------------------------------------------
    // Script property reflection (0.0.15)
    // ---------------------------------------------------------------------
    namespace
    {
        struct FieldRegistration
        {
            std::string NormalizedFile;
            ScriptFieldDescriptor Descriptor;
        };

        std::vector<FieldRegistration>& FieldRegistrations()
        {
            static std::vector<FieldRegistration> registrations;
            return registrations;
        }
    }

    void RegisterBehaviourFieldDescriptor(const std::string& sourceFile, ScriptFieldDescriptor descriptor)
    {
        if (sourceFile.empty()) return;
        FieldRegistration registration;
        registration.NormalizedFile = NormalizePath(sourceFile);
        registration.Descriptor = std::move(descriptor);
        FieldRegistrations().push_back(std::move(registration));
    }

    std::vector<ScriptFieldDescriptor> FindBehaviourFields(const std::string& scriptPath)
    {
        const std::string wanted = NormalizePath(scriptPath);
        std::vector<ScriptFieldDescriptor> result;
        for (const FieldRegistration& registration : FieldRegistrations())
            if (EndsWithPath(registration.NormalizedFile, wanted))
                result.push_back(registration.Descriptor);
        return result;
    }

    namespace
    {
        // Applies the entity's saved field overrides for this script path to
        // a freshly constructed Behaviour instance, before Awake() runs.
        void ApplyScriptFieldOverrides(Behaviour& instance, const SceneEntity& entity, const std::string& scriptPath)
        {
            if (entity.ScriptFieldValues.empty()) return;
            const std::vector<ScriptFieldDescriptor> descriptors = FindBehaviourFields(scriptPath);
            if (descriptors.empty()) return;
            for (const ScriptFieldValue& value : entity.ScriptFieldValues)
            {
                if (value.ScriptPath != scriptPath) continue;
                for (const ScriptFieldDescriptor& descriptor : descriptors)
                {
                    if (descriptor.Name != value.FieldName) continue;
                    if (descriptor.SetFromString) descriptor.SetFromString(instance, value.Value);
                    break;
                }
            }
        }
    }

    // ---------------------------------------------------------------------
    // BehaviourRuntime
    // ---------------------------------------------------------------------
    BehaviourRuntime::~BehaviourRuntime()
    {
        // The scene is being destroyed; destructors run without callbacks.
        m_timers.clear();
        m_entries.clear();
    }

    void BehaviourRuntime::Bind(Scene& scene)
    {
        for (auto& entry : m_entries)
            if (entry->Instance && entry->Instance->gameObject.GetScene() != &scene)
                entry->Instance->gameObject = GameObject(&scene, entry->Entity);
    }

    bool BehaviourRuntime::IsRunnable(const Entry& entry) const
    {
        return !entry.Destroyed && entry.Instance && entry.WasEnabled;
    }

    void BehaviourRuntime::UpdateActivation(Scene& scene, Entry& entry)
    {
        if (entry.Destroyed || !entry.Instance) return;
        const bool activeObject = scene.IsActiveInHierarchy(entry.Entity);
        if (!entry.Awoken)
        {
            if (!activeObject) return;
            entry.Awoken = true;
            entry.Instance->Awake();
            if (entry.Destroyed) return;
        }
        const bool shouldBeEnabled = activeObject && entry.Instance->Enabled;
        if (shouldBeEnabled && !entry.WasEnabled)
        {
            entry.WasEnabled = true;
            entry.Instance->OnEnable();
        }
        else if (!shouldBeEnabled && entry.WasEnabled)
        {
            entry.WasEnabled = false;
            entry.Instance->OnDisable();
        }
    }

    void BehaviourRuntime::SyncEntity(Scene& scene, EntityId entityId)
    {
        const SceneEntity* entity = scene.FindEntity(entityId);
        if (!entity)
        {
            OnEntityDestroyed(entityId);
            return;
        }
        const std::vector<std::string> scripts = entity->Scripts;
        for (const std::string& script : scripts)
        {
            const bool known = std::any_of(m_entries.begin(), m_entries.end(), [&](const auto& entry)
            {
                return !entry->Destroyed && entry->Entity == entityId && entry->ScriptPath == script;
            });
            if (known) continue;
            const std::vector<BehaviourFactory> factories = FindBehaviourFactories(script);
            if (factories.empty())
            {
                // Placeholder: legacy RegisterScript callback or not compiled in.
                auto placeholder = std::make_unique<Entry>();
                placeholder->Entity = entityId;
                placeholder->ScriptPath = script;
                m_entries.push_back(std::move(placeholder));
                continue;
            }
            for (BehaviourFactory factory : factories)
            {
                std::unique_ptr<Behaviour> instance = factory();
                ApplyScriptFieldOverrides(*instance, *entity, script);
                Attach(scene, entityId, std::move(instance), script);
            }
        }

        // Script detached in the editor or by code.
        for (std::size_t index = 0; index < m_entries.size(); ++index)
        {
            Entry& entry = *m_entries[index];
            if (entry.Destroyed || entry.Entity != entityId || entry.ScriptPath.empty()) continue;
            const SceneEntity* current = scene.FindEntity(entityId);
            if (!current || std::find(current->Scripts.begin(), current->Scripts.end(),
                entry.ScriptPath) == current->Scripts.end())
            {
                entry.Destroyed = true;
                if (entry.Instance)
                {
                    CancelTimers(entry.Instance.get());
                    if (entry.WasEnabled) entry.Instance->OnDisable();
                    if (entry.Awoken) entry.Instance->OnDestroy();
                }
            }
        }

        for (std::size_t index = 0; index < m_entries.size(); ++index)
            if (m_entries[index]->Entity == entityId)
                UpdateActivation(scene, *m_entries[index]);
    }

    void BehaviourRuntime::Sync(Scene& scene)
    {
        Bind(scene);
        std::vector<EntityId> ids;
        ids.reserve(scene.GetEntities().size());
        for (const SceneEntity& entity : scene.GetEntities()) ids.push_back(entity.Id);

        // Entities removed with the legacy Scene::DestroyEntity.
        for (std::size_t index = 0; index < m_entries.size(); ++index)
        {
            Entry& entry = *m_entries[index];
            if (!entry.Destroyed && !scene.FindEntity(entry.Entity))
                OnEntityDestroyed(entry.Entity);
        }

        for (EntityId id : ids)
        {
            const SceneEntity* entity = scene.FindEntity(id);
            if (!entity) continue;
            bool needsSync = false;
            for (const std::string& script : entity->Scripts)
            {
                const bool known = std::any_of(m_entries.begin(), m_entries.end(), [&](const auto& entry)
                {
                    return !entry->Destroyed && entry->Entity == id && entry->ScriptPath == script;
                });
                if (!known) { needsSync = true; break; }
            }
            if (!needsSync)
            {
                const std::size_t attached = static_cast<std::size_t>(std::count_if(
                    m_entries.begin(), m_entries.end(), [&](const auto& entry)
                    {
                        return !entry->Destroyed && entry->Entity == id && !entry->ScriptPath.empty();
                    }));
                needsSync = attached > entity->Scripts.size();
            }
            if (needsSync) SyncEntity(scene, id);
        }

        for (std::size_t index = 0; index < m_entries.size(); ++index)
            UpdateActivation(scene, *m_entries[index]);
    }

    bool BehaviourRuntime::Attach(Scene& scene, EntityId entity,
        std::unique_ptr<Behaviour> behaviour, const std::string& scriptPath)
    {
        if (!behaviour || !scene.FindEntity(entity)) return false;
        behaviour->gameObject = GameObject(&scene, entity);
        auto entry = std::make_unique<Entry>();
        entry->Entity = entity;
        entry->ScriptPath = scriptPath;
        entry->Instance = std::move(behaviour);
        Entry& stored = *entry;
        m_entries.push_back(std::move(entry));
        // Like Unity's AddComponent / Instantiate: Awake runs immediately.
        UpdateActivation(scene, stored);
        return true;
    }

    std::vector<Behaviour*> BehaviourRuntime::Get(EntityId entity) const
    {
        std::vector<Behaviour*> result;
        for (const auto& entry : m_entries)
            if (!entry->Destroyed && entry->Instance && entry->Entity == entity)
                result.push_back(entry->Instance.get());
        return result;
    }

    std::vector<Behaviour*> BehaviourRuntime::All() const
    {
        std::vector<Behaviour*> result;
        for (const auto& entry : m_entries)
            if (!entry->Destroyed && entry->Instance)
                result.push_back(entry->Instance.get());
        return result;
    }

    template <typename Function>
    void BehaviourRuntime::ForEachRunnable(Scene& scene, Function function)
    {
        ++m_iterationDepth;
        const std::size_t count = m_entries.size();
        for (std::size_t index = 0; index < count && index < m_entries.size(); ++index)
        {
            Entry& entry = *m_entries[index];
            if (!IsRunnable(entry) || !scene.FindEntity(entry.Entity)) continue;
            function(entry);
        }
        --m_iterationDepth;
    }

    void BehaviourRuntime::Update(Scene& scene, float deltaTime)
    {
        ForEachRunnable(scene, [&](Entry& entry)
        {
            if (!entry.Started)
            {
                entry.Started = true;
                entry.Instance->Start();
                if (!IsRunnable(entry)) return;
            }
            entry.Instance->Update(deltaTime);
        });
    }

    void BehaviourRuntime::FixedUpdate(Scene& scene, float fixedDeltaTime)
    {
        ForEachRunnable(scene, [&](Entry& entry)
        {
            if (entry.Started) entry.Instance->FixedUpdate(fixedDeltaTime);
        });
    }

    void BehaviourRuntime::LateUpdate(Scene& scene, float deltaTime)
    {
        ForEachRunnable(scene, [&](Entry& entry)
        {
            if (entry.Started) entry.Instance->LateUpdate(deltaTime);
        });
    }

    void BehaviourRuntime::GUI(Scene& scene, Graphics2D& graphics)
    {
        Bind(scene);
        ForEachRunnable(scene, [&](Entry& entry) { entry.Instance->OnGUI(graphics); });
    }

    void BehaviourRuntime::DispatchPhysics2D(Scene& scene,
        const std::vector<CollisionEvent2D>& collisions,
        const std::vector<CollisionEvent2D>& triggers)
    {
        // Copies: callbacks may destroy entities and change the physics world.
        const std::vector<CollisionEvent2D> collisionCopy = collisions;
        const std::vector<CollisionEvent2D> triggerCopy = triggers;
        auto send = [&](EntityId target, auto&& callback)
        {
            ++m_iterationDepth;
            const std::size_t count = m_entries.size();
            for (std::size_t index = 0; index < count && index < m_entries.size(); ++index)
            {
                Entry& entry = *m_entries[index];
                if (entry.Entity == target && IsRunnable(entry)) callback(*entry.Instance);
            }
            --m_iterationDepth;
        };
        for (const CollisionEvent2D& event : collisionCopy)
        {
            const bool enter = event.Type == PhysicsEventType::Enter;
            Collision2D forA{ GameObject(&scene, event.EntityB), event.Point, event.Normal };
            Collision2D forB{ GameObject(&scene, event.EntityA), event.Point, -event.Normal };
            send(event.EntityA, [&](Behaviour& b) { enter ? b.OnCollisionEnter2D(forA) : b.OnCollisionExit2D(forA); });
            send(event.EntityB, [&](Behaviour& b) { enter ? b.OnCollisionEnter2D(forB) : b.OnCollisionExit2D(forB); });
        }
        for (const CollisionEvent2D& event : triggerCopy)
        {
            const bool enter = event.Type == PhysicsEventType::Enter;
            const GameObject a(&scene, event.EntityA);
            const GameObject b(&scene, event.EntityB);
            send(event.EntityA, [&](Behaviour& target) { enter ? target.OnTriggerEnter2D(b) : target.OnTriggerExit2D(b); });
            send(event.EntityB, [&](Behaviour& target) { enter ? target.OnTriggerEnter2D(a) : target.OnTriggerExit2D(a); });
        }
    }

    void BehaviourRuntime::DispatchPhysics3D(Scene& scene,
        const std::vector<CollisionEvent3D>& collisions,
        const std::vector<CollisionEvent3D>& triggers)
    {
        const std::vector<CollisionEvent3D> collisionCopy = collisions;
        const std::vector<CollisionEvent3D> triggerCopy = triggers;
        auto send = [&](EntityId target, auto&& callback)
        {
            ++m_iterationDepth;
            const std::size_t count = m_entries.size();
            for (std::size_t index = 0; index < count && index < m_entries.size(); ++index)
            {
                Entry& entry = *m_entries[index];
                if (entry.Entity == target && IsRunnable(entry)) callback(*entry.Instance);
            }
            --m_iterationDepth;
        };
        for (const CollisionEvent3D& event : collisionCopy)
        {
            const bool enter = event.Type == PhysicsEventType::Enter;
            Collision3D forA{ GameObject(&scene, event.EntityB), event.Point, event.Normal };
            Collision3D forB{ GameObject(&scene, event.EntityA), event.Point, -event.Normal };
            send(event.EntityA, [&](Behaviour& b) { enter ? b.OnCollisionEnter(forA) : b.OnCollisionExit(forA); });
            send(event.EntityB, [&](Behaviour& b) { enter ? b.OnCollisionEnter(forB) : b.OnCollisionExit(forB); });
        }
        for (const CollisionEvent3D& event : triggerCopy)
        {
            const bool enter = event.Type == PhysicsEventType::Enter;
            const GameObject a(&scene, event.EntityA);
            const GameObject b(&scene, event.EntityB);
            send(event.EntityA, [&](Behaviour& target) { enter ? target.OnTriggerEnter(b) : target.OnTriggerExit(b); });
            send(event.EntityB, [&](Behaviour& target) { enter ? target.OnTriggerEnter(a) : target.OnTriggerExit(a); });
        }
    }

    void BehaviourRuntime::DispatchClick(EntityId entity)
    {
        ++m_iterationDepth;
        const std::size_t count = m_entries.size();
        for (std::size_t index = 0; index < count && index < m_entries.size(); ++index)
        {
            Entry& entry = *m_entries[index];
            if (entry.Entity == entity && IsRunnable(entry)) entry.Instance->OnClick();
        }
        --m_iterationDepth;
    }

    void BehaviourRuntime::OnEntityDestroyed(EntityId entity)
    {
        for (std::size_t index = 0; index < m_entries.size(); ++index)
        {
            Entry& entry = *m_entries[index];
            if (entry.Destroyed || entry.Entity != entity) continue;
            entry.Destroyed = true;
            if (!entry.Instance) continue;
            CancelTimers(entry.Instance.get());
            if (entry.WasEnabled)
            {
                entry.WasEnabled = false;
                entry.Instance->OnDisable();
            }
            if (entry.Awoken) entry.Instance->OnDestroy();
        }
    }

    void BehaviourRuntime::DestroyAll()
    {
        for (std::size_t index = 0; index < m_entries.size(); ++index)
        {
            Entry& entry = *m_entries[index];
            if (!entry.Destroyed) OnEntityDestroyed(entry.Entity);
        }
        m_timers.clear();
        Compact();
    }

    void BehaviourRuntime::AddTimer(Behaviour* owner, std::function<void()> action,
        float delay, float repeat)
    {
        if (!action) return;
        Timer timer;
        timer.Owner = owner;
        timer.Action = std::move(action);
        timer.Remaining = std::max(0.0f, delay);
        timer.Repeat = repeat;
        m_timers.push_back(std::move(timer));
    }

    void BehaviourRuntime::CancelTimers(Behaviour* owner)
    {
        for (Timer& timer : m_timers)
            if (timer.Owner == owner) timer.Cancelled = true;
    }

    void BehaviourRuntime::UpdateTimers(float deltaTime)
    {
        const std::size_t count = m_timers.size();
        for (std::size_t index = 0; index < count && index < m_timers.size(); ++index)
        {
            if (m_timers[index].Cancelled) continue;
            m_timers[index].Remaining -= deltaTime;
            if (m_timers[index].Remaining > 0.0f) continue;
            const std::function<void()> action = m_timers[index].Action;
            if (m_timers[index].Repeat > 0.0f)
                m_timers[index].Remaining += m_timers[index].Repeat;
            else
                m_timers[index].Cancelled = true;
            action();
        }
        m_timers.erase(std::remove_if(m_timers.begin(), m_timers.end(),
            [](const Timer& timer) { return timer.Cancelled; }), m_timers.end());
    }

    void BehaviourRuntime::Compact()
    {
        if (m_iterationDepth > 0) return;
        m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(),
            [](const std::unique_ptr<Entry>& entry) { return entry->Destroyed; }), m_entries.end());
    }

    // ---------------------------------------------------------------------
    // GameObject
    // ---------------------------------------------------------------------
    namespace
    {
        Mat4 RotationMatrix(const Vec3& rotation)
        {
            return Mat4::RotationX(rotation.X) * Mat4::RotationY(rotation.Y) * Mat4::RotationZ(rotation.Z);
        }

        // World matrix of an entity: local * parent * grandparent ... (row vectors).
        Mat4 WorldMatrix(const Scene& scene, EntityId id)
        {
            Mat4 result = Mat4::Identity();
            const SceneEntity* current = scene.FindEntity(id);
            std::size_t guard = 0;
            while (current && guard++ <= scene.GetEntities().size())
            {
                result = result * current->Transform.LocalTransform.ToMatrix();
                current = current->Parent == InvalidEntityId ? nullptr : scene.FindEntity(current->Parent);
            }
            return result;
        }

        Vec3 WorldRotation(const Scene& scene, EntityId id)
        {
            return scene.GetWorldTransform(id).Rotation;
        }

        // Dynamic bodies own their transform; moving them from code teleports
        // the physics body too, like assigning transform.position in Unity.
        void TeleportBody(Scene& scene, EntityId id)
        {
            const SceneEntity* entity = scene.FindEntity(id);
            if (!entity) return;
            const Scene& constScene = scene;
            const Transform world = scene.GetWorldTransform(id);
            if (constScene.Physics2D().HasBody(id))
                scene.Physics2D().SetBodyTransform(id, world);
            if (constScene.Physics3D().HasBody(id))
                scene.Physics3D().SetBodyTransform(id, world);
        }
    }

    bool GameObject::IsValid() const
    {
        return m_scene && m_id != InvalidEntityId && m_scene->FindEntity(m_id) &&
            !m_scene->IsPendingDestroy(m_id);
    }

    SceneEntity* GameObject::GetEntity() const
    {
        return m_scene ? m_scene->FindEntity(m_id) : nullptr;
    }

    std::string GameObject::GetName() const
    {
        const SceneEntity* entity = GetEntity();
        return entity ? entity->Name : std::string{};
    }

    void GameObject::SetName(const std::string& name)
    {
        if (SceneEntity* entity = GetEntity()) entity->Name = name;
    }

    std::string GameObject::GetTag() const
    {
        const SceneEntity* entity = GetEntity();
        return entity ? entity->Tag : std::string{};
    }

    void GameObject::SetTag(const std::string& tag)
    {
        if (SceneEntity* entity = GetEntity()) entity->Tag = tag;
    }

    bool GameObject::CompareTag(const std::string& tag) const
    {
        const SceneEntity* entity = GetEntity();
        return entity && entity->Tag == tag;
    }

    int GameObject::GetLayer() const
    {
        const SceneEntity* entity = GetEntity();
        return entity ? entity->Layer : 0;
    }

    void GameObject::SetLayer(int layer)
    {
        if (SceneEntity* entity = GetEntity()) entity->Layer = layer;
    }

    bool GameObject::IsActiveSelf() const
    {
        const SceneEntity* entity = GetEntity();
        return entity && entity->Active;
    }

    bool GameObject::IsActiveInHierarchy() const
    {
        return m_scene && m_scene->IsActiveInHierarchy(m_id);
    }

    void GameObject::SetActive(bool active)
    {
        if (m_scene) m_scene->SetActive(m_id, active);
    }

    Vec3 GameObject::GetPosition() const
    {
        return m_scene ? m_scene->GetWorldTransform(m_id).Position : Vec3{};
    }

    void GameObject::SetPosition(const Vec3& worldPosition)
    {
        SceneEntity* entity = GetEntity();
        if (!entity) return;
        if (entity->Parent == InvalidEntityId)
        {
            entity->Transform.LocalTransform.Position = worldPosition;
            TeleportBody(*m_scene, m_id);
            return;
        }
        const Mat4 parentWorld = WorldMatrix(*m_scene, entity->Parent);
        const Vec3 local = TransformPoint(Inverse(parentWorld), worldPosition);
        if (SceneEntity* refreshed = GetEntity()) refreshed->Transform.LocalTransform.Position = local;
        TeleportBody(*m_scene, m_id);
    }

    Vec3 GameObject::GetLocalPosition() const
    {
        const SceneEntity* entity = GetEntity();
        return entity ? entity->Transform.LocalTransform.Position : Vec3{};
    }

    void GameObject::SetLocalPosition(const Vec3& localPosition)
    {
        if (SceneEntity* entity = GetEntity())
        {
            entity->Transform.LocalTransform.Position = localPosition;
            TeleportBody(*m_scene, m_id);
        }
    }

    Vec3 GameObject::GetRotation() const
    {
        const SceneEntity* entity = GetEntity();
        return entity ? entity->Transform.LocalTransform.Rotation : Vec3{};
    }

    void GameObject::SetRotation(const Vec3& radians)
    {
        if (SceneEntity* entity = GetEntity())
        {
            entity->Transform.LocalTransform.Rotation = radians;
            TeleportBody(*m_scene, m_id);
        }
    }

    Vec3 GameObject::GetEulerAngles() const
    {
        return GetRotation() * Mathf::Rad2Deg;
    }

    void GameObject::SetEulerAngles(const Vec3& degrees)
    {
        SetRotation(degrees * Mathf::Deg2Rad);
    }

    Vec3 GameObject::GetScale() const
    {
        const SceneEntity* entity = GetEntity();
        return entity ? entity->Transform.LocalTransform.Scale : Vec3::One();
    }

    void GameObject::SetScale(const Vec3& scale)
    {
        if (SceneEntity* entity = GetEntity()) entity->Transform.LocalTransform.Scale = scale;
    }

    void GameObject::Translate(const Vec3& delta)
    {
        SetPosition(GetPosition() + delta);
    }

    void GameObject::Rotate(const Vec3& radians)
    {
        if (SceneEntity* entity = GetEntity())
        {
            entity->Transform.LocalTransform.Rotation += radians;
            TeleportBody(*m_scene, m_id);
        }
    }

    void GameObject::RotateDegrees(const Vec3& degrees)
    {
        Rotate(degrees * Mathf::Deg2Rad);
    }

    void GameObject::LookAt(const Vec3& worldTarget)
    {
        const Vec3 direction = Normalize(worldTarget - GetPosition());
        if (Length(direction) <= 0.0f) return;
        // Forward of RotationX(p) * RotationY(y) is (cos p sin y, -sin p, cos p cos y).
        const float pitch = -std::asin(Mathf::Clamp(direction.Y, -1.0f, 1.0f));
        const float yaw = std::atan2(direction.X, direction.Z);
        SetRotation({ pitch, yaw, 0.0f });
    }

    Vec3 GameObject::Forward() const
    {
        const Mat4 rotation = RotationMatrix(m_scene ? WorldRotation(*m_scene, m_id) : Vec3{});
        return Normalize({ rotation.M[2][0], rotation.M[2][1], rotation.M[2][2] });
    }

    Vec3 GameObject::Right() const
    {
        const Mat4 rotation = RotationMatrix(m_scene ? WorldRotation(*m_scene, m_id) : Vec3{});
        return Normalize({ rotation.M[0][0], rotation.M[0][1], rotation.M[0][2] });
    }

    Vec3 GameObject::Up() const
    {
        const Mat4 rotation = RotationMatrix(m_scene ? WorldRotation(*m_scene, m_id) : Vec3{});
        return Normalize({ rotation.M[1][0], rotation.M[1][1], rotation.M[1][2] });
    }

    Vec2 GameObject::GetPosition2D() const
    {
        const Vec3 position = GetPosition();
        return { position.X, position.Y };
    }

    void GameObject::SetPosition2D(const Vec2& position)
    {
        const Vec3 current = GetPosition();
        SetPosition({ position.X, position.Y, current.Z });
    }

    float GameObject::GetRotation2D() const
    {
        return GetRotation().Z;
    }

    void GameObject::SetRotation2D(float radians)
    {
        if (SceneEntity* entity = GetEntity())
        {
            entity->Transform.LocalTransform.Rotation.Z = radians;
            TeleportBody(*m_scene, m_id);
        }
    }

    GameObject GameObject::GetParent() const
    {
        const SceneEntity* entity = GetEntity();
        return entity && entity->Parent != InvalidEntityId ? GameObject(m_scene, entity->Parent) : GameObject{};
    }

    void GameObject::SetParent(const GameObject& parent)
    {
        if (!m_scene) return;
        if (!parent.IsValid())
        {
            ClearParent();
            return;
        }
        std::string error;
        if (!m_scene->SetParent(m_id, parent.GetId(), &error))
            Internal::Logger::Warning("[Jevaing][GameObject] SetParent failed: " + error);
    }

    void GameObject::ClearParent()
    {
        if (m_scene) m_scene->RemoveParent(m_id);
    }

    std::vector<GameObject> GameObject::GetChildren() const
    {
        std::vector<GameObject> children;
        if (const SceneEntity* entity = GetEntity())
            for (EntityId child : entity->Children) children.emplace_back(m_scene, child);
        return children;
    }

    GameObject GameObject::FindChild(const std::string& name) const
    {
        if (!m_scene) return {};
        for (EntityId id : m_scene->GetDescendants(m_id))
        {
            const SceneEntity* entity = m_scene->FindEntity(id);
            if (entity && entity->Name == name) return GameObject(m_scene, id);
        }
        return {};
    }

    std::vector<Behaviour*> GameObject::GetBehaviours() const
    {
        if (!m_scene || !m_scene->FindEntity(m_id)) return {};
        BehaviourRuntime& runtime = m_scene->GetBehaviourRuntime();
        runtime.SyncEntity(*m_scene, m_id);
        return runtime.Get(m_id);
    }

    bool GameObject::AttachBehaviour(std::unique_ptr<Behaviour> behaviour)
    {
        if (!m_scene) return false;
        return m_scene->GetBehaviourRuntime().Attach(*m_scene, m_id, std::move(behaviour), {});
    }

    void GameObject::SetVelocity2D(const Vec2& velocity)
    {
        if (m_scene && HasComponent<RigidBody2DComponent>()) m_scene->Physics2D().SetLinearVelocity(m_id, velocity);
    }

    Vec2 GameObject::GetVelocity2D() const
    {
        return m_scene && HasComponent<RigidBody2DComponent>() ? m_scene->Physics2D().GetLinearVelocity(m_id) : Vec2{};
    }

    void GameObject::AddForce2D(const Vec2& force)
    {
        if (m_scene && HasComponent<RigidBody2DComponent>()) m_scene->Physics2D().ApplyForce(m_id, force);
    }

    void GameObject::AddImpulse2D(const Vec2& impulse)
    {
        if (m_scene && HasComponent<RigidBody2DComponent>()) m_scene->Physics2D().ApplyImpulse(m_id, impulse);
    }

    void GameObject::SetVelocity(const Vec3& velocity)
    {
        if (!m_scene || !HasComponent<RigidBody3DComponent>()) return;
        m_scene->Physics3D().SetLinearVelocity(m_id, velocity);
        m_scene->Physics3D().WakeUp(m_id);
    }

    Vec3 GameObject::GetVelocity() const
    {
        return m_scene && HasComponent<RigidBody3DComponent>() ? m_scene->Physics3D().GetLinearVelocity(m_id) : Vec3{};
    }

    void GameObject::AddForce(const Vec3& force)
    {
        if (!m_scene || !HasComponent<RigidBody3DComponent>()) return;
        m_scene->Physics3D().ApplyForce(m_id, force);
        m_scene->Physics3D().WakeUp(m_id);
    }

    void GameObject::AddImpulse(const Vec3& impulse)
    {
        if (!m_scene || !HasComponent<RigidBody3DComponent>()) return;
        m_scene->Physics3D().ApplyImpulse(m_id, impulse);
        m_scene->Physics3D().WakeUp(m_id);
    }

    bool GameObject::SetSprite(const std::string& assetPath)
    {
        SpriteRenderer2DComponent* sprite = AddComponent<SpriteRenderer2DComponent>();
        if (!sprite || !m_scene) return false;
        sprite->TexturePath = assetPath;
        std::string error;
        if (!m_scene->RefreshAssets(m_id, &error))
        {
            Internal::Logger::Warning("[Jevaing][GameObject] SetSprite: " + error);
            return false;
        }
        return true;
    }

    void GameObject::SetSpriteColor(const Color& color)
    {
        if (SpriteRenderer2DComponent* sprite = GetComponent<SpriteRenderer2DComponent>()) sprite->Tint = color;
        if (MeshRendererComponent* mesh = GetComponent<MeshRendererComponent>())
        {
            mesh->HasMaterialOverride = true;
            mesh->MaterialOverride.BaseColor = color;
        }
    }

    void GameObject::PlayAnimation()
    {
        if (SpriteAnimatorComponent* animator = GetComponent<SpriteAnimatorComponent>())
        {
            animator->Playing = true;
            animator->Time = 0.0f;
            animator->CurrentFrame = 0;
        }
    }

    void GameObject::StopAnimation()
    {
        if (SpriteAnimatorComponent* animator = GetComponent<SpriteAnimatorComponent>()) animator->Playing = false;
    }

    void GameObject::PlayAudio()
    {
        AudioSourceComponent* source = GetComponent<AudioSourceComponent>();
        if (!source || !m_scene || source->ClipPath.empty()) return;
        if (source->Handle != 0) Audio::Stop(source->Handle);
        source->Started = true;
        source->Handle = Audio::Play(m_scene->ResolveAssetPath(source->ClipPath), source->Volume, source->Loop);
    }

    void GameObject::StopAudio()
    {
        AudioSourceComponent* source = GetComponent<AudioSourceComponent>();
        if (!source || source->Handle == 0) return;
        Audio::Stop(source->Handle);
        source->Handle = 0;
    }

    void GameObject::Destroy(float delaySeconds)
    {
        if (m_scene) m_scene->Destroy(m_id, delaySeconds);
    }

    // ---------------------------------------------------------------------
    // Behaviour helpers
    // ---------------------------------------------------------------------
    GameObject Behaviour::Instantiate(const GameObject& original) const
    {
        Scene* scene = gameObject.GetScene();
        if (!scene || !original.GetScene()) return {};
        if (original.GetScene() != scene)
        {
            Internal::Logger::Warning("[Jevaing][Behaviour] Instantiate across scenes is not supported.");
            return {};
        }
        return GameObject(scene, scene->Instantiate(original.GetId()));
    }

    GameObject Behaviour::Instantiate(const GameObject& original, const Vec3& position) const
    {
        GameObject created = Instantiate(original);
        if (created) created.SetPosition(position);
        return created;
    }

    GameObject Behaviour::Instantiate(const std::string& prefabPath) const
    {
        Scene* scene = gameObject.GetScene();
        if (!scene) return {};
        std::string error;
        const EntityId id = scene->InstantiatePrefab(prefabPath, &error);
        if (id == InvalidEntityId)
            Internal::Logger::Warning("[Jevaing][Behaviour] Instantiate prefab failed: " + error);
        return GameObject(scene, id);
    }

    GameObject Behaviour::Instantiate(const std::string& prefabPath, const Vec3& position) const
    {
        GameObject created = Instantiate(prefabPath);
        if (created) created.SetPosition(position);
        return created;
    }

    GameObject Behaviour::CreateGameObject(const std::string& name) const
    {
        Scene* scene = gameObject.GetScene();
        return scene ? GameObject(scene, scene->CreateEntity(name)) : GameObject{};
    }

    void Behaviour::Destroy(const GameObject& target, float delaySeconds) const
    {
        if (target.GetScene()) target.GetScene()->Destroy(target.GetId(), delaySeconds);
    }

    GameObject Behaviour::Find(const std::string& name) const
    {
        Scene* scene = gameObject.GetScene();
        if (!scene) return {};
        for (const SceneEntity& entity : scene->GetEntities())
            if (entity.Name == name && scene->IsActiveInHierarchy(entity.Id) &&
                !scene->IsPendingDestroy(entity.Id))
                return GameObject(scene, entity.Id);
        return {};
    }

    GameObject Behaviour::FindWithTag(const std::string& tag) const
    {
        const std::vector<GameObject> all = FindGameObjectsWithTag(tag);
        return all.empty() ? GameObject{} : all.front();
    }

    std::vector<GameObject> Behaviour::FindGameObjectsWithTag(const std::string& tag) const
    {
        std::vector<GameObject> result;
        Scene* scene = gameObject.GetScene();
        if (!scene) return result;
        for (EntityId id : scene->FindEntitiesWithTag(tag))
            if (scene->IsActiveInHierarchy(id) && !scene->IsPendingDestroy(id))
                result.emplace_back(scene, id);
        return result;
    }

    std::vector<Behaviour*> Behaviour::FindAllBehaviours() const
    {
        Scene* scene = gameObject.GetScene();
        return scene ? scene->GetBehaviourRuntime().All() : std::vector<Behaviour*>{};
    }

    void Behaviour::Invoke(std::function<void()> action, float delaySeconds)
    {
        if (Scene* scene = gameObject.GetScene())
            scene->GetBehaviourRuntime().AddTimer(this, std::move(action), delaySeconds, -1.0f);
    }

    void Behaviour::InvokeRepeating(std::function<void()> action, float delaySeconds,
        float repeatRateSeconds)
    {
        if (repeatRateSeconds <= 0.0f)
        {
            Internal::Logger::Warning("[Jevaing][Behaviour] InvokeRepeating needs a repeat rate above 0.");
            return;
        }
        if (Scene* scene = gameObject.GetScene())
            scene->GetBehaviourRuntime().AddTimer(this, std::move(action), delaySeconds, repeatRateSeconds);
    }

    void Behaviour::CancelInvoke()
    {
        if (Scene* scene = gameObject.GetScene()) scene->GetBehaviourRuntime().CancelTimers(this);
    }
}
