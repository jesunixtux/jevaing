#pragma once

#include <cmath>

namespace Jevaing
{
    inline constexpr float Pi = 3.14159265358979323846f;

    struct Vec2
    {
        float X = 0.0f;
        float Y = 0.0f;

        // Unity-style constants: Vec2::Up() == Vector2.up.
        static Vec2 Zero() { return { 0.0f, 0.0f }; }
        static Vec2 One() { return { 1.0f, 1.0f }; }
        static Vec2 Up() { return { 0.0f, 1.0f }; }
        static Vec2 Down() { return { 0.0f, -1.0f }; }
        static Vec2 Left() { return { -1.0f, 0.0f }; }
        static Vec2 Right() { return { 1.0f, 0.0f }; }
    };

    inline Vec2 operator+(const Vec2& left, const Vec2& right)
    {
        return { left.X + right.X, left.Y + right.Y };
    }

    inline Vec2 operator-(const Vec2& left, const Vec2& right)
    {
        return { left.X - right.X, left.Y - right.Y };
    }

    inline Vec2 operator*(const Vec2& value, float scale)
    {
        return { value.X * scale, value.Y * scale };
    }

    inline float Dot(const Vec2& left, const Vec2& right)
    {
        return left.X * right.X + left.Y * right.Y;
    }

    inline float Length(const Vec2& value)
    {
        return std::sqrt(Dot(value, value));
    }

    inline Vec2 Normalize(const Vec2& value)
    {
        const float length = Length(value);

        if (length <= 0.000001f)
        {
            return {};
        }

        return value * (1.0f / length);
    }

    inline Vec2 operator*(float scale, const Vec2& value) { return value * scale; }
    inline Vec2 operator/(const Vec2& value, float divisor) { return { value.X / divisor, value.Y / divisor }; }
    inline Vec2 operator-(const Vec2& value) { return { -value.X, -value.Y }; }
    inline Vec2& operator+=(Vec2& left, const Vec2& right) { left = left + right; return left; }
    inline Vec2& operator-=(Vec2& left, const Vec2& right) { left = left - right; return left; }
    inline Vec2& operator*=(Vec2& left, float scale) { left = left * scale; return left; }
    inline bool operator==(const Vec2& left, const Vec2& right) { return left.X == right.X && left.Y == right.Y; }
    inline bool operator!=(const Vec2& left, const Vec2& right) { return !(left == right); }
    inline float Distance(const Vec2& a, const Vec2& b) { return Length(a - b); }
    inline Vec2 Lerp(const Vec2& a, const Vec2& b, float t) { return a + (b - a) * t; }

    struct Vec3
    {
        float X = 0.0f;
        float Y = 0.0f;
        float Z = 0.0f;

        // Unity-style constants: Vec3::Up() == Vector3.up. Jevaing is left-handed
        // like Unity: +Z is forward, +Y is up, +X is right.
        static Vec3 Zero() { return { 0.0f, 0.0f, 0.0f }; }
        static Vec3 One() { return { 1.0f, 1.0f, 1.0f }; }
        static Vec3 Up() { return { 0.0f, 1.0f, 0.0f }; }
        static Vec3 Down() { return { 0.0f, -1.0f, 0.0f }; }
        static Vec3 Left() { return { -1.0f, 0.0f, 0.0f }; }
        static Vec3 Right() { return { 1.0f, 0.0f, 0.0f }; }
        static Vec3 Forward() { return { 0.0f, 0.0f, 1.0f }; }
        static Vec3 Back() { return { 0.0f, 0.0f, -1.0f }; }
    };

    struct Color
    {
        float R = 1.0f;
        float G = 1.0f;
        float B = 1.0f;
        float A = 1.0f;

