#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#include "Types.h"

// Unity-style math helpers (Mathf) and random numbers (Random).
namespace Jevaing
{
    namespace Mathf
    {
        inline constexpr float PI = 3.14159265358979323846f;
        inline constexpr float Deg2Rad = PI / 180.0f;
        inline constexpr float Rad2Deg = 180.0f / PI;
        inline constexpr float Epsilon = 1.401298e-45f;
        inline constexpr float Infinity = std::numeric_limits<float>::infinity();

        inline float Abs(float value) { return std::fabs(value); }
        inline float Min(float a, float b) { return a < b ? a : b; }
        inline float Max(float a, float b) { return a > b ? a : b; }
        inline int Min(int a, int b) { return a < b ? a : b; }
        inline int Max(int a, int b) { return a > b ? a : b; }
        inline float Sign(float value) { return value >= 0.0f ? 1.0f : -1.0f; }
        inline float Sqrt(float value) { return std::sqrt(value); }
        inline float Pow(float value, float power) { return std::pow(value, power); }
        inline float Sin(float radians) { return std::sin(radians); }
        inline float Cos(float radians) { return std::cos(radians); }
        inline float Tan(float radians) { return std::tan(radians); }
        inline float Atan2(float y, float x) { return std::atan2(y, x); }
        inline float Floor(float value) { return std::floor(value); }
        inline float Ceil(float value) { return std::ceil(value); }
        inline float Round(float value) { return std::round(value); }
        inline int FloorToInt(float value) { return static_cast<int>(std::floor(value)); }
        inline int CeilToInt(float value) { return static_cast<int>(std::ceil(value)); }
        inline int RoundToInt(float value) { return static_cast<int>(std::round(value)); }

        inline float Clamp(float value, float min, float max) { return value < min ? min : (value > max ? max : value); }
        inline int Clamp(int value, int min, int max) { return value < min ? min : (value > max ? max : value); }
        inline float Clamp01(float value) { return Clamp(value, 0.0f, 1.0f); }

        inline float Lerp(float a, float b, float t) { return a + (b - a) * Clamp01(t); }
        inline float LerpUnclamped(float a, float b, float t) { return a + (b - a) * t; }
        inline float InverseLerp(float a, float b, float value)
        {
            return a != b ? Clamp01((value - a) / (b - a)) : 0.0f;
        }

        inline float MoveTowards(float current, float target, float maxDelta)
        {
            if (std::fabs(target - current) <= maxDelta) return target;
            return current + Sign(target - current) * maxDelta;
        }

        inline float SmoothStep(float from, float to, float t)
        {
            t = Clamp01(t);
            t = -2.0f * t * t * t + 3.0f * t * t;
            return to * t + from * (1.0f - t);
        }

        // Critically damped spring, same formula as Unity's Mathf.SmoothDamp.
        inline float SmoothDamp(float current, float target, float& currentVelocity,
            float smoothTime, float deltaTime, float maxSpeed = Infinity)
        {
            smoothTime = Max(0.0001f, smoothTime);
            const float omega = 2.0f / smoothTime;
            const float x = omega * deltaTime;
            const float exp = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
            float change = current - target;
            const float originalTarget = target;
            const float maxChange = maxSpeed * smoothTime;
            change = Clamp(change, -maxChange, maxChange);
            target = current - change;
            const float temp = (currentVelocity + omega * change) * deltaTime;
            currentVelocity = (currentVelocity - omega * temp) * exp;
            float output = target + (change + temp) * exp;
            if ((originalTarget - current > 0.0f) == (output > originalTarget))
            {
                output = originalTarget;
                currentVelocity = deltaTime > 0.0f ? (output - originalTarget) / deltaTime : 0.0f;
            }
            return output;
        }

        inline bool Approximately(float a, float b)
        {
            return std::fabs(b - a) < Max(0.000001f * Max(std::fabs(a), std::fabs(b)), 1.0e-6f);
        }

        inline float Repeat(float t, float length)
        {
            return Clamp(t - std::floor(t / length) * length, 0.0f, length);
        }

        inline float PingPong(float t, float length)
        {
            t = Repeat(t, length * 2.0f);
            return length - std::fabs(t - length);
        }

        // Shortest difference between two angles in degrees.
        inline float DeltaAngle(float current, float target)
        {
            float delta = Repeat(target - current, 360.0f);
            if (delta > 180.0f) delta -= 360.0f;
            return delta;
        }

        inline float LerpAngle(float a, float b, float t)
        {
            return a + DeltaAngle(a, b) * Clamp01(t);
        }

        inline Vec2 MoveTowards(const Vec2& current, const Vec2& target, float maxDistance)
        {
            const Vec2 delta = target - current;
            const float distance = Length(delta);
            if (distance <= maxDistance || distance == 0.0f) return target;
            return current + delta * (maxDistance / distance);
        }

        inline Vec3 MoveTowards(const Vec3& current, const Vec3& target, float maxDistance)
        {
            const Vec3 delta = target - current;
            const float distance = Length(delta);
            if (distance <= maxDistance || distance == 0.0f) return target;
            return current + delta * (maxDistance / distance);
        }

        inline Vec2 ClampMagnitude(const Vec2& value, float maxLength)
        {
            const float length = Length(value);
            return length > maxLength && length > 0.0f ? value * (maxLength / length) : value;
        }

        inline Vec3 ClampMagnitude(const Vec3& value, float maxLength)
        {
            const float length = Length(value);
            return length > maxLength && length > 0.0f ? value * (maxLength / length) : value;
        }
    }

    namespace Random
    {
        // Seeds the global generator (Random.InitState). The default seed is
        // taken from the clock at start-up.
        void InitState(std::uint32_t seed);
        // Uniform float in [0, 1] (Random.value).
        float Value();
        // Float in [min, max] inclusive.
        float Range(float min, float max);
        // Integer in [min, max) — max is exclusive, exactly like Unity.
        int Range(int min, int max);
        Vec2 InsideUnitCircle();
        Vec3 InsideUnitSphere();
        Vec3 OnUnitSphere();
        // Random colour from hue/saturation/value ranges (all 0..1).
        Color ColorHSV(float hueMin = 0.0f, float hueMax = 1.0f,
            float saturationMin = 0.0f, float saturationMax = 1.0f,
            float valueMin = 0.0f, float valueMax = 1.0f);
    }

    // HSV (0..1) to RGB colour.
    Color ColorFromHSV(float hue, float saturation, float value, float alpha = 1.0f);
}
