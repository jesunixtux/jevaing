# Editor / Editor

The Windows ImGui editor has Project Browser, Hierarchy, Scene, Game, Inspector, Project, Console and Build Settings panels, 2D/3D preview modes, component editing and Play/Simulate/Pause/Step/Stop controls. Build Settings lists project scenes, lets the developer choose the included scenes and startup scene, and requires explicit project build trust.

## Edit, Simulate and Play

The look is inspired by Unity (not a copy): Segoe UI text, a neutral dark-grey palette with blue selection, a toolbar under the menu with **Play / Pause / Step** centred and **Simulate** next to them, a mode label on the left and the build target on the right. The status bar shows the project, scene (`*` when unsaved), mode and the last Console message (click it to open Console); it no longer overlaps docked panels.

The toolbar and status bar are tinted and labelled by mode:

| Mode | Colour | What runs | Compiles C++ |
| --- | --- | --- | --- |
| EDIT | grey | Nothing; edits are saved with the scene | No |
| COMPILING | amber | CMake/MSBuild in the background | Yes |
| SIMULATE | blue (amber when paused) | Editor-side scene copy: physics, hierarchy | **No** — attached scripts do not run |
| PLAY | green | The project's compiled game executable | Yes |

**Play** builds the project's C/C++ code in a background thread, so the editor stays responsive. The Game panel and toolbar show the current phase (configuring, compiling, staging), elapsed time and the last build line; *Show build log* shows the full output. **Cancel** terminates the whole CMake/MSBuild process tree. Compiler and CMake errors are listed in the Game panel and in Console. Play stages a temporary copy of the open scene, including unsaved changes; the scene file is not modified. The game window is embedded in the Game panel when Windows allows it; otherwise it stays in its own window. **Stop** closes the game and returns to EDIT. The game runs inside a kill-on-close job object, so it cannot outlive the editor.

Play builds are staged in `<project>/.jevaing-play/<editor process id>`, outside `Builds/`, so exports never contain Play leftovers. Stale folders from closed editors are removed automatically. If an older game still locks its executable, the copy is renamed aside and replaced. Builds that share `.jevaing-build` are serialized, so two editors (or Play and Build) do not corrupt each other.

**Simulate Scene** runs physics on a copy of the scene in the editor, without compiling. Pause/Resume and **Step** (or F10) advance one 1/60 s frame. Stop restores the edit scene.

## Inspector

Each component is a collapsible header with a **⋮** menu (or right-click) that holds *Remove Component*. Position/Rotation/Scale fields carry red/green/blue axis markers and Rotation is shown in degrees (scenes still store radians). Attached scripts appear in a *Scripts* section after the components, and **Add Component** lists components by group with friendly names, greying out the ones already present. Hierarchy rows have small icons by object type (cube, camera, UI, sprite).

Physics components can be added individually from **Add Component** or as common combinations from **Add Physics 2D/3D**: static ground collider, dynamic body + box/circle/sphere/capsule collider. Bodies can be Static, Kinematic or Dynamic, with gravity scale/factor, linear/angular damping and enabled state. Colliders have size or radius/height, offset, trigger, friction, bounciness and density. Dynamic bodies show an estimated mass (collider area or volume × density).

**Physics checks** lists invalid or surprising combinations, for example a RigidBody without a collider (no body is created), 2D and 3D physics on one object, more than one 3D collider (only one is used: Sphere, then Capsule, then Box), a dynamic body under a parent, zero size/radius/density, or a dynamic body whose only collider is a trigger. All component fields are saved with the scene (`--component-roundtrip-test`).

When no entity is selected, Inspector shows Scene Settings for the procedural skybox (see [SKYBOX.md](SKYBOX.md)).

## C/C++ scripts

**Project > Create +** (or right-click a folder) creates `.cpp`, `.c` and `.h` files in the selected folder. Every `.c`/`.cpp` file in the project, except `.git`, `Builds`, `.jevaing-build` and `.jevaing-play`, is compiled into the game. Only `.cpp` files that call `Jevaing::RegisterScript` can be attached to objects: drag the file from Project onto an object in Hierarchy or onto Inspector > Scripts, or select it and press **Attach selected script**. Paths are stored relative to the project.

Inspector marks each attached script: missing file, no `RegisterScript` call, or a `RegisterScript` path that no longer matches the file (for example after moving it). Play also logs these warnings before compiling. Double-click any file in Project to open it with its associated application. See the [Spanish tutorial](TUTORIAL-SCRIPTS.es.md).

## Project browser

- Folder tree for the asset, scene and `Source` roots, breadcrumbs, and Backspace to go up (never above the project root).
- Search across the project roots; per-type icons (C++, C, H, SCENE, GLTF, FBX, image thumbnails, folders).
- Click to select, Ctrl+click for multiple selection, right-click for the context menu: Open, Show in Explorer, Copy Relative Path, Create, Rename (F2), Duplicate (Ctrl+D) and Delete (Del).
- Delete asks for confirmation and moves items to the Recycle Bin. The project roots, `jevaing.project`, `CMakeLists.txt` and the open scene cannot be deleted or renamed from the editor.
- Renaming or duplicating a `.cpp` updates its `RegisterScript` path; renaming updates script references in the open scene (save it to keep them).
- Every write is checked after resolving `..`, symbolic links and junctions, and refused outside the project root. Links and junctions are not shown. Write errors are reported in Console.

## Stability notes

- Log messages from background threads are queued and shown in Console on the UI thread.
- Closing the window with unsaved changes asks to Save/Discard/Cancel. Closing the project or exiting cancels a running Play build and waits for it to stop.

## Known limitations

- Scene and Game previews render with the real DirectX 11 pipeline in Edit and
  Simulate mode too (one offscreen render target per panel), not just Play,
  including Scene View's Orthographic toggle (a real orthographic camera).
- Undo/Redo covers scene edits (Ctrl+Z/Ctrl+Y); Play/Simulate are not covered
  by it (Stop already restores the Edit Scene). Prefabs, autosave and full
  project settings are pending.
- Renaming a file does not update references in scenes other than the open one.
