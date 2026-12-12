# 1. Getting started

## Requirements

- Windows 10 or 11, 64-bit (the editor and the DirectX 11 renderer are Windows-only).
- Visual Studio 2022 or 2026 with the **Desktop development with C++** workload.
- CMake 3.20 or newer and Git (dependencies are downloaded by CMake the first time).

## Build the engine and the editor

From the repository root:

```powershell
cmake -S . -B build
cmake --build build --config Debug --target JevaingEditor JevaingSandbox
```

The editor is written to `bin\Debug\JevaingEditor.exe`.

> If CMake complains that it "could not find specified instance of Visual
> Studio", the `build` folder was configured with a Visual Studio that is no
> longer installed. Use a new folder and name the generator explicitly, e.g.
> `cmake -S . -B build-vs2022 -G "Visual Studio 17 2022"`.

Check that everything works:

```powershell
.\bin\Debug\JevaingSandbox.exe --gameplay-api-test
.\bin\Debug\JevaingSandbox.exe --self-test
```

## Try the sample games

```powershell
cmake -S . -B build -DJEVAING_BUILD_COINRUSH_SAMPLE=ON -DJEVAING_BUILD_ROLLER3D_SAMPLE=ON
cmake --build build --config Debug --target CoinRush2D Roller3D
.\build\bin\CoinRush2D\Debug\CoinRush2D.exe
.\build\bin\Roller3D\Debug\Roller3D.exe
```

## Create your first project

1. Open `JevaingEditor.exe`.
2. In the Project Browser choose a parent folder and a name (letters, digits,
   `-` or `_`) and press **Create**.
3. The editor opens `Scenes/main.scene`. It already contains:
   - **Camera** – a 3D camera looking forward (+Z), tagged `MainCamera`.
   - **Directional Light** – a `Light` component.
   - **Player** – a cube (Mesh Renderer) with the script `Source/PlayerController.cpp`.
4. Press **Play**. The editor compiles your C++ code and runs the game. Move the
   cube with WASD or the arrow keys; Space makes it grow; Escape quits.

### What a project contains

```text
MyGame/
├─ jevaing.project          name, startup scene, asset and scene folders
├─ CMakeLists.txt           compiles every .c/.cpp of the project into one game
├─ Assets/                  everything loaded at runtime (paths are relative to here)
│  ├─ Audio/  Models/  Prefabs/  Sprites/  Textures/
├─ Scenes/
│  └─ main.scene            text file: entities and their components
└─ Source/
   ├─ Game.cpp              main(): just calls Jevaing::RunProject
   ├─ PlayerController.cpp  an example Behaviour
   └─ GameCode.c / .h       example of plain C code used from C++
```

`Game.cpp` is tiny on purpose:

```cpp
#include <Jevaing/Jevaing.h>

int main(int argc, char** argv)
{
    Jevaing::GameConfig config;
    config.Width = 1280;
    config.Height = 720;
    return Jevaing::RunProject(argc, argv, config);
}
```

`RunProject` finds `jevaing.project` next to the executable (or in a parent
folder while developing), loads the startup scene and runs every Behaviour
attached to its entities. You normally never touch `main` again: all gameplay
goes into Behaviour scripts, exactly like MonoBehaviours in Unity.

## Build a project from the command line

```powershell
cmake -S MyGame -B MyGame\build -DJEVAING_ENGINE_ROOT=C:\path\to\jevaing
cmake --build MyGame\build --config Debug
.\MyGame\build\bin\Debug\MyGame.exe
```

Useful command-line options of any Jevaing game:

| Option | Meaning |
| --- | --- |
| `--frames N` | quit automatically after N frames |
| `--renderer null` | run without a GPU window (tests, CI) |
| `--help` | list all options |

## Next steps

- Learn the editor: [02-editor.md](02-editor.md)
- Write your first Behaviour: [03-scripting.md](03-scripting.md)
- Follow a complete game tutorial: [13-tutorial-2d.md](13-tutorial-2d.md)
