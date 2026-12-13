# Jevaing

Jevaing is an experimental open-source graphics and game engine written in C++17 and built with CMake, with a Unity-style workflow: scenes made of GameObjects, components, `Behaviour` scripts (`Start`/`Update`/`OnCollisionEnter`/...), prefabs, 2D/3D physics, audio and a UI system, driven from an editor with Play/Build.

Windows desktop is the only graphical platform currently implemented; the editor's Play Mode compiles and runs the project's real compiled game code. macOS/Linux build the engine core headlessly. Lua, native mod execution and encrypted project recovery remain pending; see [docs/en/17-limitations.md](docs/en/17-limitations.md) / [docs/es/17-limitaciones.md](docs/es/17-limitaciones.md) for the full list.

**Start here:** [docs/README.md](docs/README.md) — full engine documentation and tutorials in English and Spanish. See also [architecture](ARCHITECTURE.md), [roadmap](ROADMAP.md) and [reference docs](docs/reference/) (build guide, C API, modding, test status).

Try the playable samples [CoinRush2D](Samples/CoinRush2D/README.md) (2D) and [Roller3D](Samples/Roller3D/README.md) (3D), or the earlier [SkyDodge2D](Samples/SkyDodge2D/README.md). SkyDodge2D's Windows Release ZIP is generated locally at `Samples/SkyDodge2D/Builds/SkyDodge2D-Windows-x64-Release.zip`; the portable build needs no Jevaing or Visual C++ Redistributable installation on the target PC. The procedural 3D skybox is described in [SKYBOX.md](docs/reference/SKYBOX.md).

> **Current version:** `0.0.14`
>
> **Codename:** `TBD`
>
> **Status:** early prototype, not production ready.

## What 0.0.14 Adds

Jevaing 0.0.14 turns the editor prototype into a more functional Unity-style mockup on top of the existing build-target foundations:

- `JevaingEditor.exe` as a separate executable.
- Dear ImGui docking UI for Project Browser, Hierarchy, Scene, Game, Inspector, Project, Console and Build Settings.
- Project creation from a portable C/C++ CMake template.
- Scene save/load through the existing runtime `Scene` format.
- Edit Mode / Play Mode separation with snapshot restore.
- Scene View camera navigation with reset, zoom, mouse wheel zoom, and middle/right mouse panning.
- Play Mode edits run against a runtime scene copy; Stop discards runtime changes and restores the editable scene.
- Windows Desktop x64 build target that creates an external game executable.
- Neutral public gamepad API backed by XInput on Windows.
- Experimental Xbox Dev Mode / UWP target entry and `Samples/XboxSmokeTest`.
- Xbox GDK target detection/preparation without private SDK code.

0.0.10 physics remains in place: Box2D 3.1.1 and Jolt 5.6.0 are real private backends behind neutral Jevaing APIs.

## Editor

Build and open:

```powershell
cmake -S . -B build
cmake --build build --config Debug
.\bin\Debug\JevaingEditor.exe
```

Headless editor info:

```powershell
.\bin\Debug\JevaingEditor.exe --editor-info
```

The editor currently provides:

- Project Browser: create/open project.
- Hierarchy: select, create, delete and parent/child display.
- Inspector: edit name/transform and add/remove core components.
- Scene View: editor-rendered grid/bounds preview with independent view pan/zoom.
- Project/Assets: scans assets/scenes.
- Project/Hierarchy: create a C++ script, drag it onto any entity, and manage attached scripts in Inspector. Scene files preserve the attachments.
- Console: receives `Logger` events through an internal sink while stdout/stderr still work.
- Play/Pause/Step/Stop: runs a runtime scene snapshot and restores edit state on Stop.
- 2D/3D project mode selector for editor previews and prototyping workflow.
- GameObject creation menu for Cube, Sphere, Capsule, Cylinder, Plane, Quad, Sprite and Circle.
- Scene/Game run side by side in Play Mode; Scene edits affect the runtime snapshot while Game previews the result.
- Stop always discards Play Mode changes, including deleted entities or component edits, and returns to the edit scene.
- Windows menu: show/hide editor panels from the top menu bar.
- Unsaved scene warning before closing the editor, closing a project or loading another project/scene.
- Build Settings: Windows Desktop x64 build and target availability display.
- Building requires explicitly trusting the opened project's CMake scripts. Project and asset paths are confined to the project directory.

Known editor limitation: Scene/Game are not yet final D3D11 offscreen runtime render targets. They are MVP editor previews for selection, camera framing, primitive layout and physics feedback.

## Project Template

New projects contain:

