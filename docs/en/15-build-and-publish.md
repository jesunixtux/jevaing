# 15. Build and publish

## Icon and version metadata

Set a custom icon, product name, studio and version in **Project Settings**
(see [02-editor.md](02-editor.md)) before building. They are embedded as a
real Win32 resource: the icon shows in the taskbar/title bar and Explorer,
and the metadata shows in the exe's Properties → Details tab.

## From the editor

1. **Build Settings**: tick the scenes to include, pick the startup scene and an
   output folder inside the project (default `Builds`).
2. Choose **Debug** or **Release** (use Release for players: it is much faster).
3. Confirm that you trust the project's CMake scripts (building runs your C++ and
   CMake code with your user's permissions).
4. Press **Build Windows Desktop x64**.

The output folder contains:

```text
MyGame.exe
jevaing.project      (startup scene updated)
Assets/              (everything under your Assets folder)
Scenes/              (only the selected scenes)
```

Zip that folder and share it. The player does not need Jevaing installed. The
game needs 64-bit Windows 10/11 with DirectX 11 (standard on Windows).
Projects built in Debug, or linked against the dynamic MSVC runtime, may also
need the *Microsoft Visual C++ Redistributable*.

## From the command line

```powershell
cmake -S MyGame -B MyGame\build -DJEVAING_ENGINE_ROOT=C:\path\to\jevaing
cmake --build MyGame\build --config Release
```

The executable and a copy of `Assets`, `Scenes` and `jevaing.project` are placed
in `MyGame\build\bin\Release\`.

## Hide the console window

Games are console programs, so Windows opens a console next to the game window
(useful for `Debug::Log`). To hide it in Release, add to your project's
`CMakeLists.txt` after `add_executable(...)`:

```cmake
if(MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE
        "$<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS>"
        "$<$<CONFIG:Release>:/ENTRY:mainCRTStartup>")
endif()
```

Your `main()` keeps working; only the console disappears.

## A fully portable executable

`Samples/SkyDodge2D/CMakeLists.txt` shows how to link the MSVC runtime
statically (`CMAKE_MSVC_RUNTIME_LIBRARY`), so the zip runs on PCs without the
Visual C++ Redistributable, and `VerifyPortable.ps1` checks the result.

## Checklist before sharing

- [ ] All scenes loaded with `SceneManager::LoadScene` are in Build Settings.
- [ ] Every file your code loads is under `Assets/`.
- [ ] Built in Release.
- [ ] Tested by unzipping into another folder and running the `.exe`.
- [ ] `MyGame.exe --frames 120 --renderer null` exits with code 0.

## Other platforms

Windows desktop is the only graphical target today. macOS/Linux build the engine
core headless (tests, servers). Xbox targets are experimental and require
Microsoft's developer programs; see [reference/BUILD.md](../reference/BUILD.md).
