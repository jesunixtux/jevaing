# 2. The editor

`JevaingEditor.exe` is laid out like Unity's editor (it is not a copy). The
panels can be docked anywhere and shown/hidden from the **Windows** menu.

| Panel | Unity equivalent | What it does |
| --- | --- | --- |
| Hierarchy | Hierarchy | Entities of the open scene, parent/child tree, create/delete, drag scripts onto objects |
| Scene | Scene view | Editor preview with camera navigation and transform gizmos |
| Game | Game view | Shows the running game while in Play |
| Inspector | Inspector | Name, active flag, tag, layer, Transform and every component |
| Project | Project | Files under Assets, Scenes and Source; create, rename, duplicate, delete |
| Console | Console | Engine and game logs (`Debug::Log`) |
| Build Settings | Build Settings | Scenes in build, startup scene, Windows export |

## Edit, Simulate and Play

| Mode | What runs | Compiles C++ |
| --- | --- | --- |
| **EDIT** | Nothing. Changes are saved with the scene. | No |
| **SIMULATE** | Physics on a copy of the scene inside the editor. **Scripts do not run.** | No |
| **PLAY** | Your compiled game with a temporary copy of the open scene. | Yes |

- **Play** compiles your project in the background (the editor stays responsive)
  and then starts the game. Compile errors appear in the Game panel and in Console.
- **Stop** closes the game. Nothing that happened in Play is saved, like Unity.
- Play uses unsaved scene changes too; the scene file itself is not modified.

## Inspector

The header shows:

- the **active checkbox** (`GameObject.SetActive`) – inactive objects are not
  drawn, have no physics and their Behaviours receive `OnDisable` and no `Update`;
- the **name**;
- the **tag** (`Untagged`, `Player`, `Enemy`, `MainCamera`... any text) used by
  `CompareTag` and `FindWithTag`;
- the **layer** (0–31), free for your own use.

**Add Component** lists every component by group:

- Rendering: Camera, Camera 2D, Light, Mesh Renderer, Sprite Renderer, Sprite Animator
- Audio: Audio Source
- UI: Canvas, Rect Transform, Image, Text, Button
- Physics 2D: Rigidbody 2D, Box Collider 2D, Circle Collider 2D
- Physics 3D: Rigidbody, Box Collider, Sphere Collider, Capsule Collider

Each component has a ⋮ menu (or right-click) with *Remove Component*. Rotation is
edited in degrees (scenes store radians). **Quick physics 2D… / 3D…** add common
combinations (static ground, dynamic body + collider). **Physics checks** warns
about setups that will not behave as expected.

### Visual collider editing

Box/Circle Collider 2D and Box/Sphere/Capsule Collider 3D have an **Edit
Collider** checkbox. While it is on, Scene View draws yellow drag handles on
top of the collider wireframe: dragging a box edge/face resizes it on that
axis while the opposite edge/face stays put (like Unity); dragging the radius
handle resizes a circle/sphere/capsule uniformly; the white handle at the
centre drags the Offset. Handles respect the entity's rotation and scale.
Each collider also has **Reset** (defaults) and, for 2D shapes, **Fit to
Sprite** (matches the entity's Sprite Renderer size). Sizes never go below a
small minimum, so a collider cannot be dragged to zero or negative.

## Scripts

1. In **Project**, select a folder and use **Create + → C++ Script**. Name it
   like the class, e.g. `PlayerMovement.cpp`. The editor writes:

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

2. Double-click the file to edit it in your code editor.
3. Drag the `.cpp` from Project onto an object in Hierarchy, or onto
   **Inspector → Scripts**, or select it and press **Attach selected script**.
4. Inspector shows `[ok]` when the file registers a Behaviour, or `[!]` with the
   reason (missing file, no `JEVAING_BEHAVIOUR`).
5. Press **Play**.

You can attach the same script to many objects (each gets its own instance) and
several scripts to one object.

## Project browser

- Folder tree, breadcrumbs, search, icons and image thumbnails.
- Right-click: Open, Show in Explorer, Copy Relative Path, Create, Rename (F2),
  Duplicate (Ctrl+D), Delete (Del, goes to the Recycle Bin).
- Renaming a script updates the references in the open scene.

## Real rendering in Game and Scene views

Both the **Game** panel's Edit/Simulate-mode preview and **Scene View** now
render with the real DirectX 11 pipeline (an offscreen render target per
panel): sprites, 3D meshes, lighting, skybox and UI look exactly like Play.
Game calls the exact same `Scene::Render` the compiled game calls, through
the scene's own camera. Scene View renders through the editor's own free
camera (yaw/pitch/zoom) instead, via an explicit camera override
(`Scene::Render(..., cameraOverride)`); its gizmos, collider wireframes and
grid are computed from that same camera matrix, so they line up with the
real image pixel for pixel. The one gap: the Orthographic toggle in Scene
View still uses the older ImDrawList preview, since this engine has no real
orthographic camera yet; it falls back automatically.

## Project Settings

**Window menu → Project Settings** sets the game's identity (name, studio,
version, description, product ID) and window behaviour (initial resolution,
fullscreen, resizable). **Browse...** under Icon converts any PNG/BMP/JPG/ICO
into a multi-size `.ico` stored at `Assets/Icon/icon.ico` inside *this*
project; it never changes the editor's own icon. The icon then shows in the
Play window's title bar/taskbar and is embedded into exported executables.
Press **Save Project Settings** to write these to `jevaing.project`.

## Undo and Redo

**Ctrl+Z** undoes, **Ctrl+Y** or **Ctrl+Shift+Z** redoes (also under **Edit**).
Undo/Redo covers scene edits: creating/deleting GameObjects, transforms,
component add/remove, collider editing, reparenting, renames and other
Inspector field edits. A whole slider/gizmo/collider drag held across many
frames is still a single Undo, not one per frame. It only applies to the Edit
Scene; Play/Simulate keep their own separate history (Stop already restores
the Edit Scene). Opening another project or scene clears the history.

## Build Settings

Choose the scenes included in the build and the startup scene, then
**Build Windows Desktop x64**. See [15-build-and-publish.md](15-build-and-publish.md).

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| F10 | Step one frame while simulating paused |
| F2 / Ctrl+D / Del | Rename / duplicate / delete in Project |
| Mouse wheel, middle/right drag | Zoom and pan the Scene view |

## Current editor limits

- Scene and Game previews in Edit mode are drawn by the editor; the real DirectX
  renderer is what you see in Play.
- No Undo/Redo yet. Save often (Ctrl+S).
- Prefabs are created from code (`Scene::SavePrefab`) or written by hand; there is
  no drag-to-create-prefab in the editor yet. See [11-scenes-prefabs-saving.md](11-scenes-prefabs-saving.md).
