# 5. Entrada (teclado, ratón y mando)

Todas las funciones están en `Jevaing::Input`.

## Teclado

```cpp
if (Input::GetKey(Key::Space))      { /* mantenida */ }
if (Input::GetKeyDown(Key::Space))  { /* pulsada en este fotograma */ }
if (Input::GetKeyUp(Key::Space))    { /* soltada en este fotograma */ }
```

`IsKeyDown` / `IsKeyPressed` / `IsKeyReleased` son las mismas funciones con los
nombres antiguos.

Teclas disponibles (`Jevaing::Key`): `A`–`Z`, `Alpha0`–`Alpha9`, `F1`–`F12`,
`Up`, `Down`, `Left`, `Right`, `Space`, `Enter`, `Escape`, `Tab`, `Backspace`,
`Delete`, `Insert`, `Home`, `End`, `PageUp`, `PageDown`, `LeftShift`,
`RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`.

## Ratón

```cpp
Vec2 pixels = Input::GetMousePosition();        // píxeles de la ventana, (0,0) arriba a la izquierda
Vec2 delta  = Input::GetMouseDelta();
float wheel = Input::GetMouseWheelDelta();      // muescas en este fotograma
if (Input::GetMouseButtonDown(MouseButton::Left)) { ... }
```

En un juego 2D convierte el ratón a unidades del mundo con la escena:

```cpp
Vec2 world = GetScene().ScreenToWorld2D(Input::GetMousePosition());
```

## Ejes virtuales (Input.GetAxis)

| Nombre | Fuentes | Rango |
| --- | --- | --- |
| `"Horizontal"` | A/D, ←/→, stick izquierdo X y cruceta del mando 0 | -1..1 |
| `"Vertical"` | W/S, ↑/↓, stick izquierdo Y y cruceta del mando 0 | -1..1 |
| `"Mouse X"`, `"Mouse Y"` | movimiento del ratón en este fotograma (píxeles, Y hacia arriba) | cualquiera |
| `"Mouse ScrollWheel"` | muescas de la rueda en este fotograma | cualquiera |

`GetAxis` suaviza el teclado (llega a ±1 en 0,1 s y vuelve a 0 al cambiar de
sentido) y usa el valor analógico del stick. `GetAxisRaw` devuelve -1, 0 o 1 sin
suavizado.

```cpp
Vec2 move = { Input::GetAxis("Horizontal"), Input::GetAxis("Vertical") };
```

## Botones virtuales (Input.GetButton)

| Nombre | Asignaciones por defecto |
| --- | --- |
| `"Jump"` | Espacio, botón A del mando |
| `"Fire1"` | Clic izquierdo, Ctrl izquierdo, botón X |
| `"Fire2"` | Clic derecho, Alt izquierdo, botón B |
| `"Fire3"` | Clic central, Mayús izquierda, botón Y |
| `"Submit"` | Intro, Espacio, botón A |
| `"Cancel"` | Escape, botón B |

```cpp
if (Input::GetButtonDown("Jump")) Jump();
Input::BindButton("Dash", Key::LeftShift);          // tu propio botón
Input::BindButton("Dash", GamepadButton::RightShoulder);
```

También existen `Input::AnyKey()` e `Input::AnyKeyDown()`.

## Mandos (XInput en Windows)

```cpp
if (Input::IsGamepadConnected(0))
{
    GamepadState pad = Input::GetGamepadState(0);   // LeftStickX/Y, RightStickX/Y, gatillos
    if (Input::IsGamepadButtonPressed(0, GamepadButton::A)) Jump();
}
```

## Mapas de acciones

`InputMap` agrupa varias teclas/botones del ratón bajo un nombre de acción:

```cpp
InputMap map;
map.Bind("Shoot", Key::J);
map.Bind("Shoot", MouseButton::Left);
if (map.IsPressed("Shoot")) Shoot();
```

## Escape y salir del juego

Los juegos iniciados con `RunProject` **no** se cierran al pulsar Escape (como
en Unity), así puedes usarlo para menús de pausa. Sal explícitamente:

```cpp
if (Input::GetButtonDown("Cancel")) Application::Quit();
```

Para recuperar el comportamiento antiguo ("Escape cierra la ventana") llama a
`Application::SetQuitOnEscape(true)` en un `Start`.