        static Color White() { return { 1.0f, 1.0f, 1.0f, 1.0f }; }
        static Color Black() { return { 0.0f, 0.0f, 0.0f, 1.0f }; }
        static Color Red() { return { 1.0f, 0.0f, 0.0f, 1.0f }; }
        static Color Green() { return { 0.0f, 1.0f, 0.0f, 1.0f }; }
        static Color Blue() { return { 0.0f, 0.0f, 1.0f, 1.0f }; }
        static Color Yellow() { return { 1.0f, 0.92f, 0.016f, 1.0f }; }
        static Color Cyan() { return { 0.0f, 1.0f, 1.0f, 1.0f }; }
        static Color Magenta() { return { 1.0f, 0.0f, 1.0f, 1.0f }; }
        static Color Gray() { return { 0.5f, 0.5f, 0.5f, 1.0f }; }
        static Color Clear() { return { 0.0f, 0.0f, 0.0f, 0.0f }; }
    };

    inline Color Lerp(const Color& a, const Color& b, float t)
    {
        return { a.R + (b.R - a.R) * t, a.G + (b.G - a.G) * t,
            a.B + (b.B - a.B) * t, a.A + (b.A - a.A) * t };
    }

    inline Vec3 operator+(const Vec3& left, const Vec3& right)
    {
        return { left.X + right.X, left.Y + right.Y, left.Z + right.Z };
    }

    inline Vec3 operator-(const Vec3& left, const Vec3& right)
    {
        return { left.X - right.X, left.Y - right.Y, left.Z - right.Z };
    }

    inline Vec3 operator*(const Vec3& value, float scale)
    {
        return { value.X * scale, value.Y * scale, value.Z * scale };
    }

    inline float Dot(const Vec3& left, const Vec3& right)
    {
        return left.X * right.X + left.Y * right.Y + left.Z * right.Z;
    }

    inline Vec3 Cross(const Vec3& left, const Vec3& right)
    {
        return {
            left.Y * right.Z - left.Z * right.Y,
            left.Z * right.X - left.X * right.Z,
            left.X * right.Y - left.Y * right.X
        };
    }

    inline float Length(const Vec3& value)
    {
        return std::sqrt(Dot(value, value));
    }

    inline Vec3 Normalize(const Vec3& value)
    {
        const float length = Length(value);

        if (length <= 0.000001f)
        {
            return {};
        }

        return value * (1.0f / length);
    }

    inline Vec3 operator*(float scale, const Vec3& value) { return value * scale; }
    inline Vec3 operator/(const Vec3& value, float divisor) { return { value.X / divisor, value.Y / divisor, value.Z / divisor }; }
    inline Vec3 operator-(const Vec3& value) { return { -value.X, -value.Y, -value.Z }; }
    inline Vec3& operator+=(Vec3& left, const Vec3& right) { left = left + right; return left; }
    inline Vec3& operator-=(Vec3& left, const Vec3& right) { left = left - right; return left; }
    inline Vec3& operator*=(Vec3& left, float scale) { left = left * scale; return left; }
    inline bool operator==(const Vec3& left, const Vec3& right) { return left.X == right.X && left.Y == right.Y && left.Z == right.Z; }
    inline bool operator!=(const Vec3& left, const Vec3& right) { return !(left == right); }
    inline float Distance(const Vec3& a, const Vec3& b) { return Length(a - b); }
    inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
    inline Vec3 Scale(const Vec3& a, const Vec3& b) { return { a.X * b.X, a.Y * b.Y, a.Z * b.Z }; }

    struct Mat4
    {
        float M[4][4] = {};

        static Mat4 Identity()
        {
            Mat4 result = {};
            result.M[0][0] = 1.0f;
            result.M[1][1] = 1.0f;
            result.M[2][2] = 1.0f;
            result.M[3][3] = 1.0f;
            return result;
        }

        static Mat4 Scale(const Vec3& scale)
        {
            Mat4 result = Identity();
            result.M[0][0] = scale.X;
            result.M[1][1] = scale.Y;
            result.M[2][2] = scale.Z;
            return result;
        }

        static Mat4 Translation(const Vec3& translation)
        {
            Mat4 result = Identity();
            result.M[3][0] = translation.X;
            result.M[3][1] = translation.Y;
            result.M[3][2] = translation.Z;
            return result;
        }

