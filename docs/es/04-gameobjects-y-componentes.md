# 4. GameObjects y componentes

## GameObject

`Jevaing::GameObject` es un manejador pequeño (puntero a la escena + id de
entidad), como una referencia a un GameObject de Unity con su Transform.
Copiarlo es barato y sigue siendo válido aunque se creen otros objetos.

```cpp
GameObject player = FindWithTag("Player");
if (!player) return;                      // destruido o no encontrado
```

### Identidad

| Método | Unity |
| --- | --- |
| `GetName()` / `SetName(s)` | `name` |
| `GetTag()` / `SetTag(s)` / `CompareTag(s)` | `tag`, `CompareTag` |
| `GetLayer()` / `SetLayer(n)` | `layer` |
| `IsActiveSelf()` / `IsActiveInHierarchy()` / `SetActive(b)` | `activeSelf`, `activeInHierarchy`, `SetActive` |
| `IsValid()` / `operator bool` | `obj != null` |
| `GetId()` | `GetInstanceID()` |
| `Destroy(retraso)` | `Destroy(gameObject, delay)` |

### Transform

Las posiciones están en unidades del mundo. Las rotaciones son **radianes** en X
(inclinación), Y (giro), Z (alabeo), aplicadas X → Y → Z; usa las variantes
`Degrees` para grados. Jevaing usa ejes de mano izquierda como Unity: +X
derecha, +Y arriba, +Z adelante.

| Método | Unity |
| --- | --- |
| `GetPosition()` / `SetPosition(v)` | `transform.position` (mundo) |
| `GetLocalPosition()` / `SetLocalPosition(v)` | `transform.localPosition` |
| `GetRotation()` / `SetRotation(radianes)` | `transform.localEulerAngles` (en radianes) |
| `GetEulerAngles()` / `SetEulerAngles(grados)` | `transform.localEulerAngles` |
| `GetScale()` / `SetScale(v)` | `transform.localScale` |
| `Translate(v)` / `Translate(x, y, z)` | `transform.Translate(v, Space.World)` |
| `Rotate(radianes)` / `RotateDegrees(grados)` | `transform.Rotate` |
| `LookAt(objetivo)` | `transform.LookAt` |
| `Forward()` / `Right()` / `Up()` | `transform.forward/right/up` |
| `GetPosition2D()` / `SetPosition2D(v)` | `transform.position` (X, Y) |
| `GetRotation2D()` / `SetRotation2D(r)` | `transform.eulerAngles.z` (radianes) |

Mover un objeto que tiene un Rigidbody dinámico también teletransporta su cuerpo físico.

### Jerarquía

| Método | Unity |
| --- | --- |
| `GetParent()` | `transform.parent` |
| `SetParent(otro)` / `ClearParent()` | `transform.SetParent` |
| `GetChildren()` | recorrer `transform` |
| `FindChild(nombre)` | `transform.Find` (busca en todos los descendientes) |

La transformación de un hijo sigue a la de su padre. Los cuerpos físicos
dinámicos deben ser objetos raíz (sin padre).

### Componentes

```cpp
T* GetComponent<T>()      // nullptr si no existe
T* AddComponent<T>()      // lo añade (o devuelve el existente)
bool HasComponent<T>()
void RemoveComponent<T>()
B* GetBehaviour<B>()      // un script de este objeto
B* AddBehaviour<B>(args)  // adjuntar un script desde código (Awake se ejecuta ya)
std::vector<Behaviour*> GetBehaviours()
```

Atajos: `SetVelocity2D`, `GetVelocity2D`, `AddForce2D`, `AddImpulse2D`,
`SetVelocity`, `GetVelocity`, `AddForce`, `AddImpulse`, `SetSprite(ruta)`,
`SetSpriteColor(color)`, `PlayAnimation()`, `StopAnimation()`, `PlayAudio()`,
`StopAudio()`.

## Lista de componentes

Cada componente es una estructura simple; cambia sus campos directamente.

### Renderizado

**CameraComponent** (cámara 3D en perspectiva) – `Camera.VerticalFovRadians`,
`Camera.NearPlane`, `Camera.FarPlane`, `Primary`. La cámara mira hacia el eje
adelante (+Z) de la entidad.

**Camera2DComponent** – `OrthographicSize` (la mitad de la altura visible, en
unidades), `Background`, `ClearBackground`, `Primary`. Con una Camera 2D en la
escena, los sprites usan unidades del mundo. Ver [07-2d.md](07-2d.md).

**LightComponent** – luz direccional: `Color`, `Intensity`. Dirección = eje
adelante de la entidad.

**MeshRendererComponent** – `ModelPath` (glTF/GLB/FBX/OBJ dentro de Assets), o
vacío para una primitiva; `MaterialOverride.BaseColor`,
`MaterialOverride.BaseColorTexturePath`, `HasMaterialOverride`. Sin modelo, la
forma sale del nombre o del collider: *Sphere*, *Capsule*, *Cylinder*, *Plane*,
*Quad*; si no, un cubo.

**SpriteRenderer2DComponent** – `TexturePath` (PNG/JPG/BMP dentro de Assets;
vacío = color sólido), `Size`, `Tint`, `Layer` (orden de dibujo, mayor encima),
`FlipX`, `FlipY`.

**SpriteAnimatorComponent** – `FramePaths` (una imagen por fotograma),
`FramesPerSecond`, `Loop`, `Playing`; en ejecución `CurrentFrame`, `Time`.

### Audio

**AudioSourceComponent** – `ClipPath` (.wav/.ogg), `Volume`, `Loop`, `PlayOnAwake`.
Ver [10-audio.md](10-audio.md).

### Interfaz

**CanvasComponent**, **RectTransformComponent**, **UIImageComponent**,
**UITextComponent**, **UIButtonComponent**. Ver [09-interfaz.md](09-interfaz.md).

### Física

**RigidBody2DComponent**, **BoxCollider2DComponent**, **CircleCollider2DComponent**,
**RigidBody3DComponent**, **BoxCollider3DComponent**, **SphereCollider3DComponent**,
**CapsuleCollider3DComponent**. Ver [06-fisica.md](06-fisica.md).

## Ejemplo: construir un objeto desde código

```cpp
GameObject wall = CreateGameObject("Wall");
wall.SetPosition({ 0.0f, -4.0f, 0.0f });
auto* sprite = wall.AddComponent<SpriteRenderer2DComponent>();
sprite->Size = { 10.0f, 1.0f };
sprite->Tint = Color::Gray();
wall.AddComponent<BoxCollider2DComponent>()->Size = { 10.0f, 1.0f };  // collider estático
wall.SetTag("Wall");
```

## Acceso directo

`gameObject.GetEntity()` devuelve el `SceneEntity*` con todos los campos
(`Transform.LocalTransform`, componentes opcionales, `Scripts`, `Children`...).
`GetScene()` devuelve la `Scene&`. No guardes estos punteros entre fotogramas.
