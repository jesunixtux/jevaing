#include <Jevaing/Jevaing.h>

using namespace Jevaing;

// Rolls a dynamic sphere with forces, like Unity's Roll-a-Ball style controller.
class PlayerBall : public Behaviour
{
public:
    float Force = 12.0f;
    float JumpImpulse = 5.0f;

    void Update(float) override
    {
        // Read "button down" in Update: it is true for exactly one frame.
        if (Input::GetButtonDown("Jump")) m_jumpRequested = true;
    }

    void FixedUpdate(float) override
    {
        const Vec3 input = { Input::GetAxis("Horizontal"), 0.0f, Input::GetAxis("Vertical") };
        gameObject.AddForce(input * Force);

        if (m_jumpRequested && IsGrounded())
            gameObject.AddImpulse({ 0.0f, JumpImpulse, 0.0f });
        m_jumpRequested = false;

        // Fell off the world: put the ball back.
        if (gameObject.GetPosition().Y < -10.0f)
        {
            gameObject.SetPosition({ 0.0f, 1.0f, 0.0f });
            gameObject.SetVelocity(Vec3::Zero());
        }
    }

private:
    bool IsGrounded() const
    {
        // Physics.Raycast straight down from just below the ball.
        const Vec3 origin = gameObject.GetPosition() - Vec3{ 0.0f, 0.55f, 0.0f };
        return GetScene().Physics3D().Raycast(origin, Vec3::Down(), 0.2f).Hit;
    }

    bool m_jumpRequested = false;
};

JEVAING_BEHAVIOUR(PlayerBall)
