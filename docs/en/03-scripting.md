# 3. Scripting with Behaviours

A **Behaviour** is Jevaing's `MonoBehaviour`: a C++ class attached to a
GameObject that receives callbacks from the engine.

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;

class Health : public Behaviour
{
public:
    int MaxHealth = 3;

    void Start() override
    {
        m_health = MaxHealth;
    }

    void TakeDamage(int amount)
    {
        m_health -= amount;
        if (m_health <= 0) Destroy(gameObject);
    }

private:
    int m_health = 0;
};

JEVAING_BEHAVIOUR(Health)
```

## Rules

1. One `.cpp` file per script, with a class that derives from `Jevaing::Behaviour`.
2. End the file with `JEVAING_BEHAVIOUR(ClassName)`. It registers the class
   under the file's own path, so renaming or moving the file keeps it working.
3. Attach the file to entities in the editor (or add `script=Source/Health.cpp`
   to the entity in the `.scene` file).
4. Every entity gets **its own instance**. Member variables are per object.
5. If a file contains several Behaviour classes, the one named like the file is
   created when the file is attached; the others can be added from code with
   `AddBehaviour<T>()`.

`JEVAING_BEHAVIOUR_AT(ClassName, "Source/Custom/Path.cpp")` registers under an
explicit path instead.

> Public member variables are **not** shown in the Inspector and are not saved in
> the scene (Unity's serialized fields). Set defaults in the class, or read
> values from components, tags or names. See [17-limitations.md](17-limitations.md).

## Life cycle

In the order the engine calls them:

| Callback | When |
| --- | --- |
| `Awake()` | Once, when the object is created/loaded and active. Runs immediately inside `Instantiate`. |
| `OnEnable()` | After Awake, and every time the object/behaviour becomes active again. |
| `Start()` | Once, just before the first `Update` of this behaviour. |
| `FixedUpdate(float fixedDt)` | At a fixed rate (default 60 Hz), before each physics step. Apply forces here. |
| `OnCollision…` / `OnTrigger…` | After the physics step that produced the contact. |
| `Update(float dt)` | Every frame. `dt` is scaled by `Time::TimeScale()`. |
| `LateUpdate(float dt)` | Every frame after all `Update` calls and physics. Cameras go here. |
| `OnGUI(Graphics2D& gui)` | Every rendered frame, after the scene is drawn. HUD drawing. |
| `OnDisable()` | When the object or the behaviour is deactivated, and before destruction. |
| `OnDestroy()` | When the object is destroyed or its scene unloads. |

Frame order: Sync (Awake/OnEnable for new objects) → PlayOnAwake audio → UI
button events (`OnClick`) → legacy `RegisterScript` functions → `Start`/`Update`
→ `Invoke` timers → sprite animation → `FixedUpdate` + physics + collision
callbacks (0..n times) → `LateUpdate` → deferred `Destroy`.

Set `Enabled = false` on a behaviour to stop its `Update`/`FixedUpdate`/
`LateUpdate`/`OnGUI` (it receives `OnDisable`). Set it back to `true` and it
receives `OnEnable`.

## The `gameObject` member

Inside a Behaviour, `gameObject` is a handle to the entity it is attached to:

```cpp
void Update(float dt) override
{
    gameObject.Translate({ 0.0f, 1.0f * dt, 0.0f });   // transform.Translate
    if (gameObject.GetPosition().Y > 5.0f)              // transform.position
        gameObject.SetActive(false);                    // gameObject.SetActive
    Debug::Log(gameObject.GetName(), " tag=", gameObject.GetTag());
}
```

See [04-gameobjects-and-components.md](04-gameobjects-and-components.md) for
everything a `GameObject` can do.

## Components from a Behaviour

```cpp
auto* sprite = GetComponent<SpriteRenderer2DComponent>();   // nullptr if missing
if (sprite) sprite->Tint = Color::Red();

