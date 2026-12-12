# 5. Input

All functions are in `Jevaing::Input`.

## Keyboard

```cpp
if (Input::GetKey(Key::Space))      { /* held */ }
if (Input::GetKeyDown(Key::Space))  { /* pressed this frame */ }
if (Input::GetKeyUp(Key::Space))    { /* released this frame */ }
```

`IsKeyDown` / `IsKeyPressed` / `IsKeyReleased` are the same functions with the
older names.

Available keys (`Jevaing::Key`): `A`–`Z`, `Alpha0`–`Alpha9`, `F1`–`F12`, `Up`,
`Down`, `Left`, `Right`, `Space`, `Enter`, `Escape`, `Tab`, `Backspace`,
`Delete`, `Insert`, `Home`, `End`, `PageUp`, `PageDown`, `LeftShift`,
`RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`.

## Mouse

```cpp
Vec2 pixels = Input::GetMousePosition();        // window pixels, (0,0) top-left
Vec2 delta  = Input::GetMouseDelta();
float wheel = Input::GetMouseWheelDelta();      // notches this frame
if (Input::GetMouseButtonDown(MouseButton::Left)) { ... }
```

In a 2D game convert the mouse to world units with the scene:

```cpp
Vec2 world = GetScene().ScreenToWorld2D(Input::GetMousePosition());
```

## Virtual axes (Input.GetAxis)

| Name | Sources | Range |
| --- | --- | --- |
| `"Horizontal"` | A/D, ←/→, gamepad 0 left stick X and D-pad | -1..1 |
| `"Vertical"` | W/S, ↑/↓, gamepad 0 left stick Y and D-pad | -1..1 |
| `"Mouse X"`, `"Mouse Y"` | mouse movement this frame (pixels, Y up) | any |
| `"Mouse ScrollWheel"` | wheel notches this frame | any |

`GetAxis` smooths keyboard input (reaches ±1 in 0.1 s, snaps to 0 when you
reverse direction) and uses the analog stick value. `GetAxisRaw` returns -1, 0
or 1 with no smoothing.

```cpp
Vec2 move = { Input::GetAxis("Horizontal"), Input::GetAxis("Vertical") };
```

## Virtual buttons (Input.GetButton)

| Name | Default bindings |
| --- | --- |
| `"Jump"` | Space, gamepad A |
| `"Fire1"` | Left mouse, Left Ctrl, gamepad X |
| `"Fire2"` | Right mouse, Left Alt, gamepad B |
| `"Fire3"` | Middle mouse, Left Shift, gamepad Y |
| `"Submit"` | Enter, Space, gamepad A |
| `"Cancel"` | Escape, gamepad B |

```cpp
if (Input::GetButtonDown("Jump")) Jump();
Input::BindButton("Dash", Key::LeftShift);          // your own button
Input::BindButton("Dash", GamepadButton::RightShoulder);
```

`Input::AnyKey()` and `Input::AnyKeyDown()` also exist.

## Gamepads (XInput on Windows)

```cpp
if (Input::IsGamepadConnected(0))
{
    GamepadState pad = Input::GetGamepadState(0);   // LeftStickX/Y, RightStickX/Y, triggers
    if (Input::IsGamepadButtonPressed(0, GamepadButton::A)) Jump();
}
```

## Action maps

`InputMap` groups several keys/mouse buttons under one action name:

```cpp
InputMap map;
map.Bind("Shoot", Key::J);
map.Bind("Shoot", MouseButton::Left);
if (map.IsPressed("Shoot")) Shoot();
```

## Escape and quitting

Games started with `RunProject` do **not** close when Escape is pressed (Unity
behaviour), so you can use it for pause menus. Quit explicitly:

```cpp
if (Input::GetButtonDown("Cancel")) Application::Quit();
```

To restore the old "Escape closes the window" behaviour call
`Application::SetQuitOnEscape(true)` in a `Start`.
