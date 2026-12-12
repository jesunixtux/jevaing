# 3. Scripts con Behaviours

Un **Behaviour** es el `MonoBehaviour` de Jevaing: una clase C++ adjunta a un
GameObject que recibe llamadas del motor.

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

## Reglas

1. Un archivo `.cpp` por script, con una clase que hereda de `Jevaing::Behaviour`.
2. Termina el archivo con `JEVAING_BEHAVIOUR(NombreDeLaClase)`. Registra la clase
   con la ruta del propio archivo, así que renombrarlo o moverlo sigue funcionando.
3. Adjunta el archivo a entidades en el editor (o añade
   `script=Source/Health.cpp` a la entidad en el archivo `.scene`).
4. Cada entidad recibe **su propia instancia**. Las variables miembro son por objeto.
5. Si un archivo contiene varias clases Behaviour, al adjuntarlo se crea la que se
   llama como el archivo; las demás se pueden añadir desde código con `AddBehaviour<T>()`.

`JEVAING_BEHAVIOUR_AT(Clase, "Source/Otra/Ruta.cpp")` registra con una ruta explícita.

> Las variables públicas **no** aparecen en el Inspector ni se guardan en la
> escena (los "serialized fields" de Unity). Pon valores por defecto en la clase
> o lee los valores de componentes, tags o nombres. Ver [17-limitaciones.md](17-limitaciones.md).

## Ciclo de vida

En el orden en que el motor las llama:

| Función | Cuándo |
| --- | --- |
| `Awake()` | Una vez, cuando el objeto se crea/carga y está activo. Dentro de `Instantiate` se ejecuta al momento. |
| `OnEnable()` | Después de Awake y cada vez que el objeto/behaviour vuelve a activarse. |
| `Start()` | Una vez, justo antes del primer `Update` de este behaviour. |
| `FixedUpdate(float fixedDt)` | A ritmo fijo (60 Hz por defecto), antes de cada paso de física. Aplica fuerzas aquí. |
| `OnCollision…` / `OnTrigger…` | Tras el paso de física que produjo el contacto. |
| `Update(float dt)` | Cada fotograma. `dt` está escalado por `Time::TimeScale()`. |
| `LateUpdate(float dt)` | Cada fotograma, después de todos los `Update` y de la física. Para cámaras. |
| `OnGUI(Graphics2D& gui)` | En cada fotograma dibujado, después de la escena. Para el HUD. |
| `OnDisable()` | Al desactivar el objeto o el behaviour, y antes de destruirlo. |
| `OnDestroy()` | Al destruir el objeto o al descargar su escena. |

Orden de un fotograma: sincronización (Awake/OnEnable de objetos nuevos) → audio
PlayOnAwake → eventos de botones UI (`OnClick`) → funciones antiguas
`RegisterScript` → `Start`/`Update` → temporizadores `Invoke` → animación de
sprites → `FixedUpdate` + física + colisiones (0..n veces) → `LateUpdate` →
`Destroy` diferidos.

Pon `Enabled = false` en un behaviour para detener su
`Update`/`FixedUpdate`/`LateUpdate`/`OnGUI` (recibe `OnDisable`). Al volver a
`true` recibe `OnEnable`.

## El miembro `gameObject`

Dentro de un Behaviour, `gameObject` es un manejador de la entidad a la que está adjunto:

```cpp
void Update(float dt) override
{
    gameObject.Translate({ 0.0f, 1.0f * dt, 0.0f });   // transform.Translate
    if (gameObject.GetPosition().Y > 5.0f)              // transform.position
        gameObject.SetActive(false);                    // gameObject.SetActive
    Debug::Log(gameObject.GetName(), " tag=", gameObject.GetTag());
}
```

En [04-gameobjects-y-componentes.md](04-gameobjects-y-componentes.md) está todo
lo que puede hacer un `GameObject`.

## Componentes desde un Behaviour

```cpp
auto* sprite = GetComponent<SpriteRenderer2DComponent>();   // nullptr si no existe
if (sprite) sprite->Tint = Color::Red();

auto* body = AddComponent<RigidBody2DComponent>();          // lo añade si falta
body->GravityScale = 0.0f;

Health* health = GetBehaviour<Health>();                    // otro script del mismo objeto
```

