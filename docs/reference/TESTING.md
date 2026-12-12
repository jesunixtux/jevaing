# Test status / Estado de pruebas — 2026-12-10

Beta-stability pass (editor Play/Simulate, Inspector physics, Project browser). Built locally with MSVC (Visual Studio 2022 generator, `build-codex`) in **Debug and Release**: `JevaingEngine`, `JevaingSandbox`, `JevaingEditor`, all without warnings at `/W4`.

Sandbox checks passed in both configurations: `--self-test`, `--scene-serialization-test`, `--hierarchy-test`, `--editor-scene-roundtrip-test`, `--playmode-restore-test`, `--component-validation-test` (new), `--component-roundtrip-test` (new: every physics 2D/3D, Canvas, RectTransform, Image, Text, Button field, attached scripts and skybox colors), `--build-cancel-test` (new: hidden captured child output, cancel of a process tree in under 10 s, pre-canceled build, error-line detection), `--project-template-test`, `--physics-info`, `--physics-fixed-step-test`, the 2D and 3D physics tests (box, circle, sphere, stack, trigger, raycast), `--physics-scene-serialization-test`, `--physics-destroy-test`, `--physics-hierarchy-test`, `--asset-cache-test`, `--asset-error-test`, `--xbox-build-environment-test` and `--scene-test --renderer directx --frames 30`.

`--windows-build-test` (Debug) passed in 182 s: a fresh template project with extra sources in `Source/Gameplay/Helper.c` and `Assets/Scripts/Rotator.cpp` (which calls the C helper, so linking fails if either is skipped) configured, compiled, exported and ran its two-frame smoke test; the export contained no `.jevaing-build`, `.jevaing-play` or `.old-` files. Release `--windows-build-test` was not run in this pass.

New editor smoke modes drive the real UI code paths without simulated clicks (the window opens without taking focus and ignores real mouse/keyboard input):

| Command | Result |
| --- | --- |
| `JevaingEditor --project <p> --smoke-simulate` | PASS Debug; PASS 10/10 Release. A dynamic body falls, Pause freezes it, Step (1/60 s) advances it, Stop restores the edit scene. |
| `JevaingEditor --project <p> --smoke-play-cancel` | PASS: canceled during configure in 16 ms. |
| `... --smoke-play-cancel --smoke-cancel-after 20` | PASS: canceled during *Compiling C/C++* in 66 ms; no `cl`/`link`/`lib` processes left. |
| `JevaingEditor --project <p> --smoke-play` | PASS twice: background compile (36 s warm cache; 114 s after deleting the engine objects), game launched, window embedded in the Game panel, Stop closed the game and returned to EDIT, `.jevaing-play/<pid>` removed on exit, nothing written to `Builds/`. |

The test project was a copy of a template-generated project in a temporary folder. Manual visual checks: mode label/tint, Physics checks text in Inspector, collider wireframes in Scene, letterboxed Game preview with skybox, window close with no unsaved changes.

Found and fixed during testing: an intermittent exit hang (destroying a `std::async` future blocks until a Play build finishes; Play builds now run on a detached thread and the editor never waits on them at exit), and stray real input in smoke runs starting Play.

Known pre-existing failure: `JevaingSandbox --scene-test --renderer null --frames 2` exits with "Graphics tests require a GPU-backed renderer" (unchanged code in `Application.cpp`), so that CI step fails as written; the DirectX variant passes.

Not verified in this pass: GitHub Actions remote run, a clean Windows PC, Project-browser rename/duplicate/delete and drag-and-drop by hand (logic is exercised only through code review), Linux/macOS.

---

# Test status / Estado de pruebas — 2026-11-26

The scene roundtrip check now also validates attached script save/load and registered callback execution. The Project-to-Hierarchy drag and a compiled game build remain manual end-to-end checks.

Windows SDK 10.0.28000.0 was restored after an `MSB8036` failure. The final source then built locally with MSVC in **Debug and Release**: `JevaingSandbox`, `JevaingEditor`, `JevaingCSample`, `SkyDodge2D`, `JevaingModuleSmokeTest` and `JevaingModContentTest`. Optional native modules, mods and the 2D sample were enabled in `build-codex`.

Both configurations passed these 26 sandbox checks: `--self-test`, `--renderer-info`, `--asset-cache-test`, `--asset-error-test`, `--scene-serialization-test`, `--hierarchy-test`, `--physics-info`, `--physics-fixed-step-test`, `--physics-3d-test`, `--physics-3d-stack-test`, `--physics-3d-sphere-test`, `--physics-3d-trigger-test`, `--physics-3d-raycast-test`, `--physics-2d-test`, `--physics-2d-circle-test`, `--physics-2d-trigger-test`, `--physics-2d-raycast-test`, `--physics-scene-serialization-test`, `--physics-destroy-test`, `--physics-hierarchy-test`, `--build-target-info`, `--gamepad-test`, `--project-template-test`, `--editor-scene-roundtrip-test`, `--playmode-restore-test` and `--xbox-build-environment-test`. These tests include corrupt/missing file backup recovery, truncated scene rejection and skybox color serialization. The Xbox environment check reports unavailability; it does not establish Xbox support.

Both configurations passed the pure C `--abi-test`, scene roundtrip, two-frame null-renderer lifecycle, `--physics-test` and PNG `--asset-test`. Native module and content mod smoke tests passed in both configurations. The module test covers version/dependency/lifecycle/service checks; the mod test covers disabled policy, compatibility, path confinement and non-destructive content lookup.

Both configurations passed `SkyDodge2D --logic-test` and two-frame null-renderer runs. The game ran 30 frames with DirectX 11 in Debug and Release. A Release copy containing the executable, scene, assets folder and project metadata ran from its package directory with both renderers; the ZIP was also extracted to a temporary directory outside the source tree and ran for two null-renderer frames.

The Debug sandbox ran `--scene-test --renderer directx --frames 30` successfully. A longer interactive run was inspected visually: the procedural sky gradient appeared behind the 3D model, and the packaged 2D game displayed its player, falling objects, background and HUD. No automated pixel comparison or keyboard-interaction assertion was performed.

The generated-project `--windows-build-test` passed in Debug and Release. It configured and built a new game, staged only the selected startup scene, launched the exported executable for two frames with the null renderer and returned success. The test uses a local development machine; it does not establish clean-machine dependencies.

Still unverified: a clean Windows installation, Linux/macOS, remote GitHub Actions result, full editor GUI workflows, actual game code in editor Play, audio, Lua, encrypted source recovery and complete C API coverage. Native modules and content mods cover their implemented subset only. A successful local suite does not make the closed beta ready.

SkyDodge2D portability follow-up (2026-11-26): `build-skydodge-portable` configured and built Release with `/MT`; MSVC `dumpbin /DEPENDENTS` showed only `USER32.dll`, `GDI32.dll`, `d3d11.dll`, `D3DCOMPILER_47.dll`, `XINPUT1_4.dll` and `KERNEL32.dll`. `VerifyPortable.ps1` passed the import check, the expanded game-logic test, the two-frame runtime test and the extracted-ZIP test outside the source tree. A 30-frame DirectX run passed. The start screen, Enter, Space pause and D movement were inspected visually. Updated `--self-test` and game `--logic-test` passed in Debug and Release. CI now has a separate portable-game job, but that remote job has not been observed. A different Windows PC remains untested.
