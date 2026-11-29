# Tutorial: código C++ en objetos de Hierarchy

1. Abre un proyecto en JevaingEditor. En **Project**, selecciona `Source` y pulsa **Create + > C++ Script**. Escribe un nombre como `Mover.cpp`.
2. Abre `Source/Mover.cpp` con tu editor de código. La función `Update` recibe la escena, el ID del objeto y los segundos transcurridos desde el último frame. Modifica el objeto con `scene.FindEntity(entityId)`.
3. Arrastra la ficha `Mover.cpp` desde **Project** hasta cualquier objeto de **Hierarchy**. En **Inspector > Scripts** verás `Source/Mover.cpp`. Puedes adjuntar varios scripts distintos y quitar cada uno con **Remove**.
4. Guarda la escena (`Ctrl+S`). En **Build Settings**, incluye esa escena, marca la confianza de los scripts CMake del proyecto y compila. Ejecuta el juego compilado para probar el C++.

Ejemplo de movimiento horizontal dentro de `Update`:

```cpp
auto* entity = scene.FindEntity(entityId);
if (!entity) return;
entity->Transform.LocalTransform.Position.X +=
    static_cast<float>(deltaTime) * 2.0f;
```

El archivo generado ya registra su función con `Jevaing::RegisterScript("Source/Mover.cpp", Update)`. Si escribes un `.cpp` desde cero, debes añadir ese registro con la ruta relativa exacta que aparece en Inspector. El archivo debe estar dentro de `Source` y tener extensión `.cpp`.

**Importante:** Play/Simulate Scene dentro del editor previsualiza una copia de la escena, pero no compila el código del proyecto. Para ver cambios en C++, vuelve a compilar y ejecutar el juego. No arrastres archivos C++ de origen desconocido: el build ejecuta código del proyecto con los permisos de tu usuario.
