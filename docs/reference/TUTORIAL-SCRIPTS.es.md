# Tutorial: código C++ en objetos de Hierarchy

1. Abre un proyecto en JevaingEditor. En **Project**, selecciona la carpeta donde quieres guardar el código y pulsa **Create + > C++ Script**. Escribe un nombre como `Mover.cpp`.
2. Haz doble clic en `Mover.cpp` para abrirlo con el editor de código asociado a `.cpp`. La función `Update` recibe la escena, el ID del objeto y los segundos transcurridos desde el último frame. Modifica el objeto con `scene.FindEntity(entityId)`.
3. Arrastra la ficha `Mover.cpp` desde **Project** hasta un objeto de **Hierarchy** o hasta la zona **Scripts** de su Inspector. También puedes seleccionar el archivo y usar **Attach selected script**. En **Inspector > Scripts** verás su ruta relativa al proyecto y su estado: `[ok]` si está registrado, o `[!]` con el motivo (archivo inexistente, sin `RegisterScript`, o registrado con otra ruta). Puedes adjuntar varios scripts distintos, abrirlos con **Open** y quitar cada uno con **Remove**.
4. Pulsa **Play**. El editor compila el C/C++ actualizado en segundo plano (la interfaz sigue respondiendo), muestra la fase, el tiempo y el log en **Game**, y permite **Cancel**. Los errores de compilación aparecen en **Game** y en **Console**. Después prepara una copia temporal de la escena abierta (incluidos los cambios sin guardar; el archivo de la escena no se modifica) y abre el juego en **Game**. **Stop** cierra el juego. Para exportar una build independiente, usa **Build Settings**.

Ejemplo de movimiento horizontal dentro de `Update`:

```cpp
auto* entity = scene.FindEntity(entityId);
if (!entity) return;
entity->Transform.LocalTransform.Position.X +=
    static_cast<float>(deltaTime) * 2.0f;
```

El archivo generado ya registra su función con la ruta relativa correcta, por ejemplo `Jevaing::RegisterScript("Assets/Mover.cpp", Update)` si se creó en `Assets`. Si escribes un `.cpp` desde cero, debes añadir ese registro con la ruta relativa exacta que aparece en Inspector. El archivo debe estar dentro del proyecto y tener extensión `.cpp`. Los proyectos anteriores deben incluir esa carpeta en `GAME_SOURCES` de su `CMakeLists.txt` para compilar el script. Si renombras o duplicas un `.cpp` desde **Project**, el editor actualiza la ruta de `RegisterScript` y las referencias de la escena abierta (guárdala para conservarlas). Los archivos `.c` y `.h` se compilan en el juego, pero solo los `.cpp` con `RegisterScript` se pueden adjuntar a objetos.

**Importante:** **Play** (barra verde, modo PLAY) compila y ejecuta el juego; **Simulate Scene** (barra azul, modo SIMULATE) prueba la física y la escena dentro del editor, **sin compilar C++: los scripts no se ejecutan**. El build ejecuta el código C++ y CMake del proyecto con los permisos de tu usuario.
