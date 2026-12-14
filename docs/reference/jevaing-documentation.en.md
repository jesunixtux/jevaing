# Jevaing Documentation

Version: `0.0.15`
Status: early prototype, not production ready

Script workflow: create a named C++ file in Project, attach it to a Hierarchy entity, then press Play to compile and run the game with the open scene. `Simulate Scene` runs physics in the editor without compiling C++. See the [script tutorial](TUTORIAL-SCRIPTS.es.md).

2026-11-25 update: project names and paths are validated; project/scene saves retain a backup; Windows export requires explicit trust for project CMake scripts, stages selected scenes and can run a two-frame export smoke test. Editor Play compiles the project's own C/C++ code and runs the real compiled game against a temporary copy of the open scene (so unsaved changes play too, without modifying the scene file). C ABI v1 remains experimental. See `TESTING.md` for executed checks.

2026-12-14 update (0.0.15, "Stability Pass"): fixed Undo/Redo data-loss and
performance bugs; Scene View's Orthographic toggle now uses a real
orthographic camera; collider editing now resolves the exact
Inspector-selected component; a Performance panel shows live FPS/draw
calls/GPU memory; 2D draw calls are now batched by texture; `--passive`
no longer carries unnecessary project-trust auto-grant; `JEVAING_FIELD`
exposes `Behaviour` fields in the Inspector via a Play-build manifest;
real TrueType/OpenType font rendering via `stb_truetype`. See
`CHANGELOG.md` for the full list.

The experimental C ABI now covers basic scenes, entities, box physics and textures. An optional Windows native module loader supports versioned C interfaces, dependency manifests and host services. Neither feature is a complete SDK or mod system.

An optional content-only mod resolver can mount compatible asset/map packages without changing base files. Games must opt in and call the resolver; Lua/native mod execution is pending.

## 1. Overview

Jevaing is an experimental C++17 game engine built with CMake. Its current focus is to provide a small but usable foundation for standalone games, engine samples, editor tooling, 2D/3D rendering, physics, and early platform target preparation.

Jevaing 0.0.15 is a finalization and stability pass over the 0.0.14 editor while keeping the 0.0.10 physics foundation in place. The engine can build an external game executable through a generated project template, and the editor can open, edit, preview (through the real DirectX 11 pipeline), play, pause, step, save, build a project, navigate the Scene view camera (perspective and orthographic), undo/redo edits, and discard Play Mode changes on Stop.

The project intentionally keeps engine APIs neutral. Client code uses Jevaing concepts such as `Scene`, components, `Graphics2D`, `Graphics3D`, `PhysicsWorld2D`, `PhysicsWorld3D`, and `Input`. Platform or backend details such as Win32, DirectX, XInput, Box2D, Jolt, ImGui, UWP, or GDK are not exposed through the public API.

## 2. Repository Layout

```text
Jevaing/
|-- Api/                 Public engine headers for game code.
|-- Engine/              Runtime implementation, renderer, assets, physics, build tooling.
|-- Editor/              JevaingEditor executable source.
|-- Sandbox/             JevaingSandbox test/sample host.
|-- Samples/             External consumer samples.
|-- geometry/            Local sample assets.
|-- Library/             Runtime library area.
|-- Documentation/       Existing documentation area.
|-- docs/                Bilingual documentation (docs/en, docs/es, docs/reference).
|-- CMakeLists.txt       Root CMake build.
|-- README.md            Main project overview.
|-- THIRD_PARTY.md       Third-party dependency notes.
`-- LICENSE
```

## 3. Build Requirements

Recommended Windows desktop setup:

- Windows 10 or newer.
- CMake 3.20 or newer.
- Visual Studio / MSVC toolchain.
- Git, because dependencies are fetched by CMake when not available locally.

Core dependencies fetched or linked by the build include:

- Assimp for model loading.
- Box2D 3.1.1 for 2D physics when enabled.
- Jolt 5.6.0 for 3D physics when enabled.
- Dear ImGui 1.92.1 docking for `JevaingEditor` when editor builds are enabled.

## 4. Build From Source

Configure and build the default Debug configuration:

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

Main outputs:

```text
bin/Debug/JevaingSandbox.exe
bin/Debug/JevaingEditor.exe
build/Samples/XboxSmokeTest/bin/Debug/XboxSmokeTest.exe
```

Useful CMake options:

```powershell
cmake -S . -B build-runtime -DJEVAING_BUILD_EDITOR=OFF
cmake --build build-runtime --config Debug

