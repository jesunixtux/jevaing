# 2. El editor

`JevaingEditor.exe` tiene una distribución parecida al editor de Unity (no es
una copia). Los paneles se pueden acoplar donde quieras y mostrar/ocultar desde
el menú **Windows**.

| Panel | Equivalente en Unity | Para qué sirve |
| --- | --- | --- |
| Hierarchy | Hierarchy | Entidades de la escena, árbol padre/hijo, crear/borrar, arrastrar scripts a objetos |
| Scene | Scene view | Vista previa con navegación de cámara y gizmos de transformación |
| Game | Game view | Muestra el juego mientras está en Play |
| Inspector | Inspector | Nombre, activo, tag, capa, Transform y todos los componentes |
| Project | Project | Archivos de Assets, Scenes y Source; crear, renombrar, duplicar, borrar |
| Console | Console | Mensajes del motor y del juego (`Debug::Log`) |
| Build Settings | Build Settings | Escenas incluidas, escena inicial, exportar para Windows |

## Edit, Simulate y Play

| Modo | Qué se ejecuta | Compila C++ |
| --- | --- | --- |
| **EDIT** | Nada. Los cambios se guardan con la escena. | No |
| **SIMULATE** | La física sobre una copia de la escena dentro del editor. **Los scripts no se ejecutan.** | No |
| **PLAY** | Tu juego compilado con una copia temporal de la escena abierta. | Sí |

- **Play** compila tu proyecto en segundo plano (el editor sigue respondiendo) y
  después inicia el juego. Los errores de compilación aparecen en Game y en Console.
- **Stop** cierra el juego. Nada de lo ocurrido en Play se guarda, como en Unity.
- Play usa también los cambios sin guardar; el archivo de la escena no se modifica.

## Inspector

La cabecera muestra:

- la **casilla de activo** (`GameObject.SetActive`): los objetos inactivos no se
  dibujan, no tienen física y sus Behaviours reciben `OnDisable` y no reciben `Update`;
- el **nombre**;
- el **tag** (`Untagged`, `Player`, `Enemy`, `MainCamera`... cualquier texto),
  que usan `CompareTag` y `FindWithTag`;
- la **capa** (0–31), libre para tu uso.

**Add Component** muestra todos los componentes por grupos:

- Rendering: Camera, Camera 2D, Light, Mesh Renderer, Sprite Renderer, Sprite Animator
- Audio: Audio Source
- UI: Canvas, Rect Transform, Image, Text, Button
- Physics 2D: Rigidbody 2D, Box Collider 2D, Circle Collider 2D
- Physics 3D: Rigidbody, Box Collider, Sphere Collider, Capsule Collider

Cada componente tiene un menú ⋮ (o clic derecho) con *Remove Component*. La
rotación se edita en grados (las escenas guardan radianes). **Quick physics
2D… / 3D…** añade combinaciones habituales (suelo estático, cuerpo dinámico +
collider). **Physics checks** avisa de configuraciones que no funcionarán como esperas.

## Scripts

1. En **Project**, selecciona una carpeta y usa **Create + → C++ Script**. Ponle
   el nombre de la clase, por ejemplo `PlayerMovement.cpp`. El editor escribe:

   ```cpp
   #include <Jevaing/Jevaing.h>
   using namespace Jevaing;

   class PlayerMovement : public Behaviour
   {
   public:
       float Speed = 2.0f;
       void Start() override { Debug::Log("PlayerMovement started on ", gameObject.GetName()); }
       void Update(float deltaTime) override
       {
           const float x = Input::GetAxis("Horizontal");
           const float y = Input::GetAxis("Vertical");
           gameObject.Translate({ x * Speed * deltaTime, y * Speed * deltaTime, 0.0f });
       }
   };

   JEVAING_BEHAVIOUR(PlayerMovement)
   ```

2. Haz doble clic en el archivo para editarlo con tu editor de código.
3. Arrastra el `.cpp` desde Project a un objeto de Hierarchy, o a **Inspector →
   Scripts**, o selecciónalo y pulsa **Attach selected script**.
4. El Inspector muestra `[ok]` si el archivo registra un Behaviour, o `[!]` con
   el motivo (archivo inexistente, sin `JEVAING_BEHAVIOUR`).
5. Pulsa **Play**.

Puedes adjuntar el mismo script a muchos objetos (cada uno tiene su propia
instancia) y varios scripts a un mismo objeto.

## Navegador de proyecto

- Árbol de carpetas, ruta, búsqueda, iconos y miniaturas de imágenes.
- Clic derecho: Open, Show in Explorer, Copy Relative Path, Create, Rename (F2),
  Duplicate (Ctrl+D), Delete (Supr, va a la Papelera).
- Doble clic en un `.scene` lo abre en el editor.
- Renombrar un script actualiza sus referencias en la escena abierta.

## Build Settings

Elige las escenas incluidas en la build y la escena inicial, y pulsa
**Build Windows Desktop x64**. Ver [15-compilar-y-publicar.md](15-compilar-y-publicar.md).

## Atajos de teclado

| Tecla | Acción |
| --- | --- |
| Ctrl+S | Guardar la escena |
| F10 | Avanzar un fotograma con la simulación en pausa |
| F2 / Ctrl+D / Supr | Renombrar / duplicar / borrar en Project |
| Rueda, arrastrar con botón central/derecho | Zoom y desplazamiento en Scene |

## Límites actuales del editor

- Las vistas Scene y Game en modo edición son previsualizaciones del editor; el
  renderizador DirectX real es el que ves en Play.
- Todavía no hay Deshacer/Rehacer. Guarda a menudo (Ctrl+S).
- Los prefabs se crean desde código (`Scene::SavePrefab`) o a mano; todavía no se
  pueden crear arrastrando en el editor. Ver [11-escenas-prefabs-guardado.md](11-escenas-prefabs-guardado.md).
