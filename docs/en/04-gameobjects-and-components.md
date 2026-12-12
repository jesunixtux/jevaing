# 4. GameObjects and components

## GameObject

`Jevaing::GameObject` is a small handle (scene pointer + entity id), like a
reference to a Unity GameObject with its Transform. Copying it is cheap and it
stays valid when other objects are created.

```cpp
GameObject player = FindWithTag("Player");
if (!player) return;                      // destroyed or not found
```

### Identity

| Method | Unity |
| --- | --- |
| `GetName()` / `SetName(s)` | `name` |
| `GetTag()` / `SetTag(s)` / `CompareTag(s)` | `tag`, `CompareTag` |
| `GetLayer()` / `SetLayer(n)` | `layer` |
| `IsActiveSelf()` / `IsActiveInHierarchy()` / `SetActive(b)` | `activeSelf`, `activeInHierarchy`, `SetActive` |
| `IsValid()` / `operator bool` | `obj != null` |
| `GetId()` | `GetInstanceID()` |
| `Destroy(delay)` | `Destroy(gameObject, delay)` |

### Transform

Positions are in world units. Rotations are **radians** in X (pitch), Y (yaw),
Z (roll), applied X → Y → Z; use the `Degrees` variants for degrees. Jevaing is
left-handed like Unity: +X right, +Y up, +Z forward.

| Method | Unity |
| --- | --- |
| `GetPosition()` / `SetPosition(v)` | `transform.position` (world) |
| `GetLocalPosition()` / `SetLocalPosition(v)` | `transform.localPosition` |
| `GetRotation()` / `SetRotation(radians)` | `transform.localEulerAngles` (radians) |
| `GetEulerAngles()` / `SetEulerAngles(degrees)` | `transform.localEulerAngles` |
| `GetScale()` / `SetScale(v)` | `transform.localScale` |
| `Translate(v)` / `Translate(x, y, z)` | `transform.Translate(v, Space.World)` |
| `Rotate(radians)` / `RotateDegrees(degrees)` | `transform.Rotate` |
| `LookAt(target)` | `transform.LookAt` |
| `Forward()` / `Right()` / `Up()` | `transform.forward/right/up` |
| `GetPosition2D()` / `SetPosition2D(v)` | `transform.position` (X, Y) |
| `GetRotation2D()` / `SetRotation2D(r)` | `transform.eulerAngles.z` (radians) |

Moving an object that has a dynamic Rigidbody teleports the physics body too.

### Hierarchy

| Method | Unity |
| --- | --- |
| `GetParent()` | `transform.parent` |
| `SetParent(other)` / `ClearParent()` | `transform.SetParent` |
| `GetChildren()` | iterate `transform` |
| `FindChild(name)` | `transform.Find` (searches all descendants) |

A child's world transform follows its parent. Dynamic physics bodies must be
root objects (no parent).

### Components

```cpp
T* GetComponent<T>()      // nullptr if absent
T* AddComponent<T>()      // adds (or returns the existing one)
bool HasComponent<T>()
void RemoveComponent<T>()
B* GetBehaviour<B>()      // a script on this object
B* AddBehaviour<B>(args)  // attach a script from code (Awake runs now)
std::vector<Behaviour*> GetBehaviours()
```

Shortcuts: `SetVelocity2D`, `GetVelocity2D`, `AddForce2D`, `AddImpulse2D`,
`SetVelocity`, `GetVelocity`, `AddForce`, `AddImpulse`, `SetSprite(path)`,
`SetSpriteColor(color)`, `PlayAnimation()`, `StopAnimation()`, `PlayAudio()`,
`StopAudio()`.

## Component list

Every component is a plain struct; change its fields directly.

### Rendering

**CameraComponent** (3D perspective camera) – `Camera.VerticalFovRadians`,
`Camera.NearPlane`, `Camera.FarPlane`, `Primary`. The camera looks along the
entity's forward (+Z) axis.

**Camera2DComponent** – `OrthographicSize` (half the visible height, in world
units), `Background`, `ClearBackground`, `Primary`. With a Camera 2D in the scene,
sprites use world units. See [07-2d.md](07-2d.md).

**LightComponent** – directional light: `Color`, `Intensity`. Direction = the
entity's forward axis.

**MeshRendererComponent** – `ModelPath` (glTF/GLB/FBX/OBJ under Assets), or empty
for a primitive; `MaterialOverride.BaseColor`, `MaterialOverride.BaseColorTexturePath`,
`HasMaterialOverride`. Primitive shape without a model comes from the entity name
or collider: *Sphere*, *Capsule*, *Cylinder*, *Plane*, *Quad*, otherwise a cube.

**SpriteRenderer2DComponent** – `TexturePath` (PNG/JPG/BMP under Assets; empty =
solid colour), `Size`, `Tint`, `Layer` (draw order, higher on top), `FlipX`, `FlipY`.

**SpriteAnimatorComponent** – `FramePaths` (one image per frame), `FramesPerSecond`,
`Loop`, `Playing`; runtime `CurrentFrame`, `Time`.

### Audio

**AudioSourceComponent** – `ClipPath` (.wav/.ogg), `Volume`, `Loop`, `PlayOnAwake`.
See [10-audio.md](10-audio.md).

### UI

**CanvasComponent**, **RectTransformComponent**, **UIImageComponent**,
**UITextComponent**, **UIButtonComponent**. See [09-ui.md](09-ui.md).

### Physics

**RigidBody2DComponent**, **BoxCollider2DComponent**, **CircleCollider2DComponent**,
**RigidBody3DComponent**, **BoxCollider3DComponent**, **SphereCollider3DComponent**,
**CapsuleCollider3DComponent**. See [06-physics.md](06-physics.md).

## Example: building an object from code

```cpp
GameObject wall = CreateGameObject("Wall");
wall.SetPosition({ 0.0f, -4.0f, 0.0f });
auto* sprite = wall.AddComponent<SpriteRenderer2DComponent>();
sprite->Size = { 10.0f, 1.0f };
sprite->Tint = Color::Gray();
wall.AddComponent<BoxCollider2DComponent>()->Size = { 10.0f, 1.0f };  // static collider
wall.SetTag("Wall");
```

## Raw access

`gameObject.GetEntity()` returns the `SceneEntity*` with every field
(`Transform.LocalTransform`, optional components, `Scripts`, `Children`...).
`GetScene()` returns the `Scene&`. Do not keep these pointers across frames.
