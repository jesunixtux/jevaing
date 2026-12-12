#include "RollerGame.h"

using namespace Jevaing;

// Pickup prefab: spins and is collected when the player touches its trigger.
class Pickup : public Behaviour
{
public:
    void Update(float deltaTime) override
    {
        gameObject.Rotate({ 0.0f, 2.0f * deltaTime, 0.0f });
    }

    void OnTriggerEnter(const GameObject& other) override
    {
        if (m_taken || !other.CompareTag("Player")) return;
        m_taken = true;
        if (RollerGame* game = FindObjectOfType<RollerGame>()) game->Collect();
        Destroy(gameObject);
    }

private:
    bool m_taken = false;
};

JEVAING_BEHAVIOUR(Pickup)