```text
MyGame/
|-- jevaing.project
|-- Assets/
|   |-- Audio/ Models/ Prefabs/ Sprites/ Textures/
|-- Scenes/
|   `-- main.scene
|-- Source/
|   |-- Game.cpp              (main(): calls Jevaing::RunProject)
|   |-- PlayerController.cpp  (an example Behaviour script)
|   |-- GameCode.c
|   `-- GameCode.h
`-- CMakeLists.txt
```

Gameplay is written as `Behaviour` scripts (Unity's `MonoBehaviour`), attached to
entities in the editor; see [docs/README.md](docs/README.md). The generated
`CMakeLists.txt` is portable and expects `JEVAING_ENGINE_ROOT` at configure/build
time. It does not store personal absolute paths. It compiles `Source/*.cpp` and
`Source/*.c`, so projects can mix C++ gameplay code with C helper modules.

## Build Targets

Current targets:

- Windows Desktop x64: functional CMake/MSVC build target.
- Xbox Dev Mode / UWP x64: experimental testing target, environment-gated.
- Xbox One / GDK x64: future target, unavailable unless an authorized GDK environment is detected.
- Xbox Series X|S / GDK x64: future target, unavailable unless an authorized GDK environment is detected.

Xbox status is intentionally conservative:

- Xbox Dev Mode/UWP is a testing route, not commercial Game OS/GDK support.
- UWP games are no longer accepted in the Xbox Store per current Microsoft documentation.
- Xbox GDK is a separate authorized route and no private SDK headers/libraries are committed.
- Xbox is **not VERIFIED** until the package starts on real hardware and the user confirms it.

## Xbox Smoke Test

`Samples/XboxSmokeTest` is the first minimal smoke target:

- app startup
- DirectX runtime path where supported
- triangle/cube draw
- gamepad through neutral `Jevaing::Input`

Desktop smoke build from root:

```powershell
cmake --build build --config Debug --target XboxSmokeTest
.\build\Samples\XboxSmokeTest\bin\Debug\XboxSmokeTest.exe --frames 120
```

Experimental UWP configure shape, pending local SDK/package validation:

```powershell
cmake -S Samples\XboxSmokeTest -B build-xbox-smoke-uwp `
  -DCMAKE_SYSTEM_NAME=WindowsStore `
  -DCMAKE_SYSTEM_VERSION=10.0 `
  -DCMAKE_GENERATOR_PLATFORM=x64 `
  -DJEVAING_ENGINE_ROOT=<path-to-jevaing>
cmake --build build-xbox-smoke-uwp --config Debug
```

No certificate/private key is stored in the repo.

## Public API

Client games still use:

```cpp
#include <Jevaing/Jevaing.h>
```

Public runtime APIs remain backend-neutral:

- `Project`
- `Scene`
- `EntityId`
- components
- `Graphics2D` / `Graphics3D`
- keyboard, mouse, gamepad and `InputMap`
- `PhysicsWorld2D` / `PhysicsWorld3D`

The public API does not expose ImGui, Win32, DirectX, XInput, Box2D, Jolt, UWP or GDK handles.

## Gamepad

Neutral API:

```cpp
Jevaing::Input::IsGamepadConnected(0);
Jevaing::Input::IsGamepadButtonPressed(0, Jevaing::GamepadButton::A);
Jevaing::GamepadState state = Jevaing::Input::GetGamepadState(0);
```

Windows Desktop currently uses XInput 1.4 behind this API. XboxSmokeTest uses the same public API.

## External Samples

Minimal3D:

```powershell
cmake -S Samples\Minimal3D -B build-minimal3d
cmake --build build-minimal3d --config Debug
.\build-minimal3d\bin\Debug\Minimal3D.exe --frames 120
```

Physics3D:

```powershell
cmake -S Samples\Physics3D -B build-physics3d
cmake --build build-physics3d --config Debug
.\build-physics3d\bin\Debug\Physics3D.exe --frames 120
```

## Command-line Tests

Core and physics:

```powershell
.\bin\Debug\JevaingSandbox.exe --self-test
.\bin\Debug\JevaingSandbox.exe --runtime-test
.\bin\Debug\JevaingSandbox.exe --scene-serialization-test
.\bin\Debug\JevaingSandbox.exe --hierarchy-test
.\bin\Debug\JevaingSandbox.exe --physics-info
.\bin\Debug\JevaingSandbox.exe --physics-fixed-step-test
.\bin\Debug\JevaingSandbox.exe --physics-3d-test
.\bin\Debug\JevaingSandbox.exe --physics-3d-stack-test
.\bin\Debug\JevaingSandbox.exe --physics-3d-sphere-test
.\bin\Debug\JevaingSandbox.exe --physics-3d-trigger-test
.\bin\Debug\JevaingSandbox.exe --physics-3d-raycast-test
.\bin\Debug\JevaingSandbox.exe --physics-2d-test
.\bin\Debug\JevaingSandbox.exe --physics-2d-circle-test
.\bin\Debug\JevaingSandbox.exe --physics-2d-trigger-test
.\bin\Debug\JevaingSandbox.exe --physics-2d-raycast-test
.\bin\Debug\JevaingSandbox.exe --physics-scene-serialization-test
.\bin\Debug\JevaingSandbox.exe --physics-destroy-test
.\bin\Debug\JevaingSandbox.exe --physics-hierarchy-test
```

0.0.14:

```powershell
.\bin\Debug\JevaingSandbox.exe --build-target-info
.\bin\Debug\JevaingSandbox.exe --gamepad-test
.\bin\Debug\JevaingSandbox.exe --project-template-test
.\bin\Debug\JevaingSandbox.exe --editor-scene-roundtrip-test
.\bin\Debug\JevaingSandbox.exe --playmode-restore-test
.\bin\Debug\JevaingSandbox.exe --windows-build-test
.\bin\Debug\JevaingSandbox.exe --xbox-build-environment-test
.\bin\Debug\JevaingEditor.exe --editor-info
```

Visual/editor tests still require a person. A passing exit code only means the runtime initialized, ran and shut down cleanly.

## Build Options

```powershell
cmake -S . -B build-runtime -DJEVAING_BUILD_EDITOR=OFF
cmake --build build-runtime --config Debug

cmake -S . -B build-nophysics `
  -DJEVAING_ENABLE_PHYSICS_2D=OFF `
  -DJEVAING_ENABLE_PHYSICS_3D=OFF
cmake --build build-nophysics --config Debug
```

`JEVAING_BUILD_EDITOR=OFF` avoids fetching/compiling Dear ImGui.

### macOS and Linux portability smoke build

The portable core, scene serialization and physics layers can be compiled on
macOS and Linux without Win32 or DirectX. These presets intentionally use the
null renderer and headless window until the native Metal/Vulkan UI backends are
implemented:

```bash
# Apple Silicon Mac
cmake --preset macos-arm64
cmake --build --preset macos-arm64
./bin/Release/JevaingSandbox --renderer null --frames 2

# Universal macOS binary (Apple Silicon + Intel)
cmake --preset macos-universal
cmake --build --preset macos-universal

# Linux x64
cmake --preset linux-x64
cmake --build --preset linux-x64
./bin/Release/JevaingSandbox --renderer null --frames 2
```

This validates portability of the engine core; it does not claim that the
graphical editor or GPU renderer is already native on those platforms.

## Validation Checklist

Automated:

```powershell
git pull origin main
cmake -S . -B build
cmake --build build --config Debug --clean-first
.\bin\Debug\JevaingSandbox.exe --self-test
.\bin\Debug\JevaingSandbox.exe --physics-info
.\bin\Debug\JevaingSandbox.exe --project-template-test
.\bin\Debug\JevaingSandbox.exe --playmode-restore-test
.\bin\Debug\JevaingSandbox.exe --windows-build-test
.\bin\Debug\JevaingSandbox.exe --xbox-build-environment-test
```

Manual editor validation:

1. Open `JevaingEditor.exe`.
2. Create a project.
3. Open `Scenes/main.scene`.
4. Create/edit entities.
5. Add `RigidBody3D` and `BoxCollider3D`.
6. Press Play and verify physics moves the cube.
7. Press Stop and verify edit transforms restore.
8. Save.
9. Build Windows Desktop x64.
10. Run the generated game executable.

Manual Xbox validation:

1. Configure the Xbox Dev Mode/UWP smoke target with the local SDK.
2. Build/package locally.
3. Install via official Xbox Developer Mode tooling.
4. Confirm the package starts on the console.

Until step 4 is confirmed by the user, Xbox remains **PENDING HARDWARE VALIDATION**.

## Current Limitations

- Game and Scene views now render with the real DirectX 11 pipeline (offscreen render targets) in Edit/Simulate mode too, not just Play; Scene View's free camera, gizmos and collider wireframes align with the real image since they share the same camera matrix. The Scene View orthographic toggle still falls back to the older preview renderer (no real orthographic camera yet).
- Transform and orientation gizmos are available; local/global coordinates, multi-selection and vertex snapping remain pending.
- `JEVAING_FIELD` serializes a Behaviour's `float`/`int`/`bool` fields per object, but there is no Inspector UI to edit them yet (edit saved values by hand in the `.scene` file for now); prefabs are created from code or by hand, with no visual prefab editing mode; no animation editor or full material editor.
- No hot reload: changing a script requires Play to recompile. Undo/Redo
  (Ctrl+Z/Ctrl+Y) covers scene edits in the Edit Scene only.
- Xbox Dev Mode/UWP packaging is environment-gated and not hardware-verified.
- Xbox GDK targets are detection/preparation only.
- Dynamic physics bodies under parent entities remain rejected.
- macOS/Linux core builds are supported headlessly; native Metal/Vulkan rendering and the graphical editor remain pending.

See [docs/en/17-limitations.md](docs/en/17-limitations.md) for the full list.

## License

Jevaing is licensed under the MIT License.
