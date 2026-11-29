#pragma once

#include <memory>
#include <string>

#include "Assets.h"
#include "Physics.h"
#include "Types.h"

namespace Jevaing
{
    struct TransformComponent
    {
        Transform LocalTransform;
    };

    struct CameraComponent
    {
        PerspectiveCamera Camera;
        bool Primary = false;
    };

    struct MeshRendererComponent
    {
        std::string ModelPath;
        std::shared_ptr<const Model> ModelAsset;
        Material MaterialOverride;
        bool HasMaterialOverride = false;
    };

    struct SpriteRenderer2DComponent
    {
        std::string TexturePath;
        std::shared_ptr<const Texture2D> Texture;
        Vec2 Size = { 0.25f, 0.25f };
        Color Tint = { 1.0f, 1.0f, 1.0f, 1.0f };
        int Layer = 0;
    };

    enum class CanvasRenderMode
    {
        ScreenSpaceOverlay,
        ScreenSpaceCamera,
        WorldSpace
    };

    struct CanvasComponent
    {
        CanvasRenderMode RenderMode = CanvasRenderMode::ScreenSpaceOverlay;
        Vec2 ReferenceResolution = { 1920.0f, 1080.0f };
        float MatchWidthOrHeight = 0.5f;
        bool PixelPerfect = false;
        int SortingOrder = 1000;
    };

    struct RectTransformComponent
    {
        Vec2 AnchorMin = { 0.5f, 0.5f };
        Vec2 AnchorMax = { 0.5f, 0.5f };
        Vec2 Pivot = { 0.5f, 0.5f };
        Vec2 AnchoredPosition = {};
        Vec2 SizeDelta = { 160.0f, 30.0f };
    };

    struct UIImageComponent
    {
        std::string TexturePath;
        std::shared_ptr<const Texture2D> Texture;
        Color Color = { 1.0f, 1.0f, 1.0f, 1.0f };
        bool PreserveAspect = false;
        bool RaycastTarget = true;
    };

    struct UITextComponent
    {
        std::string Text = "Text";
        Color Color = { 1.0f, 1.0f, 1.0f, 1.0f };
        float FontSize = 24.0f;
        bool RaycastTarget = false;
    };

    struct UIButtonComponent
    {
        bool Interactable = true;
        Color NormalColor = { 0.22f, 0.45f, 0.75f, 1.0f };
        Color HighlightedColor = { 0.30f, 0.58f, 0.92f, 1.0f };
        Color PressedColor = { 0.15f, 0.32f, 0.56f, 1.0f };
    };
}
