#include "HeadlessWindow.h"

#include <algorithm>

namespace Jevaing::Platform
{
    bool HeadlessWindow::Initialize(const Internal::WindowConfig& config)
    {
        m_width = std::max(1, config.Width);
        m_height = std::max(1, config.Height);
        return true;
    }

    void HeadlessWindow::Show()
    {
    }

    bool HeadlessWindow::ProcessEvents()
    {
        return true;
    }

    void* HeadlessWindow::GetNativeHandle() const
    {
        return nullptr;
    }

    int HeadlessWindow::GetWidth() const
    {
        return m_width;
    }

    int HeadlessWindow::GetHeight() const
    {
        return m_height;
    }
}
