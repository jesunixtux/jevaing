# Changelog / Registro de cambios

## Unreleased

- Extend the real-rendering work above to **Scene View** too: it now renders
  through the editor's own free camera (yaw/pitch/zoom) via a new explicit
  camera-override API (`Scene::Render(Graphics3D&, const PerspectiveCamera*)`,
  `Scene::Render(Graphics2D&, const Scene::Camera2DOverride*)`, both default
  to `nullptr` so every existing caller, including the compiled game, is
  unaffected). The editor's hand-rolled fake 3D projection (`ProjectPoint3D`,
  used by every gizmo, collider wireframe and the orientation gizmo) was
  replaced with the real camera's view*projection matrix for the
  perspective case, so gizmos and colliders now line up with the real image
  pixel-for-pixel (verified visually: a selected wall's green collider
  wireframe and move-gizmo arrows sit exactly on the real rendered mesh).
  The fixed-size ImDrawList grid overlay, which has no notion of a camera
  frustum, is skipped in this mode (real geometry already gives spatial
  context) to avoid drawing degenerate off/behind-camera lines; the
  Orthographic toggle still uses the previous fake projection and overlay
  entirely, since this engine has no real orthographic camera yet.
  `ProjectPoint3D`'s output is also clamped to a sane pixel range as a
  defensive measure against any single behind-camera point. Re-verified the
  full regression suite afterwards (self-test, gameplay-api-test, both
  sample logic tests, all editor smoke tests) with no failures.
- The editor's **Game** panel now renders its Edit/Simulate-mode preview
  with the real DirectX 11 pipeline instead of the old ImDrawList-based
  fake renderer: an offscreen render target sharing the editor's own D3D11
  device, driven by the exact same `Scene::Render(Graphics2D&)` /
  `Scene::Render(Graphics3D&)` calls the compiled game makes, so sprites,
  3D meshes, lighting, skybox and UI now look pixel-for-pixel like Play
  instead of a crude approximation. Added `D3D11Renderer::InitializeOffscreen`
  /`ResizeOffscreen`/`GetColorTextureView` (borrows and `AddRef`s the
  caller's device/context instead of creating its own, so it is safe to
  share with Dear ImGui's own D3D11 backend). Falls back to the previous
  preview renderer only if the offscreen target cannot be created. Scene
  View (free camera navigation, transform/collider gizmos) still uses the
  lighter editor preview, unaffected by this change. Verified visually
  (2D menu scene and a 3D arena) and by rerunning every existing editor
  smoke test (`--smoke-play`, `--smoke-play-cancel`, `--smoke-simulate`,
  `--smoke-undo`), all still PASS with the real renderer now running every
  preview frame.
- Show the project's custom icon (from Project Settings) in the editor UI
  itself: a preview in Project Settings, and next to each entry in the
  Project Browser's Recent Projects list. Added a real `.ico` reader
  (`IconTool::ReadIcoPreviewRgba`, decodes the format `ConvertImageToIco`
  writes) since stb_image cannot read `.ico` containers; round-trip (write
  then read back) is covered by `--icon-tool-test`.
- Built-in UI/`OnGUI` text (`DrawText2D`/`MeasureText2D`) now decodes UTF-8
  and renders Spanish accented letters (á é í ó ú ü ñ, uppercase too) and ¿ ¡
  as their own 5×7 glyphs, instead of silently dropping them; any other
  non-ASCII character renders as `?` instead of corrupting layout. Fixes a
  real bug, not just a missing feature: text containing multi-byte UTF-8
  characters previously misaligned every character after them, since the
  font indexed by raw byte instead of by decoded codepoint. Covered by two
  new `--self-test` checks. Full TrueType/Unicode font import remains future
  work; see `docs/en/17-limitations.md`.
- Add editor Undo/Redo (Ctrl+Z, Ctrl+Y/Ctrl+Shift+Z, Edit menu): whole-scene
  snapshot history scoped to the Edit Scene only (Play/Simulate keep their
  own separate restore-on-Stop, untouched). One history entry is pushed per
  activity burst: a held ImGui widget, the Transform gizmo or a collider
  handle keeps accumulating into the same pending entry until released, so a
  multi-second drag is one Undo, not hundreds. Covers entity create/delete,
  transforms, component add/remove, collider edits, reparenting, renames and
  other scene field edits uniformly, since they all funnel through the same
  Edit Scene. History resets when a project/scene is opened or closed.
  Verified end-to-end (not just compiled) by the new
  `JevaingEditor --smoke-undo` mode, which creates an entity through the real
  code path, lets the real per-frame system capture it, then drives real
  Undo/Redo and checks the entity actually disappears and reappears.
- Add visual collider editing in Scene View: Box/Circle Collider 2D and
  Box/Sphere/Capsule Collider 3D get an "Edit Collider" toggle in the
  Inspector; drag handles resize a box edge/face while keeping the opposite
  one fixed (same formula on every axis: the centre shifts by half the drag
  and the size changes by the full amount, clamped to a small minimum),
  resize circle/sphere/capsule radii and capsule height uniformly, and drag
  a centre handle to move Offset; handles respect entity rotation/scale and
  never produce a zero/negative size. Added "Reset" and (2D) "Fit to Sprite"
  buttons. The resize math is covered directly, independent of mouse/camera
  simulation, by `JevaingEditor --collider-math-test`.
- Add Project Settings (Unity-style): Game Name, Studio/Developer, Version,
  Description, Product ID, a custom window icon, initial resolution,
  fullscreen, and resizable, editable from a new "Project Settings" editor
  panel and persisted in `jevaing.project`.
- Add a real PNG/BMP/JPG-to-`.ico` converter (`Engine/Build/IconTool.*`,
  multi-size 16/32/48/64/128/256, alpha-preserving) used by Project Settings;
  the icon is always copied into the project's own `Assets/Icon/icon.ico`, so
  it never aliases the source file picked by the user.
- The chosen icon now shows on the Play window (title bar + taskbar, via
  `WindowsWindow`) and is embedded as a real Win32 resource (icon +
  VERSIONINFO: company/description/version/product name) into exported game
  executables (`Engine/Build/BuildSystem.cpp`), verified end-to-end by
  `--icon-build-test` (builds a project with an icon and confirms the
  resulting `.exe` has an embedded icon via `ExtractIconEx`). Changing a
  game's icon never touches the editor's own `JevaingEditor.exe` icon.
  `GameConfig`/`RunProject` also gained `Fullscreen`/`Resizable`/`IconPath`,
  so a game's window honours Project Settings even without editing
  `Game.cpp`.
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
