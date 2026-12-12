#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "Types.h"

namespace Jevaing
{
    enum class Key
    {
        W,
        A,
        S,
        D,
        Up,
        Down,
        Left,
        Right,
        Space,
        Enter,
        Escape,
        // Added in 0.0.15. New keys are appended so existing values keep their numbers.
        B, C, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, T, U, V, X, Y, Z,
        Alpha0, Alpha1, Alpha2, Alpha3, Alpha4, Alpha5, Alpha6, Alpha7, Alpha8, Alpha9,
        F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
        LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,
        Tab, Backspace, Delete, Insert, Home, End, PageUp, PageDown,
        Count
    };

    enum class MouseButton
    {
        Left,
        Right,
        Middle,
        Count
    };

    enum class GamepadButton
    {
        A,
        B,
        X,
        Y,
        LeftShoulder,
        RightShoulder,
        View,
        Menu,
        DPadUp,
        DPadDown,
        DPadLeft,
        DPadRight,
        LeftStick,
        RightStick,
        Count
    };

    struct GamepadState
    {
        bool Connected = false;
        float LeftStickX = 0.0f;
        float LeftStickY = 0.0f;
        float RightStickX = 0.0f;
        float RightStickY = 0.0f;
        float LeftTrigger = 0.0f;
        float RightTrigger = 0.0f;
    };

    namespace Input
    {
        bool IsKeyDown(Key key);
        bool IsKeyPressed(Key key);
        bool IsKeyReleased(Key key);

        Vec2 GetMousePosition();
        Vec2 GetMouseDelta();
        float GetMouseWheelDelta();
        bool IsMouseButtonDown(MouseButton button);
        bool IsMouseButtonPressed(MouseButton button);
        bool IsMouseButtonReleased(MouseButton button);

        bool IsGamepadConnected(int index);
        bool IsGamepadButtonDown(int index, GamepadButton button);
        bool IsGamepadButtonPressed(int index, GamepadButton button);
        bool IsGamepadButtonReleased(int index, GamepadButton button);
        GamepadState GetGamepadState(int index);

        // Unity-style helpers --------------------------------------------------
        // Short aliases: Input::GetKey == IsKeyDown, GetKeyDown == IsKeyPressed,
        // GetKeyUp == IsKeyReleased.
        inline bool GetKey(Key key) { return IsKeyDown(key); }
        inline bool GetKeyDown(Key key) { return IsKeyPressed(key); }
        inline bool GetKeyUp(Key key) { return IsKeyReleased(key); }
        inline bool GetMouseButton(MouseButton button) { return IsMouseButtonDown(button); }
        inline bool GetMouseButtonDown(MouseButton button) { return IsMouseButtonPressed(button); }
        inline bool GetMouseButtonUp(MouseButton button) { return IsMouseButtonReleased(button); }

        // Built-in virtual axes, in the range [-1, 1]:
        //   "Horizontal"  A/D, Left/Right, gamepad 0 left stick X / D-pad
        //   "Vertical"    W/S, Up/Down,    gamepad 0 left stick Y / D-pad
        //   "Mouse X", "Mouse Y"  mouse delta in pixels this frame (Y up)
        //   "Mouse ScrollWheel"   wheel notches this frame
        // GetAxis smooths digital keys over ~0.1 s like Unity; GetAxisRaw does not.
        float GetAxis(const std::string& axisName);
        float GetAxisRaw(const std::string& axisName);

        // Built-in virtual buttons:
        //   "Jump"   Space, gamepad A
        //   "Fire1"  Left mouse, Left Ctrl, gamepad X
        //   "Fire2"  Right mouse, Left Alt, gamepad B
        //   "Fire3"  Middle mouse, Left Shift, gamepad Y
        //   "Submit" Enter, Space, gamepad A
        //   "Cancel" Escape, gamepad B
        // Custom buttons can be added with BindButton.
        bool GetButton(const std::string& buttonName);
        bool GetButtonDown(const std::string& buttonName);
        bool GetButtonUp(const std::string& buttonName);
        void BindButton(const std::string& buttonName, Key key);
        void BindButton(const std::string& buttonName, MouseButton button);
        void BindButton(const std::string& buttonName, GamepadButton button);

        bool AnyKey();
        bool AnyKeyDown();

        // Advances GetAxis smoothing. The runtime calls it once per frame.
        void UpdateVirtualAxes(float unscaledDeltaTime);
    }

    class InputMap
    {
    public:
        void Bind(const std::string& action, Key key)
        {
            m_keyBindings[action].push_back(key);
        }

        void Bind(const std::string& action, MouseButton button)
        {
            m_mouseBindings[action].push_back(button);
        }

        bool IsDown(const std::string& action) const
        {
            const auto keyIt = m_keyBindings.find(action);

            if (keyIt != m_keyBindings.end())
            {
                for (Key key : keyIt->second)
                {
                    if (Input::IsKeyDown(key))
                    {
                        return true;
                    }
                }
            }

            const auto mouseIt = m_mouseBindings.find(action);

            if (mouseIt != m_mouseBindings.end())
            {
                for (MouseButton button : mouseIt->second)
                {
                    if (Input::IsMouseButtonDown(button))
                    {
                        return true;
                    }
                }
            }

            return false;
        }

        bool IsPressed(const std::string& action) const
        {
            const auto keyIt = m_keyBindings.find(action);

            if (keyIt != m_keyBindings.end())
            {
                for (Key key : keyIt->second)
                {
                    if (Input::IsKeyPressed(key))
                    {
                        return true;
                    }
                }
            }

            const auto mouseIt = m_mouseBindings.find(action);

            if (mouseIt != m_mouseBindings.end())
            {
                for (MouseButton button : mouseIt->second)
                {
                    if (Input::IsMouseButtonPressed(button))
                    {
                        return true;
                    }
                }
            }

            return false;
        }

        bool IsReleased(const std::string& action) const
        {
            const auto keyIt = m_keyBindings.find(action);

            if (keyIt != m_keyBindings.end())
            {
                for (Key key : keyIt->second)
                {
                    if (Input::IsKeyReleased(key))
                    {
                        return true;
                    }
                }
            }

            const auto mouseIt = m_mouseBindings.find(action);

            if (mouseIt != m_mouseBindings.end())
            {
                for (MouseButton button : mouseIt->second)
                {
                    if (Input::IsMouseButtonReleased(button))
                    {
                        return true;
                    }
                }
            }

            return false;
        }

    private:
        std::unordered_map<std::string, std::vector<Key>> m_keyBindings;
        std::unordered_map<std::string, std::vector<MouseButton>> m_mouseBindings;
    };
}
