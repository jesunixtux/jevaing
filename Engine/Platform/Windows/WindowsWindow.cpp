#ifdef _WIN32

#include "WindowsWindow.h"

#include <string>
#include <windowsx.h>

#include "../../Core/InputState.h"

namespace
{
    std::wstring Utf8ToWide(const std::string& text)
    {
        if (text.empty())
        {
            return {};
        }

        const int requiredSize = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            nullptr,
            0
        );

        if (requiredSize <= 0)
        {
            return {};
        }

        std::wstring result(static_cast<std::size_t>(requiredSize), L'\0');

        const int convertedSize = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            result.data(),
            requiredSize
        );

        if (convertedSize != requiredSize)
        {
            return {};
        }

        return result;
    }

    bool TryMapKey(WPARAM virtualKey, LPARAM lParam, Jevaing::Key& key)
    {
        using Jevaing::Key;
        const bool extended = (lParam & (1 << 24)) != 0;
        if (virtualKey >= '0' && virtualKey <= '9')
        {
            key = static_cast<Key>(static_cast<int>(Key::Alpha0) + static_cast<int>(virtualKey - '0'));
            return true;
        }
        if (virtualKey >= VK_F1 && virtualKey <= VK_F12)
        {
            key = static_cast<Key>(static_cast<int>(Key::F1) + static_cast<int>(virtualKey - VK_F1));
            return true;
        }
        switch (virtualKey)
        {
            case 'B': key = Key::B; return true;
            case 'C': key = Key::C; return true;
            case 'E': key = Key::E; return true;
            case 'F': key = Key::F; return true;
            case 'G': key = Key::G; return true;
            case 'H': key = Key::H; return true;
            case 'I': key = Key::I; return true;
            case 'J': key = Key::J; return true;
            case 'K': key = Key::K; return true;
            case 'L': key = Key::L; return true;
            case 'M': key = Key::M; return true;
            case 'N': key = Key::N; return true;
            case 'O': key = Key::O; return true;
            case 'P': key = Key::P; return true;
            case 'Q': key = Key::Q; return true;
            case 'R': key = Key::R; return true;
            case 'T': key = Key::T; return true;
            case 'U': key = Key::U; return true;
            case 'V': key = Key::V; return true;
            case 'X': key = Key::X; return true;
            case 'Y': key = Key::Y; return true;
            case 'Z': key = Key::Z; return true;
            case VK_SHIFT:
                key = MapVirtualKeyW(static_cast<UINT>((lParam >> 16) & 0xff), MAPVK_VSC_TO_VK_EX) == VK_RSHIFT
                    ? Key::RightShift : Key::LeftShift;
                return true;
            case VK_CONTROL: key = extended ? Key::RightControl : Key::LeftControl; return true;
            case VK_MENU: key = extended ? Key::RightAlt : Key::LeftAlt; return true;
            case VK_TAB: key = Key::Tab; return true;
            case VK_BACK: key = Key::Backspace; return true;
            case VK_DELETE: key = Key::Delete; return true;
            case VK_INSERT: key = Key::Insert; return true;
            case VK_HOME: key = Key::Home; return true;
            case VK_END: key = Key::End; return true;
            case VK_PRIOR: key = Key::PageUp; return true;
            case VK_NEXT: key = Key::PageDown; return true;
            case 'W': key = Jevaing::Key::W; return true;
            case 'A': key = Jevaing::Key::A; return true;
            case 'S': key = Jevaing::Key::S; return true;
            case 'D': key = Jevaing::Key::D; return true;
            case VK_UP: key = Jevaing::Key::Up; return true;
            case VK_DOWN: key = Jevaing::Key::Down; return true;
            case VK_LEFT: key = Jevaing::Key::Left; return true;
            case VK_RIGHT: key = Jevaing::Key::Right; return true;
            case VK_SPACE: key = Jevaing::Key::Space; return true;
            case VK_RETURN: key = Jevaing::Key::Enter; return true;
            case VK_ESCAPE: key = Jevaing::Key::Escape; return true;
            default: return false;
        }
    }
}

namespace Jevaing::Platform
{
    WindowsWindow::WindowsWindow()
    {
        m_instance = GetModuleHandleW(nullptr);
    }

    WindowsWindow::~WindowsWindow()
    {
        if (m_window)
        {
            DestroyWindow(m_window);
            m_window = nullptr;
        }

        if (m_classRegistered && m_instance)
        {
            UnregisterClassW(m_className, m_instance);
            m_classRegistered = false;
        }

        if (m_icon)
        {
            DestroyIcon(m_icon);
            m_icon = nullptr;
        }
    }

    bool WindowsWindow::Initialize(const Internal::WindowConfig& config)
    {
        if (!m_instance || config.Width <= 0 || config.Height <= 0)
        {
            return false;
        }

        const std::wstring title = Utf8ToWide(config.Title);

        if (!config.Title.empty() && title.empty())
        {
            return false;
        }

        if (!config.IconPath.empty())
        {
            const std::wstring iconPath = Utf8ToWide(config.IconPath);
            if (!iconPath.empty())
                m_icon = static_cast<HICON>(LoadImageW(nullptr, iconPath.c_str(), IMAGE_ICON,
                    0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE));
        }

        WNDCLASSW windowClass = {};
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = WindowProc;
        windowClass.hInstance = m_instance;
        windowClass.lpszClassName = m_className;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        windowClass.hIcon = m_icon;

        if (!RegisterClassW(&windowClass))
        {
            if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            {
                return false;
            }
        }
        else
        {
            m_classRegistered = true;
        }

        // Borderless fullscreen covering the primary monitor; otherwise a
        // normal window, resizable only when the project allows it.
        const DWORD windowStyle = config.Fullscreen
            ? (WS_POPUP | WS_VISIBLE)
            : (config.Resizable ? WS_OVERLAPPEDWINDOW
                                 : (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX)));

