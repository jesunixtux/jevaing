#include <Jevaing/Jevaing.h>

using namespace Jevaing;

// Bouncing spiky ball. The Rigidbody2D has no gravity and its collider has
// restitution 1, so walls bounce it; FixedUpdate keeps its speed constant.
class Enemy : public Behaviour
{
public:
    float Speed = 4.0f;

    void Start() override
    {
        const float angle = Random::Range(0.0f, 2.0f * Mathf::PI);
        gameObject.SetVelocity2D({ Mathf::Cos(angle) * Speed, Mathf::Sin(angle) * Speed });
        // Lower-level physics API: spin the body.
        GetScene().Physics2D().SetAngularVelocity(gameObject.GetId(), Random::Range(-4.0f, 4.0f));
    }

    void FixedUpdate(float) override
    {
        Vec2 velocity = gameObject.GetVelocity2D();
        // Avoid getting stuck moving perfectly horizontally or vertically.
        if (Mathf::Abs(velocity.X) < 0.5f) velocity.X = velocity.X < 0.0f ? -1.0f : 1.0f;
        if (Mathf::Abs(velocity.Y) < 0.5f) velocity.Y = velocity.Y < 0.0f ? -1.0f : 1.0f;
        gameObject.SetVelocity2D(Normalize(velocity) * Speed);
    }
};

JEVAING_BEHAVIOUR(Enemy)
