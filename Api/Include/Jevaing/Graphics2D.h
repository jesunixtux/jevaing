#pragma once

#include <memory>
#include <string>

#include "Assets.h"
#include "Types.h"

namespace Jevaing
{
    // Width in -1..1 units of a DrawText2D string of the given height, so text
    // can be left/right aligned: center.X = left + MeasureText2D(text, h) / 2.
    float MeasureText2D(const std::string& text, float height);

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

        virtual void DrawText2D(
            const std::string& text,
            const Vec2& center,
            float height,
            const Color& color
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
    };
}
