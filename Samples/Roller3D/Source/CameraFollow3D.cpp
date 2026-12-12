#include <Jevaing/Jevaing.h>

using namespace Jevaing;

// Keeps a fixed offset from the player and looks at it.
class CameraFollow3D : public Behaviour
{
public:
    Vec3 Offset = { 0.0f, 9.0f, -11.0f };
    float Smoothing = 6.0f;

    void LateUpdate(float deltaTime) override
    {
        const GameObject player = FindWithTag("Player");
        if (!player) return;
        const Vec3 target = player.GetPosition() + Offset;
        // Exponential smoothing, frame-rate independent.
        const float t = 1.0f - Mathf::Pow(2.718281828f, -Smoothing * deltaTime);
        gameObject.SetPosition(Lerp(gameObject.GetPosition(), target, t));
        gameObject.LookAt(player.GetPosition());
    }
};

JEVAING_BEHAVIOUR(CameraFollow3D)
