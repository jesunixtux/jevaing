# Build and export / Compilación y exportación

Windows desktop is the only implemented graphical target. Configure with CMake 3.20+ and MSVC:

```powershell
cmake -S . -B build -DJEVAING_BUILD_C_SAMPLE=ON -DJEVAING_BUILD_EDITOR=ON -DJEVAING_BUILD_XBOX_SMOKE_TEST=OFF
cmake --build build --config Debug --target JevaingSandbox JevaingEditor JevaingCSample
cmake --build build --config Release --target JevaingSandbox JevaingEditor JevaingCSample
```

The editor's Build Settings requires explicit trust for the project's CMake scripts. Building a project executes its C/C++ and CMake code with the developer's privileges. Export staging must stay inside the project, outside source, scene, asset and build directories. The export includes the executable, Assets, selected scenes and updated `jevaing.project`. The generated CMake project needs `JEVAING_ENGINE_ROOT` at build time, but the exported game should not need engine source at runtime. This has not been verified on a clean Windows machine.

Newly generated projects compile C and C++ files throughout the project, excluding `.jevaing-build`, `.git`, and `Builds`. Older project CMake files may still compile only `Source`; update their `GAME_SOURCES` glob when placing code elsewhere. An attached script runs only when its compiled source registers the exact project-relative path with `Jevaing::RegisterScript`. Editor Play compiles current code and stages the open scene without saving it to the project. `Simulate Scene` runs in the editor without compiling C++; see [tutorial](TUTORIAL-SCRIPTS.es.md).

Options currently include `JEVAING_BUILD_EDITOR`, `JEVAING_BUILD_SANDBOX`, `JEVAING_BUILD_C_SAMPLE`, `JEVAING_BUILD_SKYDODGE_SAMPLE` (off by default), `JEVAING_ENABLE_PHYSICS_2D`, `JEVAING_ENABLE_PHYSICS_3D`, `JEVAING_ENABLE_NATIVE_MODULES` (off by default; Windows only), `JEVAING_ENABLE_MODS` (off by default) and the experimental Xbox smoke target. Runtime and SDK are not yet separately packaged products.

To build the optional trusted DLL loader and its sample, configure with `-DJEVAING_ENABLE_NATIVE_MODULES=ON` and build `JevaingModuleSmokeTest`. The loader is not linked into ordinary game executables unless they explicitly link `JevaingModules`.

The independent `Samples/SkyDodge2D` CMake project builds the game and its linked engine code with `/MT` in Release. Run `Samples/SkyDodge2D/VerifyPortable.ps1` after building it; the script checks PE imports, creates a ZIP and launches an extracted copy outside the source tree. See `Samples/SkyDodge2D/README.md`. This portability check has run locally but still needs a clean Windows machine.
