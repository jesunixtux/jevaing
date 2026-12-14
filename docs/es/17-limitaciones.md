# 17. Limitaciones actuales

Jevaing permite crear juegos pequeños 2D y 3D con un flujo parecido al de Unity.
No implementa casi todas las funciones de Unity ni es todavía un motor de
producción equivalente.

## Scripts

- `JEVAING_FIELD` expone un campo `float`/`int`/`bool` de un Behaviour para
  serialización por objeto, editable desde el Inspector. El editor no
  tiene compilados los scripts del proyecto, así que no puede leer su
  reflexión por sí mismo: la aprende de un manifiesto que la propia build
  de Play escribe la primera vez que se presiona Play con ese script
  adjunto a la escena abierta.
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
- `Assets::LoadFont` rasteriza un archivo .ttf/.otf real (ASCII + Latin-1
  Supplement, cubre español y la mayoría de idiomas de Europa occidental)
  y `DrawText2D`/`MeasureText2D` lo aceptan; la fuente de mapa de bits 5×7
  integrada sigue siendo la opción por defecto si no se pasa ninguna
  fuente. Los componentes UIText/UIButton todavía solo usan la fuente de
  mapa de bits (sin selector de fuente en el Inspector); usa un `Font`
  desde código vía `OnGUI` por ahora.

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