cmake -S . -B build-nophysics `
  -DJEVAING_ENABLE_PHYSICS_2D=OFF `
  -DJEVAING_ENABLE_PHYSICS_3D=OFF `
  -DJEVAING_BUILD_EDITOR=OFF `
  -DJEVAING_BUILD_XBOX_SMOKE_TEST=OFF
cmake --build build-nophysics --config Debug
```

## 5. JevaingEditor

Run the editor:

```powershell
.\bin\Debug\JevaingEditor.exe
```

Print editor capability information without opening the UI:

```powershell
.\bin\Debug\JevaingEditor.exe --editor-info
```

Current editor panels:

- `Project Browser`: create or open projects.
- `Hierarchy`: create/select entities and view parent-child relationships.
- `Scene`: editor view for selection, grid feedback, mouse-based transform editing, and independent view navigation.
- `Game`: preview of the game camera framing.
- `Inspector`: edit names, transforms, and core components.
- `Project`: Unity-style project browser for `Assets`, `Scenes`, and `Source`.
- `Console`: displays engine/editor log messages.
- `Build Settings`: choose build target/configuration and build the Windows Desktop executable.

Top menu:

- `File`: save, close project, stop play mode, exit.
- `Edit`, `GameObject`, `Assets`, `Build`, `Help`: reserved menu sections for future tooling.
- `GameObject`: create Empty objects and 2D/3D primitives such as Cube, Sphere, Capsule, Cylinder, Plane, Quad, Sprite, and Circle.
- `Windows`: show or hide editor panels.

Play controls:

- `Play`: compiles current C++ in the background and runs the game with a copy of the open scene, including unsaved edits.
- `Simulate Scene`: runs the scene and physics inside the editor without compiling C++; pause, resume and step are available here.
- `Stop`: stops the game or simulation and returns to the edit scene.

The editor warns about unsaved scene changes before exiting, closing a project, or loading another project/scene.

## 6. Scene And Game Views

`Scene` and `Game` are separate editor windows.

The `Scene` view is an editor preview. It draws a grid and simple entity bounds, allows selecting entities with the mouse, supports reset/zoom/pan navigation, and lets the user drag selected entities on the X/Y plane both in Edit Mode and in the Play Mode runtime snapshot.

The `Game` view is a camera preview. It draws a 16:9 framed preview using the scene camera as the offset reference. If a primary camera exists, it is preferred; otherwise the first camera component is used. This view is currently an MVP editor-rendered preview and is not yet the final embedded D3D11 runtime render target.

The editor has a 2D/3D mode selector in the Project Browser, Scene view, and Build Settings. In Play Mode, `Scene` and `Game` run side by side: moving, editing, or deleting an object in `Scene` affects only the runtime snapshot, while `Game` shows the preview result. Stopping Play Mode discards runtime changes and restores the editable scene.

## 7. Project Workflow

A generated project contains:

```text
MyGame/
|-- jevaing.project
|-- Assets/
|   |-- Models/
|   `-- Textures/
|-- Scenes/
|   `-- main.scene
|-- Source/
|   |-- Game.cpp
|   |-- GameCode.c
|   `-- GameCode.h
`-- CMakeLists.txt
```

The generated project CMake file expects `JEVAING_ENGINE_ROOT` at configure time and does not store personal absolute paths. New projects compile C and C++ files throughout the project, excluding build folders and `.git`.

The editor Project panel supports creating:

- C++ script files.
- C source/header files.
- Header files.
- Folders.

C and C++ files are created in the selected Project folder. Older projects may need their `GAME_SOURCES` glob updated to include folders outside `Source`.

## 8. Public Game API

Game code includes:

```cpp
#include <Jevaing/Jevaing.h>
```

Primary public concepts:

- `Game` and `GameConfig`.
- `Run(...)`.
- `Project` and `ProjectConfig`.
- `Scene` and `SceneEntity`.
- `EntityId`.
- `TransformComponent`.
- `CameraComponent`.
- `MeshRendererComponent`.
- `SpriteRenderer2DComponent`.
- 2D/3D rigid bodies and colliders.
- `Graphics2D` and `Graphics3D`.
- keyboard, mouse, gamepad, and input maps.
- `PhysicsWorld2D` and `PhysicsWorld3D`.

Public API policy:

- No ImGui types.
- No Win32 handles.
- No DirectX handles.
- No XInput handles.
- No Box2D types.
- No Jolt types.
- No UWP/GDK types.

## 9. Rendering

Current renderer work includes:

- DirectX 11 desktop renderer.
- Null renderer for headless/core validation.
- 2D drawing and 3D drawing APIs.
- Model loading through Assimp.
- Texture loading and material-oriented tests.
- Visual smoke tests for triangles, textured sprites, cube rendering, lighting, models, and mixed 2D/3D content.

The editor's Scene and Game panels render with the real DirectX 11 pipeline through their own offscreen render targets, in Edit and Simulate mode as well as Play; Scene View's Orthographic toggle is the one exception still drawn with the older ImGui-based preview, since there is no real orthographic camera yet.

## 10. Physics

Jevaing 0.0.10/0.0.15 keeps physics behind neutral public APIs.

2D physics:

- Public API: `PhysicsWorld2D`, `RigidBody2DComponent`, `BoxCollider2DComponent`, `CircleCollider2DComponent`, 2D raycasts/events.
- Backend: Box2D 3.1.1.

3D physics:

- Public API: `PhysicsWorld3D`, `RigidBody3DComponent`, `BoxCollider3DComponent`, `SphereCollider3DComponent`, `CapsuleCollider3DComponent`, 3D raycasts/events.
- Backend: Jolt 5.6.0.

Scene code works with Jevaing components and neutral physics worlds. Backend translation belongs to the backend implementation.

## 11. Input And Gamepad

Jevaing exposes neutral input APIs for keyboard, mouse, and gamepad.

Gamepad example:

```cpp
if (Jevaing::Input::IsGamepadConnected(0))
{
    Jevaing::GamepadState state = Jevaing::Input::GetGamepadState(0);
    if (Jevaing::Input::IsGamepadButtonPressed(0, Jevaing::GamepadButton::A))
    {
        // Handle A button.
    }
}
```

Windows Desktop currently uses XInput behind the public API.

## 12. Build Targets

Current target status:

- Windows Desktop x64: functional build target.
- Xbox Dev Mode / UWP x64: experimental environment-gated smoke target.
- Xbox One / GDK x64: future/preparation target, unavailable without an authorized GDK environment.
- Xbox Series X|S / GDK x64: future/preparation target, unavailable without an authorized GDK environment.

The editor can build Windows Desktop x64 projects in this pass. Other targets are listed for visibility and environment detection.

Xbox is not verified until a package starts on real Xbox hardware and the user confirms it.

## 13. Xbox Smoke Test

`Samples/XboxSmokeTest` is the first minimal Xbox-oriented smoke target:

- app startup
- DirectX runtime path where supported
- triangle/cube rendering
- gamepad through the neutral Jevaing input API

Desktop smoke:

```powershell
cmake --build build --config Debug --target XboxSmokeTest
.\build\Samples\XboxSmokeTest\bin\Debug\XboxSmokeTest.exe --frames 120
```

Experimental UWP configure shape:

```powershell
cmake -S Samples\XboxSmokeTest -B build-xbox-smoke-uwp `
  -DCMAKE_SYSTEM_NAME=WindowsStore `
  -DCMAKE_SYSTEM_VERSION=10.0 `
  -DCMAKE_GENERATOR_PLATFORM=x64 `
  -DJEVAING_ENGINE_ROOT=<path-to-jevaing>
