# 6. Physics

Jevaing uses **Box2D 3.1** for 2D and **Jolt 5.6** for 3D behind neutral APIs.
Physics runs at a fixed step (`Time::FixedDeltaTime()`, default 1/60 s).
`FixedUpdate` runs right before every step.

## Bodies and colliders

A **collider** alone creates a **static** body (walls, floors). Add a
**Rigidbody** to make it move.

| Body type | Moves by | Use for |
| --- | --- | --- |
| `Static` | never moves (you may teleport it) | ground, walls |
| `Kinematic` | your code (`SetPosition`, `Translate`) | moving platforms, doors |
| `Dynamic` | forces, gravity and collisions | players, balls, crates |

### 2D components

```text
RigidBody2DComponent   Type, GravityScale, LinearDamping, AngularDamping, Enabled, FixedRotation
BoxCollider2DComponent Offset, Size, Material{Friction, Restitution, Density}, IsTrigger
CircleCollider2DComponent Offset, Radius, Material, IsTrigger
```

`FixedRotation` = Unity's "Freeze Rotation Z" (top-down characters).

### 3D components

```text
RigidBody3DComponent       Type, GravityFactor, LinearDamping, AngularDamping, Enabled
BoxCollider3DComponent     Offset, Size, Material, IsTrigger
SphereCollider3DComponent  Offset, Radius, Material, IsTrigger
CapsuleCollider3DComponent Offset, Radius, Height, Material, IsTrigger
```

Collider sizes are multiplied by the entity's scale. Only one 3D collider per
entity is used (Sphere, then Capsule, then Box).

## Moving bodies from code

```cpp
void FixedUpdate(float) override
{
    gameObject.AddForce({ 0.0f, 0.0f, 10.0f });       // continuous force (3D)
    gameObject.AddForce2D({ 5.0f, 0.0f });             // 2D
}

void Jump()
{
    gameObject.AddImpulse({ 0.0f, 5.0f, 0.0f });       // instant kick
    gameObject.SetVelocity2D({ 3.0f, 8.0f });          // set velocity directly
}
```

Lower-level access: `GetScene().Physics2D()` / `Physics3D()` give
`SetAngularVelocity`, `GetAngularVelocity`, `WakeUp`, `SetBodyTransform`...

## Collisions and triggers

- Two solid colliders produce **collision** callbacks.
- A collider with `IsTrigger = true` does not block; it produces **trigger**
  callbacks (pickups, checkpoints, damage zones).

```cpp
void OnCollisionEnter2D(const Collision2D& c) override { /* c.Other, c.Point, c.Normal */ }
void OnCollisionExit2D(const Collision2D& c) override {}
void OnTriggerEnter2D(const GameObject& other) override {}
void OnTriggerExit2D(const GameObject& other) override {}

void OnCollisionEnter(const Collision3D& c) override {}
void OnTriggerEnter(const GameObject& other) override {}
```

Both objects receive the callback. At least one of them must be dynamic (or
kinematic) for contacts to be detected.

## Raycasts

```cpp
RaycastHit2D hit = GetScene().Physics2D().Raycast(origin, Vec2::Down(), 10.0f);
if (hit.Hit) Debug::Log("ground at ", hit.Distance, " entity ", hit.Entity);

RaycastHit3D hit3 = GetScene().Physics3D().Raycast(gameObject.GetPosition(), gameObject.Forward(), 50.0f);
if (hit3.Hit) GameObject target(&GetScene(), hit3.Entity);
```

Start the ray outside your own collider (e.g. just below a ball's radius) or it
may hit yourself.

## Gravity and time step

- 2D gravity is (0, -9.81) scaled by `GravityScale`; 3D gravity is (0, -9.81, 0)
  scaled by `GravityFactor`.
- `Time::SetFixedDeltaTime(1.0f / 120.0f)` makes physics more precise.

## Rules of thumb

- Apply forces in `FixedUpdate`, read input in `Update`.
- Keep dynamic bodies as root objects (no parent).
- Changing a collider's size or the entity's scale rebuilds the body; animate the
  sprite size instead of the scale for pulsing pickups.
- Heavier bodies (higher `Density`) push lighter ones.
- One physics system per object: do not mix 2D and 3D components on one entity.
