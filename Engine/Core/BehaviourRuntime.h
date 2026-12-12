#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <Jevaing/Behaviour.h>
#include <Jevaing/Physics.h>

namespace Jevaing
{
    // Owns the Behaviour instances of one Scene and drives their callbacks.
    class BehaviourRuntime
    {
    public:
        ~BehaviourRuntime();

        // Points every behaviour's gameObject at this scene (after a move).
        void Bind(Scene& scene);
        // Creates behaviours for scripts attached in the scene, removes the ones
        // whose script or entity disappeared, and sends Awake/OnEnable/OnDisable.
        void Sync(Scene& scene);
        void SyncEntity(Scene& scene, EntityId entity);

        bool Attach(Scene& scene, EntityId entity, std::unique_ptr<Behaviour> behaviour,
            const std::string& scriptPath);
        std::vector<Behaviour*> Get(EntityId entity) const;
        std::vector<Behaviour*> All() const;

        void Update(Scene& scene, float deltaTime);
        void FixedUpdate(Scene& scene, float fixedDeltaTime);
        void LateUpdate(Scene& scene, float deltaTime);
        void GUI(Scene& scene, Graphics2D& graphics);

        void DispatchPhysics2D(Scene& scene, const std::vector<CollisionEvent2D>& collisions,
            const std::vector<CollisionEvent2D>& triggers);
        void DispatchPhysics3D(Scene& scene, const std::vector<CollisionEvent3D>& collisions,
            const std::vector<CollisionEvent3D>& triggers);
        void DispatchClick(EntityId entity);

        // Sends OnDisable/OnDestroy and forgets the entity's behaviours.
        void OnEntityDestroyed(EntityId entity);
        // OnDestroy for everything (scene unload).
        void DestroyAll();

        void AddTimer(Behaviour* owner, std::function<void()> action, float delay, float repeat);
        void CancelTimers(Behaviour* owner);
        void UpdateTimers(float deltaTime);

        // Erases entries flagged as destroyed. Only call outside iteration.
        void Compact();

    private:
        struct Entry
        {
            EntityId Entity = InvalidEntityId;
            std::string ScriptPath;
            std::unique_ptr<Behaviour> Instance;
            bool Awoken = false;
            bool Started = false;
            bool WasEnabled = false;
            bool Destroyed = false;
        };

        struct Timer
        {
            Behaviour* Owner = nullptr;
            std::function<void()> Action;
            float Remaining = 0.0f;
            float Repeat = -1.0f;
            bool Cancelled = false;
        };

        void UpdateActivation(Scene& scene, Entry& entry);
        bool IsRunnable(const Entry& entry) const;
        template <typename Function>
        void ForEachRunnable(Scene& scene, Function function);

        std::vector<std::unique_ptr<Entry>> m_entries;
        std::vector<Timer> m_timers;
        int m_iterationDepth = 0;
    };
}
