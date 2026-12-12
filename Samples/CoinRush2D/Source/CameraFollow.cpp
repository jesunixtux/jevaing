#include <Jevaing/Jevaing.h>

using namespace Jevaing;

// Smoothly follows the object tagged "Player" and stays inside the arena.
class CameraFollow : public Behaviour
{
public:
    float SmoothTime = 0.15f;
    Vec2 ArenaHalfExtents = { 13.0f, 8.0f };

    void LateUpdate(float deltaTime) override
    {
        const GameObject target = FindWithTag("Player");
        if (!target) return;
        const Vec2 goal = target.GetPosition2D();
        Vec2 position = gameObject.GetPosition2D();
        position.X = Mathf::SmoothDamp(position.X, goal.X, m_velocity.X, SmoothTime, deltaTime);
        position.Y = Mathf::SmoothDamp(position.Y, goal.Y, m_velocity.Y, SmoothTime, deltaTime);

        // Keep the view inside the arena (Camera.orthographicSize * aspect).
        if (const auto* camera = GetComponent<Camera2DComponent>())
        {
            const float halfHeight = camera->OrthographicSize;
            const float halfWidth = halfHeight * Screen::AspectRatio();
            const float limitX = Mathf::Max(0.0f, ArenaHalfExtents.X - halfWidth);
            const float limitY = Mathf::Max(0.0f, ArenaHalfExtents.Y - halfHeight);
            position.X = Mathf::Clamp(position.X, -limitX, limitX);
            position.Y = Mathf::Clamp(position.Y, -limitY, limitY);
        }
        gameObject.SetPosition2D(position);
    }

private:
    Vec2 m_velocity = {};
};

JEVAING_BEHAVIOUR(CameraFollow)
