#pragma once

#include "../../Core/Window.h"

namespace Jevaing::Platform
{
    class HeadlessWindow final : public Internal::Window
    {
    public:
        void Show() override;
        bool ProcessEvents() override;
        void* GetNativeHandle() const override;
        int GetWidth() const override;
        int GetHeight() const override;

    protected:
        bool Initialize(const Internal::WindowConfig& config) override;

    private:
        int m_width = 1;
        int m_height = 1;
    };
}
