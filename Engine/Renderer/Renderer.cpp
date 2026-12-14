#include "Renderer.h"

#include <Jevaing/Runtime.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "../Core/Logger.h"
#include "../Core/Window.h"

#ifdef _WIN32
#include "DirectX/D3D11Renderer.h"
#endif

namespace Jevaing
{
    namespace
    {
        // Decodes UTF-8 into Unicode codepoints. Invalid/incomplete sequences
        // become U+FFFD so layout never desyncs from garbled bytes.
        std::vector<char32_t> DecodeUtf8(const std::string& text)
        {
            std::vector<char32_t> codepoints;
            codepoints.reserve(text.size());
            std::size_t i = 0;
            while (i < text.size())
            {
                const unsigned char lead = static_cast<unsigned char>(text[i]);
                int extraBytes = 0;
                char32_t codepoint = 0;
                if ((lead & 0x80) == 0x00) { codepoint = lead; extraBytes = 0; }
                else if ((lead & 0xE0) == 0xC0) { codepoint = lead & 0x1F; extraBytes = 1; }
                else if ((lead & 0xF0) == 0xE0) { codepoint = lead & 0x0F; extraBytes = 2; }
                else if ((lead & 0xF8) == 0xF0) { codepoint = lead & 0x07; extraBytes = 3; }
                else { codepoints.push_back(0xFFFD); ++i; continue; }

                const bool haveEnoughBytes = i + static_cast<std::size_t>(extraBytes) < text.size();
                if (extraBytes > 0 && !haveEnoughBytes) { codepoints.push_back(0xFFFD); ++i; continue; }
                bool valid = true;

                ++i;
                for (int b = 0; b < extraBytes && valid; ++b)
                {
                    const unsigned char cont = static_cast<unsigned char>(text[i]);
                    if ((cont & 0xC0) != 0x80) { valid = false; break; }
                    codepoint = (codepoint << 6) | (cont & 0x3F);
                    ++i;
                }
                codepoints.push_back(valid ? codepoint : 0xFFFD);
            }
            return codepoints;
        }

        // Unicode codepoints for the Spanish letters/punctuation this font
        // supports, spelled as explicit hex values (not character literals)
        // so the result never depends on the source file's encoding.
        constexpr char32_t kLowerAAcute = 0x00E1, kUpperAAcute = 0x00C1;
        constexpr char32_t kLowerEAcute = 0x00E9, kUpperEAcute = 0x00C9;
        constexpr char32_t kLowerIAcute = 0x00ED, kUpperIAcute = 0x00CD;
        constexpr char32_t kLowerOAcute = 0x00F3, kUpperOAcute = 0x00D3;
        constexpr char32_t kLowerUAcute = 0x00FA, kUpperUAcute = 0x00DA;
        constexpr char32_t kLowerUDiaeresis = 0x00FC, kUpperUDiaeresis = 0x00DC;
        constexpr char32_t kLowerNTilde = 0x00F1, kUpperNTilde = 0x00D1;
        constexpr char32_t kInvertedQuestion = 0x00BF;
        constexpr char32_t kInvertedExclamation = 0x00A1;

        // Maps accented lowercase Latin-1 letters (and plain ASCII) to the
        // single glyph this font keeps per letter (it has no separate
        // lowercase shapes, matching the rest of the alphabet).
        char32_t NormalizeGlyphCodepoint(char32_t codepoint)
        {
            if (codepoint >= U'a' && codepoint <= U'z') return codepoint - 32;
            if (codepoint == kLowerAAcute) return kUpperAAcute;
            if (codepoint == kLowerEAcute) return kUpperEAcute;
            if (codepoint == kLowerIAcute) return kUpperIAcute;
            if (codepoint == kLowerOAcute) return kUpperOAcute;
            if (codepoint == kLowerUAcute) return kUpperUAcute;
            if (codepoint == kLowerUDiaeresis) return kUpperUDiaeresis;
            if (codepoint == kLowerNTilde) return kUpperNTilde;
            return codepoint;
        }

