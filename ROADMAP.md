# Roadmap / Hoja de ruta

Status on 2026-12-14 (0.0.15 "Stability Pass"): early prototype; closed beta is not approved.

1. Finish security: project and asset path validation, transactional save and recovery tests, isolated export staging and runtime dependency audit.
2. Verify Debug and Release on CI and a clean Windows machine; execute exported games with selected scenes.
3. Complete and test C ABI v1 beyond the implemented scene, box physics and texture slice: more components, collision events, model assets, audio and complete game samples.
4. ~~Make editor Play run the actual game code in a separate process while preserving edit state.~~ Done.
5. Separate runtime and SDK build products. Extend the experimental Windows module loader with SDK packaging, hot reload policy and cross-platform implementations where verified.
6. Integrate the opt-in content mod resolver into game asset loading, then add optional Lua and explicitly trusted native mod plugins.
7. Add audio, animation and save checkpoints for a JumpFall prequel prototype.
8. Add optional authenticated, encrypted project recovery after key management and threat model review.

See `CHANGELOG.md` (0.0.15) for what was fixed/added this round (Undo/Redo
bugs, real orthographic Scene View camera, collider selection fix,
Performance panel, 2D draw-call batching, project-trust hardening, script
properties, real TrueType fonts) and the 0.0.16 candidate list below.

## 0.0.16 candidates

Not started; roughly in priority order:

- Editor modularization: `Editor/Application/EditorMain.cpp` is still one
  large file.
- Lua scripting (saved for last: larger and riskier than everything above).
- Inspector/UI polish for script properties and fonts beyond the current
  code-first APIs (e.g. a font picker browse dialog, richer script field
  types).
- 3D draw-call batching/instancing (2D is done; 3D still issues one
  `DrawIndexed` per mesh instance).
- A real GPU/VRAM profiling pass for the offscreen renderers (minimize/
  restore stress test with an external tool like PIX/RenderDoc; an
  in-process refcount test already exists but can't see driver-level
  leaks).
- FPS 3D genre support and advanced physics, per the original 0.0.16 goal
  that motivated this stability pass.

Linux, macOS, Vulkan, Metal and Xbox remain unverified or unimplemented as noted in the existing documentation.
