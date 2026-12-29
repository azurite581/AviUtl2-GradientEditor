#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "gradient/gradient.h"
#include "gradient/gradient_types.h"
#include "imgui.h"
#include "rendering/gradient_texture_cache.h"
#include "ui/widgets/marker_track.h"

namespace ui {

enum GradientEditorFlags_ : int32_t {
    GradientEditorFlags_None                    = 0,
    GradientEditorFlags_NoMidpoint              = 1 << 1,
    GradientEditorFlags_NoMarker                = 1 << 2,
    GradientEditorFlags_NewMarkerColorFromClick = 1 << 3,
    GradientEditorFlags_AlphaMarker             = 1 << 4,
};
using GradientEditorFlags = int32_t;

struct GradientEditorConfig {
    uint32_t max_marker_count = gradient::MAX_MARKER_COUNT;
    ImVec2 marker_size{20.0f, 20.0f};
    ImVec2 midpoint_size{20.0f, 20.0f};
    bool io_enable = true;
};

struct GradientEditorInteraction {
    bool interacted                             = false;
    gradient::MarkerType interacted_marker_type = gradient::MarkerType::Color;
    bool color_marker_double_clicked            = false;
    bool alpha_marker_double_clicked            = false;
};

/// @brief グラデーションバー＋カラー/アルファマーカートラックを描画・操作するウィジェット
class GradientEditorWidget {
public:
    GradientEditorInteraction draw(
        const std::string& label,
        const ImVec2& display_size,
        gradient::Gradient& gradient,
        rendering::GradientTextureCache& texture_cache,
        bool force_redraw           = false,
        GradientEditorFlags flags   = GradientEditorFlags_AlphaMarker,
        GradientEditorConfig config = GradientEditorConfig{});

private:
    MarkerTrack m_color_track;
    MarkerTrack m_alpha_track;
};

bool drawGradientButton(
    const std::string& label,
    const ImVec2& display_size,
    const gradient::Gradient& gradient,
    rendering::GradientTextureCache& texture_cache);

}  // namespace ui