        const char* Glyph5x7(char32_t codepointRaw)
        {
            const char32_t codepoint = NormalizeGlyphCodepoint(codepointRaw);
            // Spanish accented letters and inverted punctuation. The font has
            // no room to overlay a diacritic on the existing 7-row ASCII
            // shapes, so these are standalone glyphs: row 0 carries the
            // accent (acute tick / dieresis dots / tilde bar) and the
            // remaining 6 rows draw a simplified letter body.
            if (codepoint == kUpperAAcute) return "00100" "01110" "10001" "11111" "10001" "10001" "10001";
            if (codepoint == kUpperEAcute) return "00100" "11111" "10000" "11110" "10000" "10000" "11111";
            if (codepoint == kUpperIAcute) return "00100" "01110" "00100" "00100" "00100" "00100" "01110";
            if (codepoint == kUpperOAcute) return "00100" "01110" "10001" "10001" "10001" "10001" "01110";
            if (codepoint == kUpperUAcute) return "00100" "10001" "10001" "10001" "10001" "10001" "01110";
            if (codepoint == kUpperUDiaeresis) return "01010" "10001" "10001" "10001" "10001" "10001" "01110";
            if (codepoint == kUpperNTilde) return "01110" "10001" "11001" "10101" "10011" "10001" "10001";
            if (codepoint == kInvertedQuestion) return "00100" "00000" "00100" "01000" "10001" "10001" "01110";
            if (codepoint == kInvertedExclamation) return "00100" "00000" "00100" "00100" "00100" "00100" "00100";
            switch (static_cast<char>(codepoint <= 0x7F ? codepoint : '?'))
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
                case '!': return "00100" "00100" "00100" "00100" "00100" "00000" "00100";
                case '?': return "01110" "10001" "00001" "00010" "00100" "00000" "00100";
                case '/': return "00001" "00001" "00010" "00100" "01000" "10000" "10000";
                case '+': return "00000" "00100" "00100" "11111" "00100" "00100" "00000";
                case ',': return "00000" "00000" "00000" "00000" "01100" "00100" "01000";
                case '(': return "00010" "00100" "01000" "01000" "01000" "00100" "00010";
                case ')': return "01000" "00100" "00010" "00010" "00010" "00100" "01000";
                case '\'': return "00100" "00100" "01000" "00000" "00000" "00000" "00000";
                case '"': return "01010" "01010" "00000" "00000" "00000" "00000" "00000";
                case '=': return "00000" "00000" "11111" "00000" "11111" "00000" "00000";
                case '%': return "11001" "11010" "00010" "00100" "01000" "01011" "10011";
                case '<': return "00010" "00100" "01000" "10000" "01000" "00100" "00010";
                case '>': return "01000" "00100" "00010" "00001" "00010" "00100" "01000";
                case '_': return "00000" "00000" "00000" "00000" "00000" "00000" "11111";
                case '*': return "00000" "00100" "10101" "01110" "10101" "00100" "00000";
                case '#': return "01010" "01010" "11111" "01010" "11111" "01010" "01010";
                case ';': return "00000" "01100" "01100" "00000" "01100" "00100" "01000";
                case '[': return "01110" "01000" "01000" "01000" "01000" "01000" "01110";
                case ']': return "01110" "00010" "00010" "00010" "00010" "00010" "01110";
                default: return "00000000000000000000000000000000000";
            }
        }
    }

    float MeasureText2D(const std::string& text, float height, const Font* font)
    {
        if (text.empty() || height <= 0.0f) return 0.0f;
        const std::vector<char32_t> codepoints = DecodeUtf8(text);
        if (codepoints.empty()) return 0.0f;

        if (font && !font->Empty())
        {
            const float scale = height / font->PixelHeight;
            const float aspect = (std::max)(0.1f, Screen::AspectRatio());
            float totalAdvance = 0.0f;
            for (const char32_t codepoint : codepoints)
            {
                const auto glyphIt = font->Glyphs.find(codepoint);
                totalAdvance += (glyphIt != font->Glyphs.end() ? glyphIt->second.AdvanceX : 0.0f) * scale;
            }
            return totalAdvance / aspect;
        }

        const float pixelX = height / 7.0f / (std::max)(0.1f, Screen::AspectRatio());
        return pixelX * 6.0f * static_cast<float>(codepoints.size()) - pixelX;
    }

    void Graphics2D::DrawSpriteQuad(const std::shared_ptr<const Texture2D>& texture,
        const Vec2 (&corners)[4], const Color& tint, bool, bool)
    {
        Vec2 minimum = corners[0];
        Vec2 maximum = corners[0];
        for (const Vec2& corner : corners)
        {
            minimum = { (std::min)(minimum.X, corner.X), (std::min)(minimum.Y, corner.Y) };
            maximum = { (std::max)(maximum.X, corner.X), (std::max)(maximum.Y, corner.Y) };
        }
        DrawSprite(texture, (minimum + maximum) * 0.5f, maximum - minimum, tint);
    }

    void Graphics2D::DrawSpriteQuadUV(const std::shared_ptr<const Texture2D>& texture,
        const Vec2 (&corners)[4], const Vec2&, const Vec2&, const Color& tint)
    {
        // Backends that don't override this (e.g. the null renderer) just
        // ignore the sub-rect and draw the whole texture; they don't
        // produce real pixels either way.
        DrawSpriteQuad(texture, corners, tint);
    }

    void Graphics2D::DrawText2D(const std::string& text, const Vec2& center,
        float height, const Color& color, const Font* font)
    {
        if (text.empty() || height <= 0.0f) return;
        const std::vector<char32_t> codepoints = DecodeUtf8(text);
        if (codepoints.empty()) return;

        if (font && !font->Empty())
        {
            const float scale = height / font->PixelHeight;
            const float aspect = (std::max)(0.1f, Screen::AspectRatio());

            float totalAdvance = 0.0f;
            for (const char32_t codepoint : codepoints)
            {
                const auto glyphIt = font->Glyphs.find(codepoint);
                totalAdvance += (glyphIt != font->Glyphs.end() ? glyphIt->second.AdvanceX : 0.0f) * scale;
            }

            // Baseline placed so the font's typical ascent/descent band is
            // vertically centred on `center`, matching how the built-in
            // bitmap font centres its fixed 7-pixel glyph height.
            const float ascent = font->Ascent * scale;
            const float descent = font->Descent * scale;
            const float baselineY = center.Y - (ascent + descent) * 0.5f;

            float penX = center.X - (totalAdvance / aspect) * 0.5f;
            for (const char32_t codepoint : codepoints)
            {
                const auto glyphIt = font->Glyphs.find(codepoint);
                if (glyphIt == font->Glyphs.end()) continue;
                const FontGlyph& glyph = glyphIt->second;

                if (glyph.Width > 0.0f && glyph.Height > 0.0f)
                {
                    const float quadWidth = (glyph.Width * scale) / aspect;
                    const float quadHeight = glyph.Height * scale;
                    const float left = penX + (glyph.OffsetX * scale) / aspect;
                    const float top = baselineY + glyph.OffsetY * scale;
                    const Vec2 corners[4] = {
                        { left, top },
                        { left + quadWidth, top },
                        { left + quadWidth, top - quadHeight },
                        { left, top - quadHeight }
                    };
                    DrawSpriteQuadUV(font->Atlas, corners,
                        { glyph.U0, glyph.V0 }, { glyph.U1, glyph.V1 }, color);
                }

                penX += (glyph.AdvanceX * scale) / aspect;
            }
            return;
        }

        const float pixel = height / 7.0f;
        // -1..1 is stretched to the window, so divide X by the aspect ratio to
        // keep the 5x7 glyph pixels square.
        const float pixelX = pixel / (std::max)(0.1f, Screen::AspectRatio());
        const float advance = pixelX * 6.0f;
        const float totalWidth = advance * static_cast<float>(codepoints.size()) - pixelX;
        const float startX = center.X - totalWidth * 0.5f + pixelX * 0.5f;
        const float top = center.Y + height * 0.5f - pixel * 0.5f;
        for (size_t characterIndex = 0; characterIndex < codepoints.size(); ++characterIndex)
        {
            const char* glyph = Glyph5x7(codepoints[characterIndex]);
            for (int row = 0; row < 7; ++row)
            {
                for (int column = 0; column < 5; ++column)
                {
                    if (glyph[row * 5 + column] != '1') continue;
                    DrawQuad({ startX + advance * static_cast<float>(characterIndex) +
                        pixelX * static_cast<float>(column),
                        top - pixel * static_cast<float>(row) },
                        { pixelX * 0.86f, pixel * 0.86f }, color);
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
