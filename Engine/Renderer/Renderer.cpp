#include "Renderer.h"

#include <algorithm>
#include <cctype>
#include <string>

#include "../Core/Logger.h"
#include "../Core/Window.h"

#ifdef _WIN32
#include "DirectX/D3D11Renderer.h"
#endif

namespace Jevaing
{
    namespace
    {
        const char* Glyph5x7(char character)
        {
            switch (static_cast<char>(std::toupper(static_cast<unsigned char>(character))))
            {
                case 'A': return "01110100011000111111100011000110001";
                case 'B': return "11110100011000111110100011000111110";
                case 'C': return "01111100001000010000100001000001111";
                case 'D': return "11110100011000110001100011000111110";
                case 'E': return "11111100001000011110100001000011111";
                case 'F': return "11111100001000011110100001000010000";
                case 'G': return "01111100001000010111100011000101111";
                case 'H': return "10001100011000111111100011000110001";
                case 'I': return "11111001000010000100001000010011111";
                case 'J': return "00111000100001000010100101001001100";
                case 'K': return "10001100101010011000101001001010001";
                case 'L': return "10000100001000010000100001000011111";
                case 'M': return "10001110111010110101100011000110001";
                case 'N': return "10001110011010110011100011000110001";
                case 'O': return "01110100011000110001100011000101110";
                case 'P': return "11110100011000111110100001000010000";
                case 'Q': return "01110100011000110001101011001001101";
                case 'R': return "11110100011000111110101001001010001";
                case 'S': return "01111100001000001110000010000111110";
                case 'T': return "11111001000010000100001000010000100";
                case 'U': return "10001100011000110001100011000101110";
                case 'V': return "10001100011000110001100010101000100";
                case 'W': return "10001100011000110101101011010101010";
                case 'X': return "10001100010101000100010101000110001";
                case 'Y': return "10001100010101000100001000010000100";
                case 'Z': return "11111000010001000100010001000011111";
                case '0': return "01110100011001110101110011000101110";
                case '1': return "00100011000010000100001000010001110";
                case '2': return "01110100010000100010001000100011111";
                case '3': return "11110000010000101110000010000111110";
                case '4': return "00010001100101010010111110001000010";
                case '5': return "11111100001000011110000010000111110";
                case '6': return "01110100001000011110100011000101110";
                case '7': return "11111000010001000100010000100001000";
                case '8': return "01110100011000101110100011000101110";
                case '9': return "01110100011000101111000010000101110";
                case '-': return "00000000000000011111000000000000000";
                case '.': return "00000000000000000000000000011000110";
                case ':': return "00000011000110000000011000110000000";
                default: return "00000000000000000000000000000000000";
            }
        }
    }

    void Graphics2D::DrawText2D(const std::string& text, const Vec2& center,
        float height, const Color& color)
    {
        if (text.empty() || height <= 0.0f) return;
        const float pixel = height / 7.0f;
        const float advance = pixel * 6.0f;
        const float totalWidth = advance * static_cast<float>(text.size()) - pixel;
        const float startX = center.X - totalWidth * 0.5f + pixel * 0.5f;
        const float top = center.Y + height * 0.5f - pixel * 0.5f;
        for (size_t characterIndex = 0; characterIndex < text.size(); ++characterIndex)
        {
            const char* glyph = Glyph5x7(text[characterIndex]);
            for (int row = 0; row < 7; ++row)
            {
                for (int column = 0; column < 5; ++column)
                {
                    if (glyph[row * 5 + column] != '1') continue;
                    DrawQuad({ startX + advance * static_cast<float>(characterIndex) +
                        pixel * static_cast<float>(column),
                        top - pixel * static_cast<float>(row) },
                        { pixel * 0.86f, pixel * 0.86f }, color);
                }
            }
        }
    }
}

namespace Jevaing::Internal
{
    namespace
    {
        class NullRenderer final : public Renderer
        {
        public:
            bool Initialize(Window&) override
            {
                return true;
            }

