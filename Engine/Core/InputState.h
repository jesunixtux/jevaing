#pragma once

#include <Jevaing/Input.h>

namespace Jevaing::Internal::InputState
{
    void BeginFrame();
    void SetKeyState(Key key, bool isDown);
    void SetMouseButtonState(MouseButton button, bool isDown);
    void SetMousePosition(float x, float y);
    void AddMouseWheelDelta(float delta);
    void Reset();

    // When true (the legacy default) the platform window closes on Escape.
    void SetQuitOnEscape(bool quit);
    bool GetQuitOnEscape();
}
