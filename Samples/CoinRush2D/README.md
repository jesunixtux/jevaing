# Coin Rush 2D

## English

Collect 15 coins, avoid bouncing enemies and survive with three lives.
Includes menu/game scenes, UI buttons, Behaviour scripts, prefab spawning,
2D triggers, sprite animation, WAV effects, pause and a saved best score.

From the repository root:

```powershell
cmake -S . -B build -DJEVAING_BUILD_COINRUSH_SAMPLE=ON
cmake --build build --config Debug --target CoinRush2D
.\build\bin\CoinRush2D\Debug\CoinRush2D.exe
.\build\bin\CoinRush2D\Debug\CoinRush2D.exe --logic-test
```

Controls: WASD/arrows move, P pauses, R/Enter retries after the game ends,
Escape returns to the menu. Enter starts from the menu; Escape quits there.
Open this project in the editor and include both scenes in Build Settings.

[Step-by-step tutorial](../../docs/en/13-tutorial-2d.md).

## Español

Recoge 15 monedas y evita los enemigos con tres vidas. Incluye menú, botones,
prefabs, física 2D, animación, sonidos, pausa y récord guardado.
Compila y ejecuta con los comandos anteriores desde la raíz del repositorio.

Controles: WASD/flechas mueve, P pausa, R/Intro repite tras terminar,
Escape vuelve al menú. En el menú, Intro inicia y Escape sale.
En el editor, incluye **menu.scene y game.scene** en Build Settings.

`--logic-test` comprueba lógica y recogida de monedas sin ventana; no valida
visualmente el juego ni comprueba que se oiga el audio.

[Tutorial paso a paso](../../docs/es/13-tutorial-2d.md).
