# Changelog / Registro de cambios

## Unreleased

- Fix a real bug reported directly ("CoinRush2D: the Play button doesn't
  work"): `ProjectConfig`/`jevaing.project` never persisted "Scenes in
  Build" at all. The editor's `LoadProject` reset it to just the startup
  scene on every single project (re)open, silently discarding whatever a
  user had checked in Build Settings before. Any scene a running game
  switches to at runtime via `SceneManager::LoadScene` (e.g. CoinRush2D's
  menu `PLAY` button loading `game.scene`) that wasn't also the currently
  *open* editor scene was therefore never staged into the Play build or an
  export, so loading it failed and the compiled game quit. Added
  `ProjectConfig::ScenesInBuild` (persisted as `sceneInBuild=<path>` lines
  in `jevaing.project`, one per scene); Build Settings' scene checkboxes
  now save immediately instead of only living in memory for that editor
  session. Fixed `Samples/CoinRush2D/jevaing.project` itself to list both
  of its scenes. Reproduced the original failure first (`--smoke-play`
  failed with "Failed to open scene file: ...Scenes/game.scene" and "Game
  exited before Stop"), then verified the fix resolves it with the same
  command, plus `--project-template-test`/`--gameplay-api-test`/both
  samples' `--logic-test` showing no regressions.

- Visual Canvas/RectTransform editing in Scene View, in both 2D and 3D
  project modes (requested directly: "quiero poder editar los canvas de
  forma visual tanto en 2d como en 3d"). Canvas/UI now renders in 3D Scene
  View too (previously Graphics2D/UI was never rendered there at all, only
  in the Game panel); clicking a UI element (Image/Text/Button) in Scene
  View selects it, taking priority over world objects since UI draws on
  top; the selected UI element then shows a real rect outline with 4
  corner handles instead of the normal move/rotate/scale gizmo (which has
  no meaningful meaning for screen-space UI). Dragging a corner resizes
  from that corner while the opposite one stays fixed (reusing the same
  `ApplyColliderAxisOffset`/`ApplyColliderAxisSize` math already proven by
  the collider editor); dragging the body moves it; Escape cancels.
  `Scene::ComputeUIRect(EntityId)` is new public API exposing the exact
  NDC rect/reference-resolution Scene::Render itself uses, so the gizmo
  always lines up pixel-for-pixel with the real render instead of
  reimplementing (and risking drifting from) that math. Verified with a
  new `--ui-rect-math-test` (confirms the linear NDC relationship the
  editor's drag conversion depends on) and visually in a live editor
  session (screenshots: rect gizmo exactly bounding real rendered text and
  a real button, and click-to-select correctly switching between UI
  elements). Also fixed a real interaction bug found during that visual
  verification: clicking a handle sitting exactly on the rect's own
  boundary also matched the plain click-to-select hit test, re-processing
  selection in the same frame and silently swallowing the drag before it
  started — the same class of conflict `overTransformGizmo` already
  guards against for the 3D gizmo, now also guarded for Canvas handles
  (`overRectHandle`). Full regression suite re-verified with no failures.

## 0.0.15 — Finalization & Stability Pass (2026-12-14)

- Batch 2D draw calls: `D3D11Renderer::Flush2DDrawCommands` now merges a
  run of consecutive quads/sprites/triangles that share the same texture
  (or are all untextured) into a single `Draw` spanning their combined
  vertex range, instead of one `Draw` per shape — real batching, not just
  a lower count, since 2D batches are already vertex-contiguous in append
  order and share every constant except the texture-on/off flag (which
  stays consistent for a same-texture run). Found via the Performance
  panel added earlier this round: CoinRush2D's simple 2D menu went from
  1336 draw calls to 3, confirmed with a screenshot showing an identical
  render (text, buttons, background grid) at the new count. Extended
  `--draw-call-count-test`: 5 same-texture `DrawQuad` calls now assert
  exactly 1 draw call (previously 5, before batching existed), and a new
  case with two real in-memory textures interleaved with untextured quads
  asserts exactly 4 draw calls (one per run), confirming different
  textures are never merged into the same draw. 3D draw calls are not
  batched in this round (each mesh instance still issues its own
  `DrawIndexed`) — left for a future pass; deferred, not attempted
  half-done.
- Implement a real orthographic camera for the Scene View's Ortho toggle,
  removing the last place the editor still used the old hand-rolled
  ImDrawList projection. `Mat4::Orthographic(width, height, near, far)` is
  new in the public API (`Api/Include/Jevaing/Types.h`); `PerspectiveCamera`
  gained `Orthographic`/`OrthographicHeight` fields and branches to it in
  `GetProjectionMatrix()` — the renderer, `Scene::Render`, and gizmo/handle
  projection code all already took a generic `PerspectiveCamera`, so no
  other call site needed to change. `BuildSceneViewCamera` now builds a
  real orthographic camera when Ortho is active (matching "scale" exactly:
  world-space view height = viewport pixel height / scale), and the Scene
  View's real-D3D11-render path (previously gated to Perspective only) now
  covers both. Verified with a new self-test (two points at the same X but
  different depth must land at the identical screen X — no foreshortening)
  and visually: screenshotted a live Roller3D session toggling the
  orientation gizmo's Persp/Ortho label, confirming parallel edges with no
  vanishing point, and the collider wireframe gizmos still aligning
  pixel-for-pixel with the real render. Full regression suite re-verified
  with no failures.
- Add real TrueType/OpenType font rendering via `stb_truetype` (already
  fetched as a dependency; no new external library). `Assets::LoadFont(path,
  pixelHeight)` rasterizes a .ttf/.otf file (ASCII + Latin-1 Supplement —
  Spanish and most Western European accented letters) into a cached `Font`
  atlas texture; `Graphics2D::DrawText2D`/`MeasureText2D` gained an optional
  trailing `const Font*` argument (default `nullptr` keeps the exact
  existing 5×7 bitmap-font behaviour, zero call-site changes needed
  anywhere). Glyphs render through a new `DrawSpriteQuadUV` primitive (an
  arbitrary texture sub-rectangle, for atlas sampling) rather than a new
  shader, reusing the existing textured-quad pipeline. Vertical centring
  matches the font's real ascent/descent metrics. Verified for real: a new
  `--font-render-test` loads an actual Windows system font, confirms the
  baked atlas has real non-zero rasterized glyph coverage (not a blank
  texture), confirms `MeasureText2D` behaves sensibly, and confirms a real
  D3D11Renderer accepts and draws it; also temporarily wired into the
  CoinRush2D sample's `OnGUI` and run as a real compiled game to confirm it
  initializes and runs with no errors end to end, then reverted (no
  permanent sample change). UIText/UIButton components and the Inspector
  do not have a font picker yet — this is a code-only API for now, deferred
  honestly rather than rushed; `Assets::LoadFont` doesn't change rendering
  anywhere unless a project explicitly calls it. Full regression suite
  re-verified with no failures.
- Give the Inspector a safe way to edit script fields after all: a Play
  build now dumps its own `JEVAING_FIELD` reflection (names, types, C++
  default values) for every script attached in the open scene to a small
  project-local manifest (`.jevaing-script-fields.manifest`, gitignored),
  via a new generic `--dump-script-fields <path> <scripts>` mode every
  compiled Jevaing game already supports (writes the manifest and exits
  immediately, no window, no gameplay). This runs the project's own
  already-compiled, already-trusted executable — the same one about to be
  launched as the real Play session — so it never executes project code
  inside the editor process and never bypasses the build-trust popup.
  The Inspector now reads this manifest (not live reflection) to show
  editable `DragFloat`/`DragInt`/`Checkbox` widgets for each attached
  script's fields, falling back to "press Play once" text when a script's
  fields aren't known yet. Verified end to end against the real
  CoinRush2D sample (not simulated): pressed Play, confirmed the manifest
  file was written with `PlayerController`'s `Speed`/`InvulnerableSeconds`
  and their real default values, stopped Play, and screenshotted the
  Inspector correctly showing both as editable fields under the attached
  script. Full regression suite re-verified with no failures, including
  the existing `--smoke-play`/`--smoke-simulate`/`--smoke-undo` paths this
  touches indirectly through `FinishPlayBuild`.
- Add script properties: `JEVAING_FIELD(Type, FieldName)` (and
  `JEVAING_FIELD_AT` for an explicit script path) exposes a Behaviour's
  `float`/`int`/`bool` fields for serialization, like Unity's public fields
  — put it in the same `.cpp` as `JEVAING_BEHAVIOUR`. Saved overrides
  (`scriptfield=<path>|<field>|<value>` in the `.scene` text format) are
  applied to the real field right after the Behaviour is constructed,
  before `Awake()`; a field with no saved override keeps its C++ default.
  `PlayerController` in the CoinRush2D sample now reflects its existing
  `Speed`/`InvulnerableSeconds` fields as a real, working example (no
  gameplay change — their defaults are unchanged). Fully covered end to
  end by `--gameplay-api-test`: default values with no override, override
  values applied before `Awake`, a field left out of the override list
  keeping its default, and a full save/load round-trip through the
  `.scene` file reconstructing a fresh Behaviour with the right values.
  **Known gap, found and deliberately not shipped around:** an Inspector
  UI to edit these fields without a text editor was built and then
  removed after testing showed it can never work as architected —
  `JevaingEditor.exe` does not have the project's own script `.cpp` files
  compiled into it (only `Play`/`Build`/the compiled game executable do),
  so the reflection registry is always empty inside the editor process for
  every project; the UI rendered nothing for any script, in any project,
  ever. Executing project code inside the editor process just to read its
  reflection data would also silently bypass the project build-trust
  popup, which is not acceptable. For now, script field overrides are
  edited by hand in the `.scene` file; an Inspector UI needs either a
  trust-gated manifest-dump step run once during Play/Build, or another
  mechanism that does not execute arbitrary project code inside the editor
  process — deferred, not attempted half-done.
- Add a Performance panel to the editor (Windows menu → Performance): editor
  UI FPS/frame time (smoothed over the last 60 frames), real GPU draw calls
  from the Scene View and Game preview offscreen renderers, and GPU memory
  usage/budget via DXGI's `IDXGIAdapter3::QueryVideoMemoryInfo` (reports
  "not available" instead of a fake number on adapters/drivers that don't
  support it). `Renderer`/`D3D11Renderer` gained `GetFrameDrawCallCount()`,
  reset every `BeginFrame()` and incremented once per real `Draw`/
  `DrawIndexed` call (skybox, 2D batches, 3D batches — all three call
  sites). Covered by a new `--draw-call-count-test` (CI): confirms the
  counter is 0 right after `BeginFrame`, becomes exactly 5 after 5
  `DrawQuad` calls, and resets instead of accumulating on the next frame.
  Verified visually in a running editor session (Windows menu → Performance
  correctly shows live FPS, draw call count and GPU memory for the open
  CoinRush2D project). Play's own compiled-game process is not sampled
  (noted in the panel while Play is active); Lua/script-level stats are out
  of scope since Lua does not exist yet.
- Fix stale documentation that contradicted the engine's actual, already
  verified behaviour: several files still claimed "No Undo/Redo" right next
  to (or even in the same file as) sections describing it working; one file
  claimed Play "still previews a scene copy rather than running game code"
  two lines below a sentence saying Play compiles and runs the game; several
  files described the Scene/Game panels as simplified ImGui-only previews
  and mouse editing as "basic X/Y dragging" when both panels already render
  through the real DirectX 11 pipeline with a full transform gizmo and
  collider-edit handles; and one file listed audio as pending when it is
  implemented (XAudio2). Fixed in `README.md`, `docs/en/02-editor.md`,
  `docs/es/02-editor.md`, `docs/en/17-limitations.md`,
  `docs/es/17-limitaciones.md`, `docs/reference/EDITOR.md`,
  `docs/reference/CPP-API.md`, `docs/reference/jevaing-documentation.en.md`
  and its `.es.md` counterpart. The version number (`0.0.14` in several of
  these files and in `CMakeLists.txt`/`Engine/Core/Version.h`) was left
  untouched for now; it will be bumped as part of the official 0.0.15
  finalization pass, not mid-way through it.
- Harden project trust: `--passive` (screenshot/automation mode) no longer
  sets `g_autoTrustPlayBuilds`. It never needed to — `--passive` only takes
  screenshots and cannot press Play itself, since `ImGuiConfigFlags_NoMouse`/
  `NoKeyboard` discard real input every frame while it's active — but
  carrying the auto-trust flag anyway meant the trust popup's "never grant
  trust silently" guarantee depended entirely on that one input-blocking
  mechanism, with no second line of defense. Only the `--smoke-*` modes
  (which deliberately drive Play as part of automated testing against known
  local sample projects) still auto-trust. Verified `--smoke-play`,
  `--smoke-undo` and `--undo-stress-test` still pass unchanged.
- Audit the offscreen D3D11 renderer used by the editor's Scene/Game panels
  for resource leaks and resize robustness (`D3D11Renderer::InitializeOffscreen`
  / `ResizeOffscreen`). No leak found: render target/depth/shader-resource
  views are released and recreated on every resize, and the renderer's COM
  references to the shared device/context are balanced (confirmed by a new
  `--offscreen-resize-test`, which checks the device's and context's own
  refcount is unchanged after creating, resizing through 10 cases — tiny,
  huge, no-op, and the `0x0`/negative "panel minimized" case real Scene/Game
  panels report via `ImGui::GetContentRegionAvail()` — and destroying a
  renderer). `ResizeOffscreen` already harmlessly no-ops on non-positive
  sizes instead of creating a 0-sized texture. Added to CI since it needs no
  window (creates its own D3D11 device).
- Fix collider editing to resolve the EXACT component the Inspector's
  "Edit Collider" checkbox was clicked for, instead of inferring it from
  "the first collider the entity happens to have" in a fixed priority
  order (Box2D > Circle2D > Sphere3D > Capsule3D > Box3D). That heuristic
  could silently edit the wrong collider on an entity carrying more than
  one collider component at once. `ColliderEditKind` now lives alongside
  the selected entity id in editor state, set explicitly by each checkbox;
  editing turns off cleanly if the targeted component is removed or the
  selection moves to a different entity, instead of falling back to
  whichever collider remains. Covered by a new `--collider-selection-test`.
  Also double-checked (no bug found, documented for the record): Inspector
  Size/Radius fields already match Box2D's and Jolt's half-extent
  conventions exactly (`Size * |scale| * 0.5`), and the collider gizmo
  projector already accounts for parent transforms, non-uniform and
  negative scale, and rotation (uses `Scene::GetWorldTransform` and strips
  only scale, not rotation, before projecting).
- Fix a real Undo/Redo data-loss bug: `PerformUndo`/`PerformRedo` moved
  (`std::move`) the Before/After scene state out of history entries before
  transferring them between the undo/redo stacks. A second Undo after an
  intervening Redo restored an already-moved-from (empty) state, corrupting
  history on the exact "undo, redo, undo again" sequence a real user would
  do. Entries are now copied between stacks (cheap: they hold `std::string`
  snapshots, not live `Scene` objects), so the same entry stays fully valid
  no matter how many times it is undone/redone. Verified by a new
  `--undo-stress-test` (108 consecutive Undo/Redo calls across 6 repeated
  cycles over the same 6 entries: create, rename, add component, create +
  reparent, duplicate, delete — checks entity count and field values stay
  correct at every cycle) and the existing `--smoke-undo`.
- Fix a real performance bug: `UpdateUndoSystem()` re-snapshotted the whole
  scene to a throwaway temp file on **every single frame**, even while
  completely idle (nothing being edited). It now does nothing at all unless
  something actually changed since the last checkpoint. Snapshots
  themselves no longer touch disk either: added `Scene::SaveToString()` /
  `Scene::LoadFromString()` (the same `.scene` text format, refactored out
  of the existing file-based `Save`/`LoadFromFile` so there is one parser,
  not two) and the editor's history now uses those instead of a
  save-to-temp-file-then-load `CloneScene` helper. Verified by a new
  `--undo-idle-test` (confirms zero new undo entries — and, checked
  manually, zero temp files — across idle frames) and by real benchmarks:
  `--undo-snapshot-benchmark` builds scenes of 100/1,000/10,000 entities
  (a realistic mix of mesh/sprite/collider/rigidbody components) and times
  save/load. Measured on an AMD Ryzen 5 5600X (6C/12T, ~36 GB RAM, Windows
  11): Release — 100: save 1.06 ms / load 2.48 ms; 1,000: save 8.56 ms /
  load 17.77 ms; 10,000: save 91.8 ms / load 188.4 ms (snapshot sizes
  46.9 KiB / 470 KiB / 4.7 MiB). A capture/restore now only ever runs once
  per actual edit, not every frame, and on failure to restore a snapshot the
  editor keeps the current scene untouched rather than losing it.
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
