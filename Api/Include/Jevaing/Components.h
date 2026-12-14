#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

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
        // Mirror the image (SpriteRenderer.flipX / flipY).
        bool FlipX = false;
        bool FlipY = false;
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
        // Optional .ttf/.otf under Assets; empty keeps the built-in 5x7
        // bitmap font (the historical default, unchanged).
        std::string FontPath;
        std::shared_ptr<const Font> FontAsset;
    };

    struct UIButtonComponent
    {
        bool Interactable = true;
        Color NormalColor = { 0.22f, 0.45f, 0.75f, 1.0f };
        Color HighlightedColor = { 0.30f, 0.58f, 0.92f, 1.0f };
        Color PressedColor = { 0.15f, 0.32f, 0.56f, 1.0f };
        // Runtime state, not serialized. Updated by Scene::Update from the mouse.
        bool Hovered = false;
        bool Pressed = false;
    };

    // Orthographic 2D camera. When a scene has one, SpriteRenderer2D positions
    // and sizes are in world units: the camera shows OrthographicSize units from
    // its centre to the top edge (Unity's Camera.orthographicSize).
    struct Camera2DComponent
    {
        float OrthographicSize = 5.0f;
        Color Background = { 0.19f, 0.30f, 0.47f, 1.0f };
        bool ClearBackground = true;
        bool Primary = true;
    };

    // Directional light. Its direction is the entity's forward (+Z) vector.
    struct LightComponent
    {
        ::Jevaing::Color Color = { 1.0f, 0.96f, 0.88f, 1.0f };
        float Intensity = 1.0f;
    };

    // Plays an audio clip (.wav or .ogg under Assets). Volume is 0..1.
    struct AudioSourceComponent
    {
        std::string ClipPath;
        float Volume = 1.0f;
        bool Loop = false;
        bool PlayOnAwake = true;
        // Runtime state: handle returned by Audio::Play (0 when not playing)
        // and whether PlayOnAwake has been processed.
        std::uint32_t Handle = 0;
        bool Started = false;
    };

    // Flip-book animation for SpriteRenderer2D. Each frame is an image file.
    struct SpriteAnimatorComponent
    {
        std::vector<std::string> FramePaths;
        std::vector<std::shared_ptr<const Texture2D>> Frames;
        float FramesPerSecond = 8.0f;
        bool Loop = true;
        bool Playing = true;
        // Runtime state.
        float Time = 0.0f;
        int CurrentFrame = 0;
    };
}
