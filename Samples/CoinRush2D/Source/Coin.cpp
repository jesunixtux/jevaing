#include "GameManager.h"

using namespace Jevaing;

// Coin prefab script: a trigger collider that the player picks up.
class Coin : public Behaviour
{
public:
    void OnTriggerEnter2D(const GameObject& other) override
    {
        if (m_collected || !other.CompareTag("Player")) return;
        m_collected = true;
        if (GameManager* manager = FindObjectOfType<GameManager>()) manager->AddCoin();
        Destroy(gameObject);
    }

    void Update(float) override
    {
        // Gentle pulse so coins stand out (Mathf.PingPong). Only the sprite
        // size changes: scaling the transform would rebuild the collider.
        const float pulse = 0.8f + Mathf::PingPong(Time::Elapsed() * 0.5f, 0.12f);
        if (auto* sprite = GetComponent<SpriteRenderer2DComponent>()) sprite->Size = { pulse, pulse };
    }

private:
    bool m_collected = false;
};

JEVAING_BEHAVIOUR(Coin)
