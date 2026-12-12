# Jevaing manual (English)

Jevaing lets you make small 2D and 3D games the way you would in Unity:

- A **scene** contains **GameObjects** (called *entities* in the engine).
- Each GameObject has a **Transform** and optional **components**: Sprite
  Renderer, Mesh Renderer, Camera, Camera 2D, Light, Rigidbody, Colliders,
  Audio Source, Sprite Animator, Canvas/Image/Text/Button.
- Gameplay code lives in **Behaviour** scripts (Unity's `MonoBehaviour`),
  written in C++: `Awake`, `Start`, `Update`, `FixedUpdate`, `LateUpdate`,
  `OnCollisionEnter2D`, `OnTriggerEnter`, `OnGUI`, `OnClick`...
- Objects can be created at runtime with `Instantiate` (from another object or
  from a **prefab** file) and removed with `Destroy`.
- Global services mirror Unity: `Time`, `Input`, `Mathf`, `Random`, `Debug`,
  `PlayerPrefs`, `SceneManager`, `Application`, `Screen`, `Audio`.

```cpp
#include <Jevaing/Jevaing.h>
using namespace Jevaing;

class Spinner : public Behaviour
{
public:
    float DegreesPerSecond = 90.0f;

    void Update(float deltaTime) override
    {
        gameObject.RotateDegrees({ 0.0f, DegreesPerSecond * deltaTime, 0.0f });
    }
};

JEVAING_BEHAVIOUR(Spinner)
```

## Reading order

1. [Getting started](01-getting-started.md) – build the engine, create a project, run it.
2. [Editor](02-editor.md) – Hierarchy, Inspector, Project, Play, Build.
3. [Scripting](03-scripting.md) – Behaviours and their life cycle.
4. [GameObjects and components](04-gameobjects-and-components.md)
5. [Input](05-input.md)
6. [Physics](06-physics.md)
7. [2D games](07-2d.md) – Camera 2D, sprites, animation.
8. [3D games](08-3d.md) – cameras, meshes, lights, skybox.
9. [UI](09-ui.md) – Canvas, Image, Text, Button, OnGUI.
10. [Audio](10-audio.md)
11. [Scenes, prefabs and saving](11-scenes-prefabs-saving.md)
12. [API reference](12-api-reference.md)
13. [Tutorial: a complete 2D game](13-tutorial-2d.md)
14. [Tutorial: a complete 3D game](14-tutorial-3d.md)
15. [Build and publish](15-build-and-publish.md)
16. [Coming from Unity](16-unity-to-jevaing.md) – name-by-name equivalence table.
17. [Limitations](17-limitations.md) – what is not like Unity (yet).

## Samples

- `Samples/CoinRush2D` – 2D arcade game: menu scene, buttons, prefabs, triggers,
  bouncing enemies, sprite animation, sounds and a saved best score.
- `Samples/Roller3D` – 3D ball game: forces, jumping, trigger pickups spawned
  from a prefab, follow camera, light and skybox.

Both run with `--logic-test` for an automated headless check.