## Buscar otros objetos

```cpp
GameObject player = Find("Player");                    // GameObject.Find (por nombre)
GameObject boss   = FindWithTag("Boss");               // GameObject.FindWithTag
std::vector<GameObject> enemies = FindGameObjectsWithTag("Enemy");
GameManager* manager = FindObjectOfType<GameManager>(); // Object.FindObjectOfType
std::vector<Coin*> coins = FindObjectsOfType<Coin>();
```

Los `Find*` solo devuelven objetos activos que no se están destruyendo. Un
`GameObject` se convierte a `bool`: `if (player) { ... }`.

Hablar con otro script:

```cpp
if (GameObject player = FindWithTag("Player"))
    if (Health* health = player.GetBehaviour<Health>())
        health->TakeDamage(1);
```

## Crear y destruir objetos

```cpp
// Copiar un objeto existente (y sus hijos) – Object.Instantiate
GameObject copy = Instantiate(gameObject, { 2.0f, 0.0f, 0.0f });

// Crear desde un prefab dentro de Assets/
GameObject bullet = Instantiate("Prefabs/Bullet.prefab", gameObject.GetPosition());
bullet.GetBehaviour<Bullet>()->Direction = { 1.0f, 0.0f };   // Awake ya se ejecutó

// Objeto vacío construido desde código
GameObject marker = CreateGameObject("Marker");
marker.AddComponent<SpriteRenderer2DComponent>()->Tint = Color::Green();

// Destruir al final de este fotograma, o tras un retraso
Destroy(bullet);
Destroy(bullet, 2.0f);
gameObject.Destroy();          // destruirme a mí mismo
```

Destruir un objeto destruye también a sus hijos y les envía `OnDisable` y `OnDestroy`.

## Temporizadores: Invoke e InvokeRepeating

Jevaing usa lambdas en lugar de nombres de métodos:

```cpp
void Start() override
{
    Invoke([this] { Explode(); }, 3.0f);                    // una vez a los 3 s
    InvokeRepeating([this] { SpawnEnemy(); }, 1.0f, 2.5f);  // a 1 s y luego cada 2,5 s
}

void OnDisable() override { CancelInvoke(); }
```

Los temporizadores usan el tiempo escalado, así que se pausan con
`Time::SetTimeScale(0)`. Se cancelan solos cuando se destruye el behaviour.

## Física e interfaz

```cpp
void OnCollisionEnter2D(const Collision2D& collision) override
{
    if (collision.Other.CompareTag("Enemy")) TakeDamage(1);
}

void OnTriggerEnter2D(const GameObject& other) override
{
    if (other.CompareTag("Coin")) Destroy(other);
}

void OnClick() override   // se pulsó un Button de UI de esta misma entidad
{
    SceneManager::LoadScene("level1");
}
```

Versiones 3D: `OnCollisionEnter(const Collision3D&)`, `OnCollisionExit`,
`OnTriggerEnter(const GameObject&)`, `OnTriggerExit`. En 2D,
`Collision2D.Normal` apunta desde este objeto hacia el otro.

## Mensajes de depuración

```cpp
Debug::Log("Puntos: ", score, " vidas: ", lives);
Debug::LogWarning("Poca vida");
Debug::LogError("Falta el prefab");
```

Los mensajes aparecen en la Console del editor y en la salida estándar.

## Consejos

- Lee `GetButtonDown`/`GetKeyDown` en `Update`, guarda un indicador y úsalo en
  `FixedUpdate` (puede ejecutarse 0 o varias veces por fotograma).
- No guardes un `SceneEntity*` entre fotogramas: crear o destruir entidades las
  mueve en memoria. Guarda un `GameObject` (guarda el id).
- El puntero de `GetComponent<T>()` es válido hasta que se cree o destruya otra
  entidad. Vuelve a pedirlo cuando lo necesites.

## Scripts antiguos con funciones

Los proyectos anteriores usan funciones registradas con
`Jevaing::RegisterScript("Source/Mover.cpp", Update)`, donde
`void Update(Scene&, EntityId, double)`. Siguen funcionando cada fotograma para
entidades activas, pero el código nuevo debe usar Behaviours.