            bool Resize(int, int) override
            {
                return true;
            }

            void BeginFrame() override
            {
            }

            void EndFrame() override
            {
            }

            void Clear(const Color&) override
            {
            }

            void DrawTriangle(
                const Vec2&,
                const Vec2&,
                const Vec2&,
                const Color&
            ) override
            {
            }

            void DrawQuad(
                const Vec2&,
                const Vec2&,
                const Color&
            ) override
            {
            }

            void DrawSprite(
                const std::shared_ptr<const Texture2D>&,
                const Vec2&,
                const Vec2&,
                const Color&
            ) override
            {
            }

            void SetCamera(const PerspectiveCamera&) override
            {
            }

            void DrawSkybox(const Skybox&) override
            {
            }

            void DrawCube(
                const Transform&,
                const Color&
            ) override
            {
            }

            void DrawMesh(
                const Mesh&,
                const Transform&,
                const Material&
            ) override
            {
            }

            void SetDirectionalLight(const DirectionalLight&) override
            {
            }

            const char* GetName() const override
            {
                return "Null Renderer";
            }

            RendererBackend GetBackend() const override
            {
                return RendererBackend::None;
            }
        };
    }

    const char* RendererBackendToString(RendererBackend backend)
    {
        switch (backend)
        {
            case RendererBackend::None: return "None";
            case RendererBackend::DirectX: return "DirectX";
            case RendererBackend::Vulkan: return "Vulkan";
            case RendererBackend::Metal: return "Metal";
        }

        return "Unknown";
    }

    bool RendererBackendFromString(const std::string& name, RendererBackend& backend)
    {
        std::string normalized = name;
        std::transform(
            normalized.begin(),
            normalized.end(),
            normalized.begin(),
            [](unsigned char character)
            {
                return static_cast<char>(std::tolower(character));
            }
        );

        if (normalized == "none" || normalized == "null")
        {
            backend = RendererBackend::None;
            return true;
        }

        if (normalized == "directx" || normalized == "dx11" || normalized == "d3d11")
        {
            backend = RendererBackend::DirectX;
            return true;
        }

        if (normalized == "vulkan")
        {
            backend = RendererBackend::Vulkan;
            return true;
        }

        if (normalized == "metal")
        {
            backend = RendererBackend::Metal;
            return true;
        }

        return false;
    }

    RendererBackend Renderer::GetDefaultBackend()
    {
#ifdef _WIN32
        return RendererBackend::DirectX;
#else
        return RendererBackend::None;
#endif
    }

    bool Renderer::IsBackendAvailable(RendererBackend backend)
    {
        switch (backend)
        {
            case RendererBackend::None:
                return true;

            case RendererBackend::DirectX:
#ifdef _WIN32
                return true;
#else
                return false;
#endif

            case RendererBackend::Vulkan:
            case RendererBackend::Metal:
                return false;
        }

        return false;
    }

    std::unique_ptr<Renderer> Renderer::Create(
        const RendererConfig& config,
        Window& window
    )
    {
        std::unique_ptr<Renderer> renderer;

        switch (config.Backend)
        {
            case RendererBackend::None:
                renderer = std::make_unique<NullRenderer>();
                break;

            case RendererBackend::DirectX:
#ifdef _WIN32
                renderer = std::make_unique<D3D11Renderer>(config);
                break;
#else
                Logger::Error("DirectX renderer is only available on Windows.");
                return nullptr;
#endif

            case RendererBackend::Vulkan:
            case RendererBackend::Metal:
                Logger::Error(
                    std::string("Renderer backend is not implemented yet: ") +
                    RendererBackendToString(config.Backend)
                );
                return nullptr;
        }

        if (!renderer->Initialize(window))
        {
            Logger::Error(
                std::string("Failed to initialize renderer: ") +
                RendererBackendToString(config.Backend)
            );
            return nullptr;
        }

        return renderer;
    }
}
