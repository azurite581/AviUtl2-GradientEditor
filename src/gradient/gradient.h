#pragma once

#include <cstdint>
#include <vector>

#include "gradient/gradient_types.h"
#include "gradient/marker_list.h"

namespace gradient {

/// @brief 純粋なグラデーションデータモデル（D3D / ImGui / AviUtl2 SDK 非依存）
struct Gradient {
    MarkerList color_markers;
    MarkerList alpha_markers;

    int32_t color_space    = 0;
    int32_t interp_dir     = 0;
    float blur_width       = 1.0f;
    float alpha_blur_width = 1.0f;

    Gradient();

    static std::vector<Marker> defaultColorMarkers();
    static std::vector<Marker> defaultAlphaMarkers();

    void resetColorToDefault();
    void resetAlphaToDefault();

    bool operator==(const Gradient& other) const noexcept
    {
        return color_space == other.color_space &&
               interp_dir == other.interp_dir &&
               blur_width == other.blur_width &&
               alpha_blur_width == other.alpha_blur_width &&
               color_markers == other.color_markers &&
               alpha_markers == other.alpha_markers;
    }
};

}  // namespace gradient
