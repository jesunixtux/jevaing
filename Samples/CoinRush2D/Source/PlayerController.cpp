#include "GameManager.h"

using namespace Jevaing;

// Top-down movement with a Rigidbody2D (gravity 0, frozen rotation).
// Touching an enemy costs a life and gives a short invulnerability blink.
class PlayerController : public Behaviour
{
public:
    float Speed = 7.0f;
    float InvulnerableSeconds = 1.5f;

    void Start() override
    {
        m_manager = FindObjectOfType<GameManager>();
    }

    void FixedUpdate(float) override
    {
        Vec2 input = { Input::GetAxisRaw("Horizontal"), Input::GetAxisRaw("Vertical") };
        if (Length(input) > 1.0f) input = Normalize(input);
        const bool canMove = !m_manager || m_manager->IsPlaying();
        gameObject.SetVelocity2D(canMove ? input * Speed : Vec2::Zero());
    }

    void Update(float deltaTime) override
    {
        const float horizontal = Input::GetAxisRaw("Horizontal");
        if (auto* sprite = GetComponent<SpriteRenderer2DComponent>())
        {
            if (horizontal != 0.0f) sprite->FlipX = horizontal < 0.0f;
            // Blink while invulnerable.
            m_invulnerable = Mathf::Max(0.0f, m_invulnerable - deltaTime);
            const bool visible = m_invulnerable <= 0.0f ||
                static_cast<int>(Time::Elapsed() * 12.0f) % 2 == 0;
            sprite->Tint.A = visible ? 1.0f : 0.25f;
        }
    }

    void OnCollisionEnter2D(const Collision2D& collision) override
    {
        if (!collision.Other.CompareTag("Enemy") || m_invulnerable > 0.0f) return;
        m_invulnerable = InvulnerableSeconds;
        if (m_manager) m_manager->PlayerHit();
    }

private:
    GameManager* m_manager = nullptr;
    float m_invulnerable = 0.0f;
};

JEVAING_BEHAVIOUR(PlayerController)
JEVAING_FIELD(PlayerController, Speed)
JEVAING_FIELD(PlayerController, InvulnerableSeconds)