cmake --build build-xbox-smoke-uwp --config Debug
```

No certificate, private key, or private Microsoft SDK files are committed to the repository.

## 14. Samples

Minimal3D external sample:

```powershell
cmake -S Samples\Minimal3D -B build-minimal3d
cmake --build build-minimal3d --config Debug
.\build-minimal3d\bin\Debug\Minimal3D.exe --frames 120
```

Physics3D external sample:

```powershell
cmake -S Samples\Physics3D -B build-physics3d
cmake --build build-physics3d --config Debug
.\build-physics3d\bin\Debug\Physics3D.exe --frames 120
```

These samples are important because they consume Jevaing as an external engine dependency rather than relying on internal sandbox flags.

## 15. Command-Line Validation

Core:

```powershell
.\bin\Debug\JevaingSandbox.exe --self-test
.\bin\Debug\JevaingSandbox.exe --runtime-test
.\bin\Debug\JevaingSandbox.exe --scene-serialization-test
.\bin\Debug\JevaingSandbox.exe --hierarchy-test
```

Rendering/assets:

```powershell
.\bin\Debug\JevaingSandbox.exe --renderer-info
.\bin\Debug\JevaingSandbox.exe --graphics-test
.\bin\Debug\JevaingSandbox.exe --graphics-test-3d
.\bin\Debug\JevaingSandbox.exe --texture-test
.\bin\Debug\JevaingSandbox.exe --material-test
.\bin\Debug\JevaingSandbox.exe --lighting-test
.\bin\Debug\JevaingSandbox.exe --multi-model-test
.\bin\Debug\JevaingSandbox.exe --asset-cache-test
.\bin\Debug\JevaingSandbox.exe --asset-error-test
```

Physics:

```powershell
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

