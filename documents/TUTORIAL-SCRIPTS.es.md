# Tutorial: código C++ en objetos de Hierarchy

1. Abre un proyecto en JevaingEditor. En **Project**, selecciona la carpeta donde quieres guardar el código y pulsa **Create + > C++ Script**. Escribe un nombre como `Mover.cpp`.
2. Haz doble clic en `Mover.cpp` para abrirlo con el editor de código asociado a `.cpp`. La función `Update` recibe la escena, el ID del objeto y los segundos transcurridos desde el último frame. Modifica el objeto con `scene.FindEntity(entityId)`.
3. Arrastra la ficha `Mover.cpp` desde **Project** hasta un objeto de **Hierarchy** o hasta la zona **Scripts** de su Inspector. También puedes seleccionar el archivo y usar **Attach selected .cpp**. En **Inspector > Scripts** verás su ruta relativa al proyecto. Puedes adjuntar varios scripts distintos y quitar cada uno con **Remove**.
4. Pulsa **Play**. El editor compila el C++ actualizado, prepara una copia de la escena abierta (incluidos los cambios sin guardar) y abre el juego en **Game**. Para exportar una build independiente, usa **Build Settings**.

Ejemplo de movimiento horizontal dentro de `Update`:

```cpp
auto* entity = scene.FindEntity(entityId);
if (!entity) return;
entity->Transform.LocalTransform.Position.X +=
    static_cast<float>(deltaTime) * 2.0f;
```

El archivo generado ya registra su función con la ruta relativa correcta, por ejemplo `Jevaing::RegisterScript("Assets/Mover.cpp", Update)` si se creó en `Assets`. Si escribes un `.cpp` desde cero, debes añadir ese registro con la ruta relativa exacta que aparece en Inspector. El archivo debe estar dentro del proyecto y tener extensión `.cpp`. Los proyectos anteriores deben incluir esa carpeta en `GAME_SOURCES` de su `CMakeLists.txt` para compilar el script.

**Importante:** **Play** compila y ejecuta el juego; **Simulate Scene** prueba la física y la escena dentro del editor, sin compilar C++. El build ejecuta el código C++ y CMake del proyecto con los permisos de tu usuario.
