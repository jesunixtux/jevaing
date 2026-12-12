# 13. Tutorial: a complete 2D game

We will build **Coin Rush**: move a character around an arena, collect 15
coins, avoid bouncing spiky enemies. You get 3 lives, a pause, a game-over
screen, a menu with buttons, sounds and a saved best score.

The finished game is in `Samples/CoinRush2D` – compare with it at any time.

## 1. Create the project

1. Open the editor and create a project called `CoinRush`.
2. Copy `Samples/CoinRush2D/Assets/Sprites` and `Samples/CoinRush2D/Assets/Audio`
   into your project's `Assets/` folder (or use your own PNG/WAV files).
3. In **Hierarchy**, delete the **Player** cube and the **Directional Light**.
4. Select **Camera**, remove its **Camera** component and **Add Component →
   Camera 2D**. Set Orthographic Size = 6 and a dark Background.

## 2. The arena

Create these entities (Hierarchy → right-click → Create Empty, then **Add
Component**) and set their components in the Inspector:

| Name | Position | Components |
| --- | --- | --- |
| Floor | 0,0,0 | Sprite Renderer: Size 24×14, Tint dark blue, Layer -10 |
| Wall Top | 0,7.5,0 | Sprite Renderer Size 26×1 + Box Collider 2D Size 26×1, Friction 0, Bounciness 1 |
| Wall Bottom | 0,-7.5,0 | same as Wall Top |
| Wall Left | -12.5,0,0 | Sprite Renderer 1×14 + Box Collider 2D 1×14 |
| Wall Right | 12.5,0,0 | same as Wall Left |

Give the four walls the tag `Wall`. A collider without a Rigidbody is static.

## 3. The player

Create **Player** at (0,0,0), tag `Player`:

- Sprite Renderer: Texture `Sprites/player.png`, Size 1×1, Layer 5
- Rigidbody 2D: Dynamic, Gravity Scale 0, **Freeze Rotation** on
- Circle Collider 2D: Radius 0.42, Friction 0, Density 40 (heavy, so enemies bounce off)

In Project create `Source/PlayerController.cpp`:

```cpp
#include "GameManager.h"
using namespace Jevaing;

class PlayerController : public Behaviour
{
public:
    float Speed = 7.0f;
    float InvulnerableSeconds = 1.5f;

    void Start() override { m_manager = FindObjectOfType<GameManager>(); }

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
            if (horizontal != 0.0f) sprite->FlipX = horizontal < 0.0f;   // face movement
            m_invulnerable = Mathf::Max(0.0f, m_invulnerable - deltaTime);
            const bool visible = m_invulnerable <= 0.0f ||
                static_cast<int>(Time::Elapsed() * 12.0f) % 2 == 0;      // blink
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
```

Attach it to Player (drag the file onto the entity).

## 4. The game manager

Create an empty entity **Game Manager**. Write a header so other scripts can use
it, `Source/GameManager.h`:

```cpp
#pragma once
#include <Jevaing/Jevaing.h>

class GameManager : public Jevaing::Behaviour
{
public:
    enum class State { Playing, Paused, Won, Lost };
    static constexpr int Goal = 15;
    int Score = 0, Lives = 3, Best = 0;
    State Current = State::Playing;

    void Start() override;
    void Update(float deltaTime) override;
    void OnGUI(Jevaing::Graphics2D& gui) override;
    void OnDestroy() override;
    void AddCoin();
    void PlayerHit();
    bool IsPlaying() const { return Current == State::Playing; }

private:
    void SpawnCoin();
    void SpawnEnemy();
    void Finish(State result);
};
```

And `Source/GameManager.cpp` (the full file, with the HUD, is in the sample):

```cpp
#include "GameManager.h"
using namespace Jevaing;

void GameManager::Start()
{
    Best = PlayerPrefs::GetInt("BestScore", 0);
    Time::SetTimeScale(1.0f);
    for (int i = 0; i < 3; ++i) SpawnCoin();
    SpawnEnemy();
    InvokeRepeating([this] { SpawnCoin(); }, 1.0f, 1.5f);    // every 1.5 s
    InvokeRepeating([this] { SpawnEnemy(); }, 5.0f, 7.0f);   // every 7 s
}

void GameManager::SpawnCoin()
{
    if (!IsPlaying() || FindGameObjectsWithTag("Coin").size() >= 6) return;
    Instantiate("Prefabs/Coin.prefab",
        { Random::Range(-10.5f, 10.5f), Random::Range(-5.5f, 5.5f), 0.0f });
}

void GameManager::SpawnEnemy()
{
    if (!IsPlaying() || FindGameObjectsWithTag("Enemy").size() >= 6) return;
    Instantiate("Prefabs/Enemy.prefab",
        { Random::Range(-10.5f, 10.5f), Random::Range(-5.5f, 5.5f), 0.0f });
}

void GameManager::AddCoin()
{
    if (!IsPlaying()) return;
    ++Score;
    Audio::Play("Audio/coin.wav", 0.6f);
    if (Score >= Goal) Finish(State::Won);
}

void GameManager::PlayerHit()
{
    if (!IsPlaying()) return;
    --Lives;
    Audio::Play("Audio/hit.wav", 0.8f);
    if (Lives <= 0) Finish(State::Lost);
}

void GameManager::Finish(State result)
{
    Current = result;
    if (Score > Best) { Best = Score; PlayerPrefs::SetInt("BestScore", Best); }
    Time::SetTimeScale(0.0f);                      // freeze the game
}

void GameManager::Update(float)
{
    if (Input::GetKeyDown(Key::P) && (Current == State::Playing || Current == State::Paused))
    {
        Current = Current == State::Playing ? State::Paused : State::Playing;
        Time::SetTimeScale(Current == State::Paused ? 0.0f : 1.0f);
    }
    if ((Current == State::Won || Current == State::Lost) && Input::GetKeyDown(Key::R))
        SceneManager::ReloadScene();
    if (Input::GetButtonDown("Cancel")) SceneManager::LoadScene("menu");
}

void GameManager::OnDestroy() { Time::SetTimeScale(1.0f); }

void GameManager::OnGUI(Graphics2D& gui)
{
    gui.DrawText2D("COINS " + std::to_string(Score) + "/" + std::to_string(Goal),
        { -0.75f, 0.9f }, 0.06f, Color::Yellow());
    for (int i = 0; i < 3; ++i)
        gui.DrawQuad({ 0.9f - i * 0.06f, 0.9f }, { 0.035f, 0.06f },
            i < Lives ? Color::Red() : Color::Gray());
    if (Current == State::Won)  gui.DrawText2D("YOU WIN!", { 0, 0 }, 0.14f, Color::Yellow());
    if (Current == State::Lost) gui.DrawText2D("GAME OVER", { 0, 0 }, 0.14f, Color::Red());
    if (Current == State::Paused) gui.DrawText2D("PAUSED", { 0, 0 }, 0.14f, Color::White());
}

JEVAING_BEHAVIOUR(GameManager)
```

