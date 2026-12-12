# 6. Física

Jevaing usa **Box2D 3.1** para 2D y **Jolt 5.6** para 3D detrás de una API
neutral. La física avanza a paso fijo (`Time::FixedDeltaTime()`, 1/60 s por
defecto). `FixedUpdate` se ejecuta justo antes de cada paso.

## Cuerpos y colliders

Un **collider** solo crea un cuerpo **estático** (paredes, suelos). Añade un
**Rigidbody** para que se mueva.

| Tipo de cuerpo | Se mueve con | Uso |
| --- | --- | --- |
| `Static` | nunca se mueve (puedes teletransportarlo) | suelo, paredes |
| `Kinematic` | tu código (`SetPosition`, `Translate`) | plataformas móviles, puertas |
| `Dynamic` | fuerzas, gravedad y choques | jugadores, pelotas, cajas |

### Componentes 2D

```text
RigidBody2DComponent   Type, GravityScale, LinearDamping, AngularDamping, Enabled, FixedRotation
BoxCollider2DComponent Offset, Size, Material{Friction, Restitution, Density}, IsTrigger
CircleCollider2DComponent Offset, Radius, Material, IsTrigger
```

`FixedRotation` = "Freeze Rotation Z" de Unity (personajes vistos desde arriba).

### Componentes 3D

```text
RigidBody3DComponent       Type, GravityFactor, LinearDamping, AngularDamping, Enabled
BoxCollider3DComponent     Offset, Size, Material, IsTrigger
SphereCollider3DComponent  Offset, Radius, Material, IsTrigger
CapsuleCollider3DComponent Offset, Radius, Height, Material, IsTrigger
```

El tamaño de los colliders se multiplica por la escala de la entidad. Solo se usa
un collider 3D por entidad (Sphere, luego Capsule, luego Box).

## Mover cuerpos desde código

```cpp
void FixedUpdate(float) override
{
    gameObject.AddForce({ 0.0f, 0.0f, 10.0f });       // fuerza continua (3D)
    gameObject.AddForce2D({ 5.0f, 0.0f });             // 2D
}

void Jump()
{
    gameObject.AddImpulse({ 0.0f, 5.0f, 0.0f });       // empujón instantáneo
    gameObject.SetVelocity2D({ 3.0f, 8.0f });          // fijar la velocidad
}
```

Acceso de bajo nivel: `GetScene().Physics2D()` / `Physics3D()` ofrecen
`SetAngularVelocity`, `GetAngularVelocity`, `WakeUp`, `SetBodyTransform`...

## Colisiones y triggers

- Dos colliders sólidos producen llamadas de **colisión**.
- Un collider con `IsTrigger = true` no bloquea; produce llamadas de **trigger**
  (objetos recogibles, puntos de control, zonas de daño).

```cpp
void OnCollisionEnter2D(const Collision2D& c) override { /* c.Other, c.Point, c.Normal */ }
void OnCollisionExit2D(const Collision2D& c) override {}
void OnTriggerEnter2D(const GameObject& other) override {}
void OnTriggerExit2D(const GameObject& other) override {}

void OnCollisionEnter(const Collision3D& c) override {}
void OnTriggerEnter(const GameObject& other) override {}
```

Los dos objetos reciben la llamada. Al menos uno debe ser dinámico (o
cinemático) para que se detecte el contacto.

## Raycasts

```cpp
RaycastHit2D hit = GetScene().Physics2D().Raycast(origin, Vec2::Down(), 10.0f);
if (hit.Hit) Debug::Log("suelo a ", hit.Distance, " entidad ", hit.Entity);

RaycastHit3D hit3 = GetScene().Physics3D().Raycast(gameObject.GetPosition(), gameObject.Forward(), 50.0f);
if (hit3.Hit) GameObject target(&GetScene(), hit3.Entity);
```

Empieza el rayo fuera de tu propio collider (por ejemplo, justo debajo del radio
de una bola) o puede chocar contigo mismo.

## Gravedad y paso de tiempo

- La gravedad 2D es (0, -9,81) multiplicada por `GravityScale`; la 3D es
  (0, -9,81, 0) multiplicada por `GravityFactor`.
- `Time::SetFixedDeltaTime(1.0f / 120.0f)` hace la física más precisa.

## Reglas prácticas

- Aplica fuerzas en `FixedUpdate` y lee la entrada en `Update`.
- Los cuerpos dinámicos deben ser objetos raíz (sin padre).
- Cambiar el tamaño del collider o la escala de la entidad reconstruye el cuerpo;
  para objetos que "laten", anima el tamaño del sprite y no la escala.
- Los cuerpos más pesados (mayor `Density`) empujan a los más ligeros.
- Un sistema de física por objeto: no mezcles componentes 2D y 3D en la misma entidad.