        static Mat4 RotationX(float radians)
        {
            Mat4 result = Identity();
            const float sine = std::sin(radians);
            const float cosine = std::cos(radians);

            result.M[1][1] = cosine;
            result.M[1][2] = sine;
            result.M[2][1] = -sine;
            result.M[2][2] = cosine;
            return result;
        }

        static Mat4 RotationY(float radians)
        {
            Mat4 result = Identity();
            const float sine = std::sin(radians);
            const float cosine = std::cos(radians);

            result.M[0][0] = cosine;
            result.M[0][2] = -sine;
            result.M[2][0] = sine;
            result.M[2][2] = cosine;
            return result;
        }

        static Mat4 RotationZ(float radians)
        {
            Mat4 result = Identity();
            const float sine = std::sin(radians);
            const float cosine = std::cos(radians);

            result.M[0][0] = cosine;
            result.M[0][1] = sine;
            result.M[1][0] = -sine;
            result.M[1][1] = cosine;
            return result;
        }

        static Mat4 Perspective(
            float verticalFovRadians,
            float aspectRatio,
            float nearPlane,
            float farPlane
        )
        {
            Mat4 result = {};
            const float yScale = 1.0f / std::tan(verticalFovRadians * 0.5f);
            const float xScale = yScale / aspectRatio;
            const float depth = farPlane - nearPlane;

            result.M[0][0] = xScale;
            result.M[1][1] = yScale;
            result.M[2][2] = farPlane / depth;
            result.M[2][3] = 1.0f;
            result.M[3][2] = -(nearPlane * farPlane) / depth;
            return result;
        }

        // Left-handed orthographic projection (no perspective divide): width
        // and height are the visible extent in world units, centred on the
        // view axis. Matches Perspective()'s row-vector/LH conventions
        // (translation in row 3, w passed through unchanged since there is
        // no foreshortening).
        static Mat4 Orthographic(
            float width,
            float height,
            float nearPlane,
            float farPlane
        )
        {
            Mat4 result = {};
            const float depth = (farPlane - nearPlane) > 0.0001f ? (farPlane - nearPlane) : 0.0001f;
            const float safeWidth = width > 0.0001f ? width : 0.0001f;
            const float safeHeight = height > 0.0001f ? height : 0.0001f;
            result.M[0][0] = 2.0f / safeWidth;
            result.M[1][1] = 2.0f / safeHeight;
            result.M[2][2] = 1.0f / depth;
            result.M[3][2] = -nearPlane / depth;
            result.M[3][3] = 1.0f;
            return result;
        }

        static Mat4 LookAt(
            const Vec3& eye,
            const Vec3& target,
            const Vec3& up
        )
        {
            const Vec3 forward = Normalize(target - eye);
            const Vec3 right = Normalize(Cross(up, forward));
            const Vec3 cameraUp = Cross(forward, right);

            Mat4 result = Identity();
            result.M[0][0] = right.X;
            result.M[1][0] = right.Y;
            result.M[2][0] = right.Z;
            result.M[0][1] = cameraUp.X;
            result.M[1][1] = cameraUp.Y;
            result.M[2][1] = cameraUp.Z;
            result.M[0][2] = forward.X;
            result.M[1][2] = forward.Y;
            result.M[2][2] = forward.Z;
            result.M[3][0] = -Dot(right, eye);
            result.M[3][1] = -Dot(cameraUp, eye);
            result.M[3][2] = -Dot(forward, eye);
            return result;
        }
    };

    inline Mat4 operator*(const Mat4& left, const Mat4& right)
    {
        Mat4 result = {};

        for (int row = 0; row < 4; ++row)
        {
            for (int column = 0; column < 4; ++column)
            {
                result.M[row][column] =
                    left.M[row][0] * right.M[0][column] +
                    left.M[row][1] * right.M[1][column] +
                    left.M[row][2] * right.M[2][column] +
                    left.M[row][3] * right.M[3][column];
            }
        }

        return result;
    }

