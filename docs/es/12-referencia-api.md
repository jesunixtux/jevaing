# 12. Referencia de la API

La API pública está en `Api/Include/Jevaing`, bajo el espacio de nombres
`Jevaing`. Incluye `<Jevaing/Jevaing.h>`. Las listas siguientes son índices de
métodos, no declaraciones completas para copiar.

| Cabecera | Contenido |
| --- | --- |
| `Behaviour.h` | Behaviour, GameObject y eventos de colisión |
| `Components.h` | Componentes de renderizado, audio, UI y física |
| `Runtime.h` | Time, Screen, Application, Debug, PlayerPrefs, SceneManager, RunProject |
| `Mathf.h` | Matemáticas y números aleatorios |
| `Scene.h` | Entidades, jerarquías, serialización, prefabs |
| `Input.h` | Teclado, ratón, mandos y acciones |
| `Audio.h` | Clips, reproducción, música y volumen |
| `Types.h` | Vec2, Vec3, Color, Mat4 y Transform |
| `Graphics2D.h`, `Graphics3D.h` | Dibujo inmediato |
| `Physics.h` | Mundos físicos y raycasts |

## Behaviour y GameObject

Callbacks: `Awake`, `OnEnable`, `Start`, `Update(float)`, `FixedUpdate(float)`,
`LateUpdate(float)`, `OnDisable`, `OnDestroy`, `OnGUI(Graphics2D&)`, `OnClick`.
Colisiones: `OnCollisionEnter/Exit`, `OnTriggerEnter/Exit` y variantes con sufijo
`2D`. Las colisiones reciben `Collision2D/3D`; los triggers, `const GameObject&`.

Helpers: `GetComponent<T>`, `AddComponent<T>`, `GetBehaviour<T>`, `Find`,
`FindWithTag`, `FindGameObjectsWithTag`, `FindObjectOfType<T>`,
`FindObjectsOfType<T>`, `Instantiate`, `CreateGameObject`, `Destroy`,
`Invoke`, `InvokeRepeating`, `CancelInvoke`.

`GameObject` ofrece además identidad, Transform, jerarquía y atajos físicos:
consulta [la tabla de métodos](04-gameobjects-y-componentes.md).

## Servicios globales

- `Time`: `DeltaTime`, `UnscaledDeltaTime`, `Elapsed`, `RealtimeSinceStartup`,
  `FixedDeltaTime/SetFixedDeltaTime`, `TimeScale/SetTimeScale`, `FrameCount`,
  `MaximumDeltaTime/SetMaximumDeltaTime`.
- `Screen`: `Width`, `Height`, `AspectRatio`.
- `Application`: `Quit`, `IsQuitRequested`, `DataPath`, `PersistentDataPath`,
  `ProductName`, `SetProductName`, `SetQuitOnEscape`.
- `Debug`: `Log`, `LogWarning`, `LogError`; aceptan varios argumentos.
- `PlayerPrefs`: `SetInt/GetInt`, `SetFloat/GetFloat`, `SetString/GetString`,
  `HasKey`, `DeleteKey`, `DeleteAll`, `Save`.
- `SceneManager`: `LoadScene`, `ReloadScene`, `GetActiveScene`, `GetActiveScenePath`.

## Matemáticas

`Mathf` incluye `PI`, `Deg2Rad`, `Rad2Deg`, `Epsilon`, `Infinity`, funciones
trigonométricas, `Clamp`, `Clamp01`, `Lerp`, `InverseLerp`, `MoveTowards`,
`SmoothStep`, `SmoothDamp`, `Approximately`, `Repeat`, `PingPong`,
`DeltaAngle`, `LerpAngle` y `ClampMagnitude`.

`Random`: `InitState`, `Value`, `Range`, `InsideUnitCircle`, `InsideUnitSphere`,
`OnUnitSphere`, `ColorHSV`. El máximo de `Range(int,int)` es exclusivo.

`Vec2` y `Vec3` admiten aritmética, `Dot`, `Length`, `Normalize`, `Distance`,
`Lerp`, `Scale` y constantes direccionales. `Vec3` también usa `Cross`.
`Color` contiene RGBA y colores predefinidos como `Color::White()`.

## Escenas, física y dibujo

`Scene`: `CreateEntity`, `FindEntity`, `SetParent`, `GetWorldTransform`,
`Instantiate`, `InstantiatePrefab`, `SavePrefab`, `Destroy`, `SetActive`,
`Load`, `Save`, `RefreshAssets`, `ScreenToWorld2D`, `WorldToScreen2D`,
`Physics2D`, `Physics3D`.

Los mundos físicos ofrecen `SetLinearVelocity`, `GetLinearVelocity`,
`ApplyForce`, `ApplyImpulse`, `SetAngularVelocity`, `SetBodyTransform`,
`Raycast`, `HasBody`, `GetCollisionEvents` y `GetTriggerEvents`.

`Graphics2D`: `Clear`, `DrawTriangle`, `DrawQuad`, `DrawSprite`,
`DrawSpriteQuad`, `DrawText2D`. `MeasureText2D` mide la anchura del texto.
`Graphics3D`: `SetCamera`, `DrawSkybox`, `DrawCube`, `DrawMesh`,
`SetDirectionalLight`.

Consulta [Entrada](05-entrada.md) y [Audio](10-audio.md) para sus métodos.
Para un juego habitual usa `RunProject(argc, argv, config)`. Para controlar el
bucle deriva de `Game` y llama a `Jevaing::Run(game, config, argc, argv)`.
Las firmas y parámetros exactos están en las cabeceras públicas y en el
[índice ampliado en inglés](../en/12-api-reference.md).
