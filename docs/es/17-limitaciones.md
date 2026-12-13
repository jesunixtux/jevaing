# 17. Limitaciones actuales

Jevaing permite crear juegos pequeños 2D y 3D con un flujo parecido al de Unity.
No implementa casi todas las funciones de Unity ni es todavía un motor de
producción equivalente.

## Scripts

- `JEVAING_FIELD` expone un campo `float`/`int`/`bool` de un Behaviour para
  serialización por objeto (guardado en el `.scene`, aplicado antes de
  `Awake()`), pero todavía no hay UI de Inspector para editarlo: el
  proceso del editor nunca tiene compilados los scripts propios del
  proyecto, así que no puede leer su reflexión sin ejecutar código del
  proyecto fuera de Play/Build. Por ahora se edita a mano (líneas
  `scriptfield=` en el archivo `.scene`).
- Sin corutinas, `DontDestroyOnLoad` ni recarga de código en caliente.
- Cambiar C++ requiere recompilar; Play automatiza la compilación.

## Renderizado

- Renderizador gráfico disponible en Windows con DirectX 11.
- Una luz direccional; sin sombras, posprocesado, partículas, terreno o editor
  completo de materiales y shaders.
- Sin LOD ni culling 3D que tenga en cuenta todas las rotaciones.
- Sin tilemaps, atlas de sprites, recorte automático o imágenes de nueve zonas.
- Una cámara principal por tipo; sin render textures.
- Camera 2D no rota la vista.
- Fuente integrada 5×7; cubre ASCII más letras acentuadas del español y ¿ ¡,
  pero no hay fuentes TrueType ni acentos de otros idiomas todavía.

## Física

- Sin articulaciones, resortes, matriz de colisión por capas ni materiales
  físicos compartidos como assets.
- Sin opciones públicas de colisión continua.
- Los cuerpos dinámicos deben estar en la raíz, sin padre.
- Un collider 3D por entidad.
- Sin congelación por ejes en 3D; en 2D sí existe Freeze Rotation.

## Animación, audio e interfaz

- Animación de sprites por secuencia de imágenes, sin Animator, blend trees
  ni animación esquelética.
- Audio solo en Windows, sin posición 3D, tono, efectos o grupos de mezcla.
- UI básica: Canvas, Image, Text y Button; sin controles de texto, sliders,
  scroll o distribución automática.

## Editor y plataformas

- Sin ventana de animación o configuración avanzada de importación. Deshacer/Rehacer
  cubre los cambios de escena (ver [02-editor.md](02-editor.md#deshacer-y-rehacer));
  no cubre Play/Simulate (Stop ya restaura la Edit Scene).
- Los prefabs se crean con código o archivos de texto, sin modo visual de edición.
- Los paneles Game y Scene también usan el pipeline real de DirectX 11 en
  modo Edit/Simulate, incluido el modo Ortho de Scene View (cámara
  ortográfica real, no una aproximación).
- macOS/Linux solo tienen el núcleo sin gráficos; Xbox es experimental.

El [roadmap](../../ROADMAP.md) recoge prioridades; el
[estado de pruebas](../reference/TESTING.md) distingue lo verificado de lo pendiente.