    // General 4x4 inverse. Returns identity when the matrix is singular.
    inline Mat4 Inverse(const Mat4& matrix)
    {
        float a[4][8] = {};
        for (int row = 0; row < 4; ++row)
        {
            for (int column = 0; column < 4; ++column)
            {
                a[row][column] = matrix.M[row][column];
                a[row][column + 4] = row == column ? 1.0f : 0.0f;
            }
        }
        for (int column = 0; column < 4; ++column)
        {
            int pivot = column;
            for (int row = column + 1; row < 4; ++row)
                if (std::fabs(a[row][column]) > std::fabs(a[pivot][column])) pivot = row;
            if (std::fabs(a[pivot][column]) < 1e-12f) return Mat4::Identity();
            if (pivot != column)
                for (int k = 0; k < 8; ++k) { const float t = a[column][k]; a[column][k] = a[pivot][k]; a[pivot][k] = t; }
            const float inv = 1.0f / a[column][column];
            for (int k = 0; k < 8; ++k) a[column][k] *= inv;
            for (int row = 0; row < 4; ++row)
            {
                if (row == column) continue;
                const float factor = a[row][column];
                for (int k = 0; k < 8; ++k) a[row][k] -= factor * a[column][k];
            }
        }
        Mat4 result = {};
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                result.M[row][column] = a[row][column + 4];
        return result;
    }

    // Row-vector convention used by the whole engine: p' = p * M.
    inline Vec3 TransformPoint(const Mat4& matrix, const Vec3& point)
    {
        return {
            point.X * matrix.M[0][0] + point.Y * matrix.M[1][0] + point.Z * matrix.M[2][0] + matrix.M[3][0],
            point.X * matrix.M[0][1] + point.Y * matrix.M[1][1] + point.Z * matrix.M[2][1] + matrix.M[3][1],
            point.X * matrix.M[0][2] + point.Y * matrix.M[1][2] + point.Z * matrix.M[2][2] + matrix.M[3][2]
        };
    }

    inline Vec3 TransformDirection(const Mat4& matrix, const Vec3& direction)
    {
        return {
            direction.X * matrix.M[0][0] + direction.Y * matrix.M[1][0] + direction.Z * matrix.M[2][0],
            direction.X * matrix.M[0][1] + direction.Y * matrix.M[1][1] + direction.Z * matrix.M[2][1],
            direction.X * matrix.M[0][2] + direction.Y * matrix.M[1][2] + direction.Z * matrix.M[2][2]
        };
    }

    struct Transform
    {
        Vec3 Position = {};
        Vec3 Rotation = {};
        Vec3 Scale = { 1.0f, 1.0f, 1.0f };

        Mat4 ToMatrix() const
        {
            return
                Mat4::Scale(Scale) *
                Mat4::RotationX(Rotation.X) *
                Mat4::RotationY(Rotation.Y) *
                Mat4::RotationZ(Rotation.Z) *
                Mat4::Translation(Position);
        }
    };

    struct PerspectiveCamera
    {
        Vec3 Position = { 0.0f, 0.0f, -5.0f };
        Vec3 Target = { 0.0f, 0.0f, 0.0f };
        Vec3 Up = { 0.0f, 1.0f, 0.0f };
        float VerticalFovRadians = Pi / 3.0f;
        float AspectRatio = 16.0f / 9.0f;
        float NearPlane = 0.1f;
        float FarPlane = 100.0f;
        // When true, GetProjectionMatrix ignores VerticalFovRadians and
        // produces a true parallel (no-foreshortening) projection instead,
        // OrthographicHeight world units tall (width follows AspectRatio).
        bool Orthographic = false;
        float OrthographicHeight = 10.0f;

        Mat4 GetViewMatrix() const
        {
            return Mat4::LookAt(Position, Target, Up);
        }

        Mat4 GetProjectionMatrix() const
        {
            if (Orthographic)
            {
                return Mat4::Orthographic(
                    OrthographicHeight * AspectRatio,
                    OrthographicHeight,
                    NearPlane,
                    FarPlane
                );
            }
            return Mat4::Perspective(
                VerticalFovRadians,
                AspectRatio,
                NearPlane,
                FarPlane
            );
        }
    };
}
