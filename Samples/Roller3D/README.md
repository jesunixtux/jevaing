# Roller 3D

## English

Roll a physics ball around an arena, jump and collect eight spinning pickups.
Demonstrates forces, ground raycasts, prefab triggers, a follow camera,
directional lighting, a skybox, HUD and a saved best time.

From the repository root:

```powershell
cmake -S . -B build -DJEVAING_BUILD_ROLLER3D_SAMPLE=ON
cmake --build build --config Debug --target Roller3D
.\build\bin\Roller3D\Debug\Roller3D.exe
.\build\bin\Roller3D\Debug\Roller3D.exe --logic-test
```

Controls: WASD/arrows roll, Space jumps, R restarts, Escape quits.
[Step-by-step tutorial](../../docs/en/14-tutorial-3d.md).

## Español

Mueve una bola por una arena, salta y recoge ocho objetos giratorios.
Demuestra fuerzas, raycasts para detectar el suelo, triggers, prefabs,
cámara de seguimiento, iluminación, cielo y mejor tiempo guardado.
Usa los comandos anteriores desde la raíz del repositorio.

Controles: WASD/flechas mueve, Espacio salta, R reinicia, Escape sale.
`--logic-test` comprueba física y recogida de objetos sin ventana; la apariencia
y el manejo requieren probar el juego.
[Tutorial paso a paso](../../docs/es/14-tutorial-3d.md).