        int windowWidth = config.Width;
        int windowHeight = config.Height;
        int windowX = CW_USEDEFAULT;
        int windowY = CW_USEDEFAULT;

        if (config.Fullscreen)
        {
            windowWidth = GetSystemMetrics(SM_CXSCREEN);
            windowHeight = GetSystemMetrics(SM_CYSCREEN);
            windowX = 0;
            windowY = 0;
        }
        else
        {
            RECT windowRect = { 0, 0, config.Width, config.Height };
            if (!AdjustWindowRect(&windowRect, windowStyle, FALSE))
            {
                return false;
            }
            windowWidth = windowRect.right - windowRect.left;
            windowHeight = windowRect.bottom - windowRect.top;
        }

        const wchar_t* windowTitle = title.empty() ? L"Jevaing" : title.c_str();

        m_window = CreateWindowExW(
            0,
            m_className,
            windowTitle,
            windowStyle,
            windowX,
            windowY,
            windowWidth,
            windowHeight,
            nullptr,
            nullptr,
            m_instance,
            nullptr
        );

        if (m_window && m_icon)
        {
            SendMessageW(m_window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(m_icon));
            SendMessageW(m_window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(m_icon));
        }

        return m_window != nullptr;
    }

    void WindowsWindow::Show()
    {
        ShowWindow(m_window, SW_SHOW);
        UpdateWindow(m_window);
    }

    bool WindowsWindow::ProcessEvents()
    {
        MSG message = {};

        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            if (message.message == WM_QUIT)
            {
                m_window = nullptr;
                return false;
            }

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        return true;
    }

    void* WindowsWindow::GetNativeHandle() const
    {
        return static_cast<void*>(m_window);
    }

    int WindowsWindow::GetWidth() const
    {
        if (!m_window)
        {
            return 0;
        }

        RECT clientRect = {};
        return GetClientRect(m_window, &clientRect)
            ? clientRect.right - clientRect.left
            : 0;
    }

    int WindowsWindow::GetHeight() const
    {
        if (!m_window)
        {
            return 0;
        }

        RECT clientRect = {};
        return GetClientRect(m_window, &clientRect)
            ? clientRect.bottom - clientRect.top
            : 0;
    }

    LRESULT CALLBACK WindowsWindow::WindowProc(
        HWND hwnd,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    )
    {
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            {
                Jevaing::Key key;

                if (TryMapKey(wParam, lParam, key))
                {
                    Internal::InputState::SetKeyState(key, true);
                }

                if (wParam == VK_ESCAPE && Internal::InputState::GetQuitOnEscape())
                {
                    DestroyWindow(hwnd);
                    return 0;
                }

                break;
            }

            case WM_KEYUP:
            case WM_SYSKEYUP:
            {
                Jevaing::Key key;

                if (TryMapKey(wParam, lParam, key))
                {
                    Internal::InputState::SetKeyState(key, false);
                }

                break;
            }

            case WM_MOUSEMOVE:
            {
                Internal::InputState::SetMousePosition(
                    static_cast<float>(GET_X_LPARAM(lParam)),
                    static_cast<float>(GET_Y_LPARAM(lParam))
                );
                break;
            }

            case WM_LBUTTONDOWN:
                SetCapture(hwnd);
                Internal::InputState::SetMouseButtonState(MouseButton::Left, true);
                break;

            case WM_LBUTTONUP:
                Internal::InputState::SetMouseButtonState(MouseButton::Left, false);
                ReleaseCapture();
                break;

            case WM_RBUTTONDOWN:
                SetCapture(hwnd);
                Internal::InputState::SetMouseButtonState(MouseButton::Right, true);
                break;

            case WM_RBUTTONUP:
                Internal::InputState::SetMouseButtonState(MouseButton::Right, false);
                ReleaseCapture();
                break;

            case WM_MBUTTONDOWN:
                SetCapture(hwnd);
                Internal::InputState::SetMouseButtonState(MouseButton::Middle, true);
                break;

            case WM_MBUTTONUP:
                Internal::InputState::SetMouseButtonState(MouseButton::Middle, false);
                ReleaseCapture();
                break;

            case WM_MOUSEWHEEL:
                Internal::InputState::AddMouseWheelDelta(
                    static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
                    static_cast<float>(WHEEL_DELTA)
                );
                break;

            case WM_KILLFOCUS:
            {
                Internal::InputState::Reset();
                return 0;
            }

            case WM_CLOSE:
            {
                DestroyWindow(hwnd);
                return 0;
            }

            case WM_DESTROY:
            {
                PostQuitMessage(0);
                return 0;
            }
        }

        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

#endif