Editor/build/platform:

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

## 16. Manual Editor Validation Checklist

1. Launch `JevaingEditor.exe`.
2. Create a new project.
3. Open the generated `Scenes/main.scene`.
4. Select entities in `Hierarchy`.
5. Select and drag entities in `Scene`.
6. Verify the camera-framed preview in `Game`.
7. Add/remove components in `Inspector`.
8. Create C and C++ files from the `Project` panel.
9. Press Play.
10. Press Pause.
11. Press Step.
12. Press Resume.
13. Press Stop and verify edit state is restored.
14. Modify the scene and try closing/loading another scene to verify the unsaved-changes modal.
15. Save.
16. Build Windows Desktop x64 from `Build Settings`.
17. Run the generated executable.

## 17. Known Limitations

- The editor is still an MVP and not a production editor.
- `Scene` and `Game` already render through the real DirectX 11 pipeline (see
  section 9), including Scene View's Orthographic toggle (a real orthographic
  camera).
- The Scene View has a full move/rotate/scale transform gizmo and visual
  collider-edit handles (box/circle/sphere/capsule), not just basic X/Y
  dragging.
- The `Project` panel creates code files but does not provide an integrated code editor.
- Xbox Dev Mode/UWP is not verified in hardware.
- GDK targets require authorized Microsoft tooling and are not implemented as full shipping targets.
- Visual validation still requires a person.

## 18. Troubleshooting

If the editor fails to open:

```powershell
cmake --build build --config Debug
.\bin\Debug\JevaingEditor.exe --editor-info
```

If physics commands report unavailable backends, confirm physics was not disabled in the active build directory.

If an external project cannot configure, pass `JEVAING_ENGINE_ROOT`:

```powershell
cmake -S <project> -B <project>\.jevaing-build\Windows -DJEVAING_ENGINE_ROOT=<path-to-jevaing>
```

If generated C/C++ files are not compiled, ensure they are under the project's `Source` directory.

## 19. Development Notes

Keep public API changes backend-neutral. Backend-specific implementation belongs in engine internals. Editor-only dependencies should stay linked only to `JevaingEditor`, not to external game executables.

When adding platform support, prefer small smoke tests before full engine ports. Xbox should remain marked as not verified until real hardware validation is completed by the user.
