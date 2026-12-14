# 17. Limitations (what is not like Unity yet)

Jevaing covers the parts of Unity you need for small 2D and 3D games. This page
lists honestly what is missing or different, so you can plan around it.

## Scripting

- `JEVAING_FIELD` exposes a Behaviour's `float`/`int`/`bool` field for
  per-object serialization, editable in the Inspector. The editor doesn't
  have the project's scripts compiled in, so it learns a script's fields
  from a manifest the Play build writes out the first time you press Play
  with that script attached to the open scene.
- No coroutines (`yield return`). Use `Invoke`, `InvokeRepeating` or a timer in `Update`.
- No `DontDestroyOnLoad`; keep cross-scene data in `PlayerPrefs` or C++ statics.
- No hot reload: changing code means recompiling (Play does it automatically).

## Rendering

- DirectX 11 on Windows only. One directional light, simple diffuse lighting.
- No shadows, post-processing, particle system, line/trail renderers, terrain or
  custom shaders/materials (only base colour + texture).
- 3D Mesh Renderer has no rotation-aware frustum culling or LOD.
- 2D: no sprite atlases/slicing (one image per frame), no tilemaps, no 9-slice.
- `Assets::LoadFont` rasterizes a real .ttf/.otf file (ASCII + Latin-1
  Supplement, covering Spanish and most Western European accented
  letters) and `DrawText2D`/`MeasureText2D` accept it; the built-in 5×7
  bitmap font remains the default when no font is passed. UIText/UIButton
  components still only use the built-in bitmap font (no Inspector font
  picker yet); use a `Font` from code via `OnGUI` for now.
- No render textures or multiple cameras rendering at once (one primary 3D
  camera and one primary 2D camera).

## Physics

- No joints/hinges/springs, no layer collision matrix, no continuous collision
  options, no physics materials shared as assets.
- 3D Rigidbodies cannot freeze individual axes (2D has Freeze Rotation).
- Dynamic bodies must be root objects (no parent).
- Only one 3D collider per entity.

## Animation and audio

- No Animator state machine, blend trees or skeletal animation; sprites use a
  flip-book `SpriteAnimator`; animate transforms from code.
- Audio: no 3D/positional sound, pitch, effects or mixer groups. Windows only.

## UI

- Canvas supports Image, Text and Button. No input fields, sliders, toggles,
  scroll views or layout groups yet (build them with Images + code, or `OnGUI`).

## Editor

- No prefab editing mode (prefabs are files created from code or by hand),
  no animation window, no asset import settings. Undo/Redo covers scene
  edits (see [02-editor.md](02-editor.md#undo-and-redo)); Play/Simulate are
  not covered by it (Stop already restores the Edit Scene).
- The Game and Scene panels render with the real DirectX 11 pipeline in
  Edit/Simulate mode too, including Scene View's Orthographic toggle (a real
  orthographic camera, not an approximation).

## Platforms

- Windows desktop only for games. macOS/Linux build the engine core headless.
  Xbox targets are experimental.

If you need one of these features for your game, check
[reference/](../reference/) and the project's ROADMAP for status.
