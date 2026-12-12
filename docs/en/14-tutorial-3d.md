# 14. Tutorial: a complete 3D game

**Roller**: roll a ball with physics forces around a walled arena, jump, and
collect 8 spinning gold cubes as fast as possible. The best time is saved.

Finished version: `Samples/Roller3D`.

## 1. Project and camera

1. Create a project called `Roller`. Delete the **Player** cube.
2. Select **Camera**: position (0, 9, -11), rotation X = 37° (the Inspector shows
   degrees), tag `MainCamera`.
3. Select **Directional Light**: rotation (52°, 34°, 0) so it shines down at an angle.
4. With nothing selected, Inspector shows **Scene Settings**: enable the skybox.

## 2. Arena

| Name | Position | Scale | Components |
| --- | --- | --- | --- |
| Ground | 0, -0.5, 0 | 20, 1, 20 | Mesh Renderer (green), Box Collider (Friction 0.8) |
| Wall North | 0, 0.5, 10.5 | 22, 2, 1 | Mesh Renderer, Box Collider |
| Wall South | 0, 0.5, -10.5 | 22, 2, 1 | Mesh Renderer, Box Collider |
| Wall East | 10.5, 0.5, 0 | 1, 2, 20 | Mesh Renderer, Box Collider |
| Wall West | -10.5, 0.5, 0 | 1, 2, 20 | Mesh Renderer, Box Collider |

A Mesh Renderer without a model draws a cube; the collider size (1,1,1) is
multiplied by the scale.

## 3. The ball

Create **Player Sphere** at (0, 1, 0), tag `Player`. The word *Sphere* in the
name (or the Sphere Collider) makes the Mesh Renderer draw a sphere.

- Mesh Renderer, colour light blue
- Rigidbody: Dynamic, Linear damping 0.3, Angular damping 0.3
- Sphere Collider: Radius 0.5, Friction 0.8

`Source/PlayerBall.cpp`:

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;

class PlayerBall : public Behaviour
{
public:
    float Force = 12.0f;
    float JumpImpulse = 5.0f;

    void Update(float) override
    {
        if (Input::GetButtonDown("Jump")) m_jumpRequested = true;   // read input every frame
    }

    void FixedUpdate(float) override
    {
        const Vec3 input = { Input::GetAxis("Horizontal"), 0.0f, Input::GetAxis("Vertical") };
        gameObject.AddForce(input * Force);

        if (m_jumpRequested && IsGrounded())
            gameObject.AddImpulse({ 0.0f, JumpImpulse, 0.0f });
        m_jumpRequested = false;

        if (gameObject.GetPosition().Y < -10.0f)        // fell off: respawn
        {
            gameObject.SetPosition({ 0.0f, 1.0f, 0.0f });
            gameObject.SetVelocity(Vec3::Zero());
        }
    }

private:
    bool IsGrounded() const
    {
        const Vec3 origin = gameObject.GetPosition() - Vec3{ 0.0f, 0.55f, 0.0f };
        return GetScene().Physics3D().Raycast(origin, Vec3::Down(), 0.2f).Hit;
    }

    bool m_jumpRequested = false;
};

JEVAING_BEHAVIOUR(PlayerBall)
```

## 4. Follow camera

`Source/CameraFollow3D.cpp`, attached to the camera:

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;

class CameraFollow3D : public Behaviour
{
public:
    Vec3 Offset = { 0.0f, 9.0f, -11.0f };
    float Smoothing = 6.0f;

    void LateUpdate(float deltaTime) override
    {
        const GameObject player = FindWithTag("Player");
        if (!player) return;
        const float t = 1.0f - Mathf::Pow(2.718281828f, -Smoothing * deltaTime);
        gameObject.SetPosition(Lerp(gameObject.GetPosition(), player.GetPosition() + Offset, t));
        gameObject.LookAt(player.GetPosition());
    }
};

JEVAING_BEHAVIOUR(CameraFollow3D)
```

## 5. Pickup prefab

`Assets/Prefabs/Pickup.prefab`:

```text
scene=Pickup
skybox.enabled=0

[entity]
id=1
name=Pickup
parent=0
position=0,0.6,0
rotation=0.6,0,0.6
scale=0.5,0.5,0.5
tag=Pickup
script=Source/Pickup.cpp
mesh.model=
mesh.color=1,0.8,0.15,1
boxcollider3d.size=1,1,1
boxcollider3d.trigger=1
[/entity]
```

`Source/Pickup.cpp`:

```cpp
#include "RollerGame.h"
using namespace Jevaing;

class Pickup : public Behaviour
{
public:
    void Update(float deltaTime) override
    {
        gameObject.Rotate({ 0.0f, 2.0f * deltaTime, 0.0f });   // spin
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
```

## 6. Game manager

Create an empty **Game Manager** entity with `Source/RollerGame.cpp` (and the
header `RollerGame.h` declaring the class, see the sample):

```cpp
#include "RollerGame.h"
#include <string>
using namespace Jevaing;

void RollerGame::Start()
{
    for (int i = 0; i < PickupCount; ++i)          // a ring of pickups
    {
        const float angle = 2.0f * Mathf::PI * i / PickupCount;
        Instantiate("Prefabs/Pickup.prefab", { Mathf::Cos(angle) * 6.0f, 0.6f, Mathf::Sin(angle) * 6.0f });
    }
}

void RollerGame::Update(float deltaTime)
{
    if (!Won) ElapsedSeconds += deltaTime;
    if (Input::GetKeyDown(Key::R)) SceneManager::ReloadScene();
    if (Input::GetButtonDown("Cancel")) Application::Quit();
}

void RollerGame::Collect()
{
    if (++Collected < PickupCount || Won) return;
    Won = true;
    const float best = PlayerPrefs::GetFloat("BestTime", 0.0f);
    if (best <= 0.0f || ElapsedSeconds < best) PlayerPrefs::SetFloat("BestTime", ElapsedSeconds);
}

void RollerGame::OnGUI(Graphics2D& gui)
{
    gui.DrawText2D("PICKUPS " + std::to_string(Collected) + "/" + std::to_string(PickupCount),
        { 0.0f, 0.9f }, 0.06f, Color::Yellow());
    gui.DrawText2D("TIME " + std::to_string(static_cast<int>(ElapsedSeconds)), { 0.0f, 0.8f }, 0.04f, Color::White());
    if (Won) gui.DrawText2D("YOU WIN!", { 0.0f, 0.0f }, 0.12f, Color::Yellow());
}

JEVAING_BEHAVIOUR(RollerGame)
```

## 7. Play

Press **Play**. WASD/arrows roll the ball, Space jumps, R restarts.

## Ideas to continue

- Moving obstacles: a Kinematic Rigidbody moved in `FixedUpdate` with
  `SetPosition`, using `Mathf::PingPong(Time::Elapsed(), 4.0f)`.
- A timer that ends the game: compare `ElapsedSeconds` with a limit.
- Imported models: put a `.glb` under `Assets/Models` and set `Model path`.
- Sounds on pickup: `Audio::Play("Audio/pickup.wav")`.
