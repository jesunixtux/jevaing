# Changelog / Registro de cambios

## Unreleased

- Security fix: pressing Play no longer silently grants the opened project's
  CMake build scripts full trust. The first Play of a session now shows an
  explicit "Trust This Project?" confirmation; the Build Settings "Trust"
  checkbox is honoured instead of being overridden. Automated/passive/smoke
  editor runs (`--passive`, `--smoke-play`, `--smoke-play-cancel`,
  `--smoke-simulate`) keep working unattended, since they only ever target
  known template/sample projects.
- CI: fix `--scene-test` being invoked with `--renderer null` (it requires a
  GPU-backed renderer by design; this always failed and was a workflow bug,
  not a product bug). It now runs in its own "GPU-backed renderer tests" step
  with `--renderer directx`. Also build and run `--logic-test` for
  `CoinRush2D` and `Roller3D` in CI, and run `--gameplay-api-test`.
- Add a Unity-style gameplay layer: `Behaviour`/`GameObject` with the full
  lifecycle (`Awake`/`OnEnable`/`Start`/`Update`/`FixedUpdate`/`LateUpdate`/
  `OnDisable`/`OnDestroy`/`OnGUI`/`OnClick`), collision/trigger callbacks,
  `Instantiate`/`Destroy`, `Find`/`FindWithTag`/`FindObjectOfType`,
  `Invoke`/`InvokeRepeating`; global services `Time`, `Screen`, `Application`,
  `Debug`, `PlayerPrefs`, `Random`, `Mathf`, `SceneManager`, `RunProject`.
  Legacy `RegisterScript` functions keep working.
- Extend `Scene` with prefabs (`InstantiatePrefab`/`SavePrefab`), deferred
  `Destroy`, active/tag/layer fields, and extend serialization accordingly.
- Add `Camera2D`, directional `Light`, `AudioSource`, `SpriteAnimator`
  components and WAV/OGG playback through XAudio2 on Windows.
- Add a `Canvas`/`RectTransform`/`UIImage`/`UIText`/`UIButton` UI system with
  anchors, immediate-mode `OnGUI` drawing, and a built-in bitmap font.
- Extend input with virtual axes/buttons, Unity-style aliases and
  `Application::SetQuitOnEscape`.
- Add playable samples `Samples/CoinRush2D` (2D) and `Samples/Roller3D` (3D)
  with menu/game scenes, prefabs, physics, audio, UI and `--logic-test`.
- Move `documents/` to `docs/reference/` and add a full bilingual manual under
  `docs/en/` and `docs/es/` (getting started, editor, scripting, GameObjects,
  input, physics, 2D, 3D, UI, audio, scenes/prefabs, API reference, two
  complete tutorials, build & publish, a Unity-to-Jevaing table and an honest
  limitations list), indexed from `docs/README.md`.

- Editor look inspired by Unity: Segoe UI font (falls back to the built-in font), neutral dark palette with blue selection, a toolbar with centred Play/Pause/Step icon buttons and Simulate, collapsible component headers with a ⋮ Remove menu, axis-coloured Vector3 fields, rotation in degrees, friendly component names in Add Component, Hierarchy icons, a scene root row and a status bar showing the last Console message. Default layout opens Scene, Inspector and Project in front.
- Fix: the status bar overlapped the bottom of docked panels; Scene View objects and gizmos could paint over the Scene toolbar.
- Editor options `--select <object name>` and `--passive` (no focus, no mouse/keyboard, no layout or recent-project changes) for screenshots and automation; smoke runs no longer add projects to the recent list.

- Editor Play: compile in a background thread with hidden CMake/MSBuild windows, phase/elapsed/last-line progress, full build log, a working **Cancel** (kills the whole process tree through a job object) and compiler/CMake errors in Game and Console.
- Stage Play builds in `.jevaing-play/<editor pid>` instead of `Builds/`, clean stale ones, serialize builds sharing `.jevaing-build`, and replace an executable that an older game still locks.
- Tint the toolbar and status bar by mode (EDIT, COMPILING, SIMULATE, PLAY); clarify that Simulate Scene does not compile C++. Step advances a fixed 1/60 s (F10) and long frames are clamped.
- Run the Play game in a kill-on-close job so it cannot outlive the editor.
- Inspector: physics checks for invalid combinations (body without collider, mixed 2D/3D, several 3D colliders, parented dynamic body, zero sizes/density, trigger-only dynamic body), estimated mass, and per-script status (missing, unregistered, renamed registration path) with Open.
- Project browser: Ctrl+click multiple selection, context menu, Rename (F2), Duplicate (Ctrl+D), Delete to the Recycle Bin with confirmation, Show in Explorer, Copy Relative Path, type icons, Backspace to go up, hidden editor/VCS folders, symlink/junction confinement and reported write errors. Renaming/duplicating a `.cpp` keeps its `RegisterScript` path in step.
- Scene View: collider debug wireframes coloured by body type.
- Console: thread-safe logging from background threads, auto-scroll, per-level counts and Copy.
- Fix use of dangling entity pointers when creating a child from the Hierarchy context menu or a UI element without an existing Canvas.
- Tests: `--component-validation-test`, `--component-roundtrip-test` (every physics/UI field) and `--build-cancel-test`; `--windows-build-test` now also compiles C/C++ outside `Source/` and checks that exports contain no build/Play temporaries.

- Improve SkyDodge2D with a start screen, pixel text, an eight-gold win condition, pause/resume, restart and hit feedback.
- Build the standalone 2D sample with a static MSVC runtime and verify its ZIP has no Jevaing or Visual C++ runtime DLL imports.
- Preserve short keyboard press/release events that occur within one input frame.
- Add a serializable procedural 3D skybox with DirectX 11 background rendering and editor color controls.
- Add the small playable `SkyDodge2D` game sample and deterministic gameplay logic check.
- Validate project names and confine project/resource paths to the project directory.
- Save project and scene files through a temporary file, retain a `.bak` copy and recover when the main file is missing or invalid. Reject truncated scene entities.
- Replace shell based CMake invocation with Windows process creation and require explicit trust for project CMake scripts.
- Stage only selected scenes and update exported startup scene metadata.
- Give editor Play snapshots unique names and remove them after loading.
- Run Windows CI checks for Debug and Release configurations.
- Extend experimental C ABI v1 with opaque scene ownership, entity IDs, hierarchy, transforms and scene save/load; test from C11 in both configurations.
- Add basic 2D/3D box physics and texture/sprite resource handles to the C ABI, with pure C tests in Debug and Release.
- Add an opt-in Windows native module loader with versioned C interfaces, dependency manifests, a service lookup table and DLL lifecycle tests.
- Add an opt-in content mod resolver with game/version manifests, dependency checks, asset/map policies and non-destructive overlay lookup.

No version change. See `docs/reference/TESTING.md` for actual local results and remaining limits.