Attach `GameManager.cpp` to the Game Manager entity.

## 5. Coin prefab

Create `Assets/Prefabs/Coin.prefab` (any text editor):

```text
scene=Coin
skybox.enabled=0

[entity]
id=1
name=Coin
parent=0
position=0,0,0
rotation=0,0,0
scale=1,1,1
tag=Coin
script=Source/Coin.cpp
sprite.texture=Sprites/coin_0.png
sprite.size=0.8,0.8
sprite.layer=1
animator.frames=Sprites/coin_0.png;Sprites/coin_1.png;Sprites/coin_2.png;Sprites/coin_3.png
animator.fps=10
animator.loop=1
animator.playing=1
boxcollider2d.size=0.8,0.8
boxcollider2d.trigger=1
[/entity]
```

`Source/Coin.cpp`:

```cpp
#include "GameManager.h"
using namespace Jevaing;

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

private:
    bool m_collected = false;
};

JEVAING_BEHAVIOUR(Coin)
```

## 6. Enemy prefab

`Assets/Prefabs/Enemy.prefab`: tag `Enemy`, script `Source/Enemy.cpp`, sprite
`Sprites/enemy.png`, `rigidbody2d.type=dynamic`, `rigidbody2d.gravityScale=0`,
`circlecollider2d.radius=0.45`, `circlecollider2d.friction=0`,
`circlecollider2d.restitution=1`.

`Source/Enemy.cpp` keeps a constant speed so it bounces forever:

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;

class Enemy : public Behaviour
{
public:
    float Speed = 4.0f;

    void Start() override
    {
        const float angle = Random::Range(0.0f, 2.0f * Mathf::PI);
        gameObject.SetVelocity2D({ Mathf::Cos(angle) * Speed, Mathf::Sin(angle) * Speed });
    }

    void FixedUpdate(float) override
    {
        Vec2 velocity = gameObject.GetVelocity2D();
        if (Mathf::Abs(velocity.X) < 0.5f) velocity.X = velocity.X < 0.0f ? -1.0f : 1.0f;
        if (Mathf::Abs(velocity.Y) < 0.5f) velocity.Y = velocity.Y < 0.0f ? -1.0f : 1.0f;
        gameObject.SetVelocity2D(Normalize(velocity) * Speed);
    }
};

JEVAING_BEHAVIOUR(Enemy)
```

## 7. Camera follow

Attach a `CameraFollow.cpp` to the camera (see [07-2d.md](07-2d.md) or the
sample, which also keeps the view inside the arena).

Press **Play**: collect coins, avoid enemies, P pauses, R restarts.

## 8. A menu scene

1. Save the gameplay scene. In **Project**, select `Scenes/main.scene`, duplicate
   it (Ctrl+D) and rename the copy to `menu.scene` (F2); rename `main.scene` to
   `game.scene`. Double-click `menu.scene` to open it and delete everything except
   the Camera 2D.
2. Create **Canvas** (Canvas + Rect Transform, anchors 0,0 – 1,1).
3. Children of the Canvas: **Title** (Rect Transform + Text "COIN RUSH", font
   size 110), **PlayButton** and **QuitButton** (Rect Transform + Image + Text +
   Button).
4. `Source/MenuButton.cpp`:

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;

class MenuButton : public Behaviour
{
public:
    void OnClick() override
    {
        Audio::Play("Audio/click.wav", 0.7f);
        if (gameObject.GetName() == "QuitButton") Application::Quit();
        else SceneManager::LoadScene("game");
    }
};

JEVAING_BEHAVIOUR(MenuButton)
```

5. Attach it to both buttons.
6. In **Build Settings** tick both scenes and make `menu.scene` the startup
   scene of the exported game. Ticking them is required for `LoadScene` to find
   them, also in Play. (In the editor, **Play** starts with the scene that is open.)

## 9. Build it

Build Settings → **Build Windows Desktop x64**. Share the whole output folder.
See [15-build-and-publish.md](15-build-and-publish.md).

## Ideas to continue

- Power-ups with `Invoke` to end their effect.
- A timer with `Time::Elapsed()`.
- Levels: `SceneManager::LoadScene("level2")` when `Score >= Goal`.
- Particles: spawn small sprite prefabs with random velocity and `Destroy(obj, 0.5f)`.