auto* body = AddComponent<RigidBody2DComponent>();          // adds it if missing
body->GravityScale = 0.0f;

Health* health = GetBehaviour<Health>();                    // another script on this object
```

## Finding other objects

```cpp
GameObject player = Find("Player");                    // GameObject.Find (by name)
GameObject boss   = FindWithTag("Boss");               // GameObject.FindWithTag
std::vector<GameObject> enemies = FindGameObjectsWithTag("Enemy");
GameManager* manager = FindObjectOfType<GameManager>(); // Object.FindObjectOfType
std::vector<Coin*> coins = FindObjectsOfType<Coin>();
```

`Find*` only return active objects that are not being destroyed. A
`GameObject` converts to `bool`: `if (player) { ... }`.

Talking to another script:

```cpp
if (GameObject player = FindWithTag("Player"))
    if (Health* health = player.GetBehaviour<Health>())
        health->TakeDamage(1);
```

## Creating and destroying objects

```cpp
// Copy an existing object (and its children) – Object.Instantiate
GameObject copy = Instantiate(gameObject, { 2.0f, 0.0f, 0.0f });

// Create from a prefab file under Assets/
GameObject bullet = Instantiate("Prefabs/Bullet.prefab", gameObject.GetPosition());
bullet.GetBehaviour<Bullet>()->Direction = { 1.0f, 0.0f };   // Awake already ran

// Empty object built from code
GameObject marker = CreateGameObject("Marker");
marker.AddComponent<SpriteRenderer2DComponent>()->Tint = Color::Green();

// Destroy at the end of this frame, or after a delay
Destroy(bullet);
Destroy(bullet, 2.0f);
gameObject.Destroy();          // destroy myself
```

Destroying an object also destroys its children and sends them `OnDisable` and
`OnDestroy`.

## Timers: Invoke and InvokeRepeating

Jevaing uses lambdas instead of method names:

```cpp
void Start() override
{
    Invoke([this] { Explode(); }, 3.0f);                    // once after 3 s
    InvokeRepeating([this] { SpawnEnemy(); }, 1.0f, 2.5f);  // after 1 s, then every 2.5 s
}

void OnDisable() override { CancelInvoke(); }
```

Timers use scaled time, so they pause when `Time::SetTimeScale(0)`. They are
cancelled automatically when the behaviour is destroyed.

## Physics and UI callbacks

```cpp
void OnCollisionEnter2D(const Collision2D& collision) override
{
    if (collision.Other.CompareTag("Enemy")) TakeDamage(1);
}

void OnTriggerEnter2D(const GameObject& other) override
{
    if (other.CompareTag("Coin")) Destroy(other);
}

void OnClick() override   // a UI Button on this same entity was clicked
{
    SceneManager::LoadScene("level1");
}
```

3D versions: `OnCollisionEnter(const Collision3D&)`, `OnCollisionExit`,
`OnTriggerEnter(const GameObject&)`, `OnTriggerExit`. In 2D, `Collision2D.Normal`
points from this object towards the other one.

## Logging

```cpp
Debug::Log("Score: ", score, " lives: ", lives);
Debug::LogWarning("Low health");
Debug::LogError("Missing prefab");
```

Messages go to the editor Console and to standard output.

## Hot tips

- Read `GetButtonDown`/`GetKeyDown` in `Update`, store a flag, and use it in
  `FixedUpdate` (it may run 0 or several times per frame).
- Never keep a `SceneEntity*` between frames: creating or destroying entities
  moves them in memory. Keep a `GameObject` (it stores the id) instead.
- `GetComponent<T>()` returns a pointer valid until the next entity is created
  or destroyed. Call it again when you need it.

## Legacy function scripts

Older projects use free functions registered with
`Jevaing::RegisterScript("Source/Mover.cpp", Update)` where
`void Update(Scene&, EntityId, double)`. They still run every frame for active
entities, but new code should use Behaviours.
