#pragma once

#include <array>
#include <cstdint>

namespace gradient {

#if defined(MARKER_COUNT)
inline constexpr uint32_t MAX_MARKER_COUNT = MARKER_COUNT;
#else
inline constexpr uint32_t MAX_MARKER_COUNT = 30;
#endif

inline constexpr std::array<const char*, 9> COLOR_SPACE_NAMES = {
    "sRGB",
    "Linear sRGB",
    "HSV",
    "HSL",
    "L*a*b",
    "LCh",
    "Oklab",
    "Oklch",
    "Kubelka-Munk",
};

inline constexpr std::array<const char*, 2> INTERP_DIR_NAMES = {
    "短経路",
    "長経路",
};

enum class MarkerType : uint32_t {
    Color,
    Alpha,
};

struct Color4 {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    constexpr bool operator==(const Color4& other) const noexcept = default;
};

constexpr Color4 u32RgbaToColor4(uint32_t rgba) noexcept
{
    constexpr float inv_255 = 1.0f / 255.0f;
    return Color4{
        static_cast<float>((rgba >> 24) & 0xFF) * inv_255,
        static_cast<float>((rgba >> 16) & 0xFF) * inv_255,
        static_cast<float>((rgba >> 8) & 0xFF) * inv_255,
        static_cast<float>(rgba & 0xFF) * inv_255,
    };
}

constexpr uint32_t color4ToU32Rgba(const Color4& c) noexcept
{
    uint32_t r = static_cast<uint32_t>(c.r * 255.0f + 0.5f) & 0xFF;
    uint32_t g = static_cast<uint32_t>(c.g * 255.0f + 0.5f) & 0xFF;
    uint32_t b = static_cast<uint32_t>(c.b * 255.0f + 0.5f) & 0xFF;
    uint32_t a = static_cast<uint32_t>(c.a * 255.0f + 0.5f) & 0xFF;
    return (r << 24) | (g << 16) | (b << 8) | a;
}

}  // namespace gradient
