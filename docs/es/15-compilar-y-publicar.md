# 15. Compilar y publicar

## Icono y metadatos de versión

Configura un icono, nombre del juego, estudio y versión en **Project
Settings** (ver [02-editor.md](02-editor.md)) antes de compilar. Se incrustan
como un recurso Win32 real: el icono aparece en la barra de tareas, la barra
de título y el Explorador, y los metadatos se ven en Propiedades → Detalles
del ejecutable.

## Desde el editor

1. Abre Build Settings y marca todas las escenas necesarias.
2. Elige la escena inicial y una carpeta de salida dentro del proyecto.
3. Selecciona Release para distribuir, o Debug para depurar.
4. Confirma la confianza en los scripts de compilación del proyecto.
5. Pulsa **Build Windows Desktop x64**.

La salida contiene el ejecutable, `jevaing.project`, `Assets/` y las escenas
seleccionadas en `Scenes/`. Comparte la carpeta completa, por ejemplo en ZIP.
El destinatario no necesita instalar Jevaing.

El destino gráfico actual es Windows de 64 bits con DirectX 11. Una build
enlazada al runtime dinámico puede necesitar Visual C++ Redistributable.
Distribuye Release; Debug puede depender de componentes de desarrollo.

## Línea de comandos

Desde la carpeta que contiene tu proyecto:

```powershell
cmake -S MyGame -B MyGame\build -DJEVAING_ENGINE_ROOT=C:\ruta\a\jevaing
cmake --build MyGame\build --config Release
```

La plantilla copia el ejecutable y los recursos a `MyGame\build\bin\Release`.
Para compilar los ejemplos desde la raíz del motor:

```powershell
cmake -S . -B build -DJEVAING_BUILD_COINRUSH_SAMPLE=ON -DJEVAING_BUILD_ROLLER3D_SAMPLE=ON
cmake --build build --config Release --target CoinRush2D Roller3D
```

## Consola y portabilidad

Por defecto la consola sirve para ver `Debug::Log`. El
[capítulo en inglés](../en/15-build-and-publish.md) incluye la configuración
para ocultarla sin cambiar `main()`.
`Samples/SkyDodge2D/CMakeLists.txt` y `VerifyPortable.ps1` muestran una build
con runtime estático y su verificación de dependencias.

## Comprobación antes de compartir

- Todas las escenas usadas por `LoadScene` están incluidas.
- Todos los recursos cargados están bajo Assets.
- La build es Release.
- El juego funciona al extraer el ZIP en otra carpeta.
- `MyGame.exe --frames 120 --renderer null` termina correctamente.
- Has probado también gráficos, sonido, controles y cambios de escena.

Las pruebas sin ventana no comprueban la imagen ni el audio.
Linux/macOS solo disponen del núcleo sin renderizado gráfico; Xbox sigue
siendo experimental. Consulta [BUILD.md](../reference/BUILD.md).
