# Manual de Jevaing (español)

Con Jevaing puedes hacer juegos pequeños en 2D y 3D igual que en Unity:

- Una **escena** contiene **GameObjects** (en el motor se llaman *entidades*).
- Cada GameObject tiene un **Transform** y **componentes** opcionales: Sprite
  Renderer, Mesh Renderer, Camera, Camera 2D, Light, Rigidbody, Colliders,
  Audio Source, Sprite Animator, Canvas/Image/Text/Button.
- La lógica del juego va en scripts **Behaviour** (el `MonoBehaviour` de Unity),
  escritos en C++: `Awake`, `Start`, `Update`, `FixedUpdate`, `LateUpdate`,
  `OnCollisionEnter2D`, `OnTriggerEnter`, `OnGUI`, `OnClick`...
- Los objetos se crean en tiempo de ejecución con `Instantiate` (copiando otro
  objeto o desde un archivo **prefab**) y se eliminan con `Destroy`.
- Los servicios globales son como en Unity: `Time`, `Input`, `Mathf`, `Random`,
  `Debug`, `PlayerPrefs`, `SceneManager`, `Application`, `Screen`, `Audio`.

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

## Orden de lectura

1. [Primeros pasos](01-primeros-pasos.md) – compilar el motor, crear un proyecto, ejecutarlo.
2. [Editor](02-editor.md) – Hierarchy, Inspector, Project, Play, Build.
3. [Scripts](03-scripts.md) – los Behaviours y su ciclo de vida.
4. [GameObjects y componentes](04-gameobjects-y-componentes.md)
5. [Entrada (teclado, ratón, mando)](05-entrada.md)
6. [Física](06-fisica.md)
7. [Juegos 2D](07-2d.md) – Camera 2D, sprites, animación.
8. [Juegos 3D](08-3d.md) – cámaras, mallas, luces, cielo.
9. [Interfaz de usuario](09-interfaz.md) – Canvas, Image, Text, Button, OnGUI.
10. [Audio](10-audio.md)
11. [Escenas, prefabs y guardado](11-escenas-prefabs-guardado.md)
12. [Referencia de la API](12-referencia-api.md)
13. [Tutorial: un juego 2D completo](13-tutorial-2d.md)
14. [Tutorial: un juego 3D completo](14-tutorial-3d.md)
15. [Compilar y publicar](15-compilar-y-publicar.md)
16. [Si vienes de Unity](16-de-unity-a-jevaing.md) – tabla de equivalencias.
17. [Limitaciones](17-limitaciones.md) – lo que todavía no es como en Unity.

## Ejemplos

- `Samples/CoinRush2D` – arcade 2D: escena de menú, botones, prefabs, triggers,
  enemigos que rebotan, animación de sprites, sonidos y récord guardado.
- `Samples/Roller3D` – juego 3D con una bola: fuerzas, salto, objetos
  recogibles creados desde un prefab, cámara que sigue, luz y cielo.

Ambos aceptan `--logic-test` para una comprobación automática sin ventana.
