#pragma once

#include <memory>
#include <string>

#include "Assets.h"
#include "Types.h"

namespace Jevaing
{
    // Width in -1..1 units of a DrawText2D string of the given height, so text
    // can be left/right aligned: center.X = left + MeasureText2D(text, h) / 2.
    // font must match whatever DrawText2D call it measures for (nullptr for
    // the built-in bitmap font, or the same Font otherwise).
    float MeasureText2D(const std::string& text, float height, const Font* font = nullptr);

    class Graphics2D
    {
    public:
        virtual ~Graphics2D() = default;

        virtual void Clear(const Color& color) = 0;

        virtual void DrawTriangle(
            const Vec2& a,
            const Vec2& b,
            const Vec2& c,
            const Color& color
        ) = 0;

        virtual void DrawQuad(
            const Vec2& center,
            const Vec2& size,
            const Color& color
        ) = 0;

        virtual void DrawSprite(
            const std::shared_ptr<const Texture2D>& texture,
            const Vec2& center,
            const Vec2& size,
            const Color& tint
        ) = 0;

        // font is optional: nullptr (the default) draws with the built-in
        // 5x7 bitmap font, exactly as before. Passing a Font loaded with
        // Assets::LoadFont draws real TrueType glyphs instead.
        virtual void DrawText2D(
            const std::string& text,
            const Vec2& center,
            float height,
            const Color& color,
            const Font* font = nullptr
        );

        // Textured quad from four corners in -1..1 space, ordered top-left,
        // top-right, bottom-right, bottom-left. Used for rotated/flipped
        // sprites. The default falls back to an axis-aligned DrawSprite.
        virtual void DrawSpriteQuad(
            const std::shared_ptr<const Texture2D>& texture,
            const Vec2 (&corners)[4],
            const Color& tint,
            bool flipX = false,
            bool flipY = false
        );

        // Like DrawSpriteQuad, but samples an arbitrary sub-rectangle
        // (uvMin..uvMax, 0..1) of the texture instead of the whole thing;
        // used to draw one glyph out of a shared font atlas texture. The
        // default ignores uvMin/uvMax and falls back to the full texture.
        virtual void DrawSpriteQuadUV(
            const std::shared_ptr<const Texture2D>& texture,
            const Vec2 (&corners)[4],
            const Vec2& uvMin,
            const Vec2& uvMax,
            const Color& tint
        );
    };
}
