# 1. Primeros pasos

## Requisitos

- Windows 10 u 11 de 64 bits (el editor y el renderizador DirectX 11 son solo para Windows).
- Visual Studio 2022 o 2026 con la carga de trabajo **Desarrollo para el escritorio con C++**.
- CMake 3.20 o superior y Git (CMake descarga las dependencias la primera vez).

## Compilar el motor y el editor

Desde la raíz del repositorio:

```powershell
cmake -S . -B build
cmake --build build --config Debug --target JevaingEditor JevaingSandbox
```

El editor queda en `bin\Debug\JevaingEditor.exe`.

> Si CMake dice "could not find specified instance of Visual Studio", la carpeta
> `build` se configuró con un Visual Studio que ya no está instalado. Usa otra
> carpeta e indica el generador, por ejemplo
> `cmake -S . -B build-vs2022 -G "Visual Studio 17 2022"`.

Comprueba que todo funciona:

```powershell
.\bin\Debug\JevaingSandbox.exe --gameplay-api-test
.\bin\Debug\JevaingSandbox.exe --self-test
```

## Prueba los juegos de ejemplo

```powershell
cmake -S . -B build -DJEVAING_BUILD_COINRUSH_SAMPLE=ON -DJEVAING_BUILD_ROLLER3D_SAMPLE=ON
cmake --build build --config Debug --target CoinRush2D Roller3D
.\build\bin\CoinRush2D\Debug\CoinRush2D.exe
.\build\bin\Roller3D\Debug\Roller3D.exe
```

## Crea tu primer proyecto

1. Abre `JevaingEditor.exe`.
2. En el Project Browser elige una carpeta y un nombre (letras, números, `-` o
   `_`) y pulsa **Create**.
3. El editor abre `Scenes/main.scene`, que ya contiene:
   - **Camera** – una cámara 3D que mira hacia delante (+Z), con la etiqueta `MainCamera`.
   - **Directional Light** – un componente `Light`.
   - **Player** – un cubo (Mesh Renderer) con el script `Source/PlayerController.cpp`.
4. Pulsa **Play**. El editor compila tu código C++ y ejecuta el juego. Mueve el
   cubo con WASD o las flechas; Espacio lo agranda; Escape cierra.

### Qué contiene un proyecto

```text
MyGame/
├─ jevaing.project          nombre, escena inicial, carpetas de assets y escenas
├─ CMakeLists.txt           compila todos los .c/.cpp del proyecto en un juego
├─ Assets/                  todo lo que se carga al jugar (rutas relativas a esta carpeta)
│  ├─ Audio/  Models/  Prefabs/  Sprites/  Textures/
├─ Scenes/
│  └─ main.scene            archivo de texto: entidades y sus componentes
└─ Source/
   ├─ Game.cpp              main(): solo llama a Jevaing::RunProject
   ├─ PlayerController.cpp  un Behaviour de ejemplo
   └─ GameCode.c / .h       ejemplo de código C usado desde C++
```

`Game.cpp` es pequeño a propósito:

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

`RunProject` busca `jevaing.project` junto al ejecutable (o en una carpeta
superior mientras desarrollas), carga la escena inicial y ejecuta todos los
Behaviours de sus entidades. Normalmente no vuelves a tocar `main`: toda la
lógica va en scripts Behaviour, igual que los MonoBehaviour de Unity.

## Compilar un proyecto desde la línea de comandos

```powershell
cmake -S MyGame -B MyGame\build -DJEVAING_ENGINE_ROOT=C:\ruta\a\jevaing
cmake --build MyGame\build --config Debug
.\MyGame\build\bin\Debug\MyGame.exe
```

Opciones útiles de cualquier juego hecho con Jevaing:

| Opción | Significado |
| --- | --- |
| `--frames N` | salir automáticamente tras N fotogramas |
| `--renderer null` | ejecutar sin ventana de GPU (pruebas, CI) |
| `--help` | ver todas las opciones |

## Siguientes pasos

- Aprende el editor: [02-editor.md](02-editor.md)
- Escribe tu primer Behaviour: [03-scripts.md](03-scripts.md)
- Sigue un tutorial completo: [13-tutorial-2d.md](13-tutorial-2d.md)
