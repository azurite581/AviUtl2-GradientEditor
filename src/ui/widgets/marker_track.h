#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "gradient/gradient_types.h"
#include "gradient/marker_list.h"
#include "imgui.h"

namespace ui {

/// @brief gradient::MarkerList の ImGui 描画およびマウス操作（ドラッグ・追加・ダブルクリック判定）を担うトラック UI
class MarkerTrack {
public:
    enum class HitKind : int32_t {
        Marker       = -1,
        Midpoint     = -2,
        MarkerRegion = -3,
        Outside      = -4,
    };

    void setIOEnable(bool enable) noexcept { m_io_enable = enable; }
    void setUpward(bool upward) noexcept { m_is_upward = upward; }
    void setMaxMarkerCount(uint32_t max_count) noexcept { m_max_marker_count = max_count; }
    void setMarkerSize(const ImVec2& size) noexcept;
    void setMidpointSize(const ImVec2& size) noexcept { m_midpoint_size = size; }
    void setGradientRegion(const ImVec2& p0, const ImVec2& p1) noexcept;
    void setMarkerRegion(const ImVec2& p0, const ImVec2& p1) noexcept;

    [[nodiscard]] float getRegionHeight() const noexcept { return m_marker_arrow_size.y + m_marker_size.y; }

    void draw(gradient::MarkerList& list, bool show_midpoints = true);
    bool handleInput(gradient::MarkerList& list, const ImVec2& mouse_pos, const gradient::Color4& new_marker_value);
    [[nodiscard]] bool isDoubleClickedMarker(const ImVec2& mouse_pos) const;

private:
    struct CachedRects {
        int64_t id = 0;
        ImVec2 marker_p0{};
        ImVec2 marker_p1{};
        ImVec2 midpoint_p0{};
        ImVec2 midpoint_p1{};
    };

    [[nodiscard]] std::pair<ImVec2, ImVec2> calcDrawPos(float pos_norm, float width) const;
    [[nodiscard]] std::pair<HitKind, int64_t> hitTest(const ImVec2& mouse_pos,
                                                      int64_t preferred_marker_id   = -1,
                                                      int64_t preferred_midpoint_id = -1) const;
    [[nodiscard]] float mousePosToNormX(const ImVec2& mouse_pos) const;

    void drawSingleMarker(int64_t id, const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& rect_color) const;
    void highlightSingleMarker(const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& color, float thickness = 2.0f) const;
    void drawSingleMidpoint(const ImVec2& rect_p0, const ImVec2& rect_p1) const;
    void highlightSingleMidpoint(const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& color) const;

    ImVec2 m_gradient_p0{};
    ImVec2 m_gradient_p1{};
    ImVec2 m_marker_p0{};
    ImVec2 m_marker_p1{};

    ImVec2 m_marker_arrow_size{20.0f, 10.0f};
    ImVec2 m_marker_size{20.0f, 20.0f};
    ImVec2 m_midpoint_size{20.0f, 20.0f};
    float m_midpoint_thickness = 2.0f;

    ImVec4 m_inner_border_color{0.0f, 0.0f, 0.0f, 1.0f};
    ImVec4 m_outer_border_color{1.0f, 1.0f, 1.0f, 1.0f};
    ImVec4 m_hover_border_color{1.0f, 1.0f, 1.0f, 0.6f};
    ImVec4 m_arrow_color{204.0f / 255.0f, 204.0f / 255.0f, 204.0f / 255.0f, 1.0f};
    ImVec4 m_midpoint_color{1.0f, 1.0f, 1.0f, 1.0f};
    ImVec4 m_hover_midpoint_color{1.0f, 1.0f, 1.0f, 0.5f};

    bool m_io_enable               = true;
    bool m_is_upward               = true;
    bool m_show_midpoints          = true;
    uint32_t m_max_marker_count    = gradient::MAX_MARKER_COUNT;
    HitKind m_active_hit           = HitKind::Outside;
    int64_t m_last_selected_marker = -1;
    int64_t m_last_selected_mid    = -1;

    std::vector<CachedRects> m_cached_rects;
};

}  // namespace ui
