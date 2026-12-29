#include "ui/widgets/marker_track.h"

#include <algorithm>
#include <format>
#include <utility>

#include "ui/widgets/imgui_utils.h"

namespace ui {

void MarkerTrack::setMarkerSize(const ImVec2& size) noexcept
{
    m_marker_size         = size;
    m_marker_arrow_size.x = size.x;
    m_marker_arrow_size.y = size.y * 0.5f;
}

void MarkerTrack::setGradientRegion(const ImVec2& p0, const ImVec2& p1) noexcept
{
    m_gradient_p0 = p0;
    m_gradient_p1 = p1;
}

void MarkerTrack::setMarkerRegion(const ImVec2& p0, const ImVec2& p1) noexcept
{
    m_marker_p0 = p0;
    m_marker_p1 = p1;
}

std::pair<ImVec2, ImVec2> MarkerTrack::calcDrawPos(float pos_norm, float width) const
{
    const float x = m_marker_p0.x + (m_marker_p1.x - m_marker_p0.x) * pos_norm;
    return {
        ImVec2(x - width * 0.5f, m_marker_p0.y),
        ImVec2(x + width * 0.5f, m_marker_p1.y),
    };
}

float MarkerTrack::mousePosToNormX(const ImVec2& mouse_pos) const
{
    const float width = m_gradient_p1.x - m_gradient_p0.x;
    if (width <= 0.0f) return 0.0f;
    return std::clamp((mouse_pos.x - m_gradient_p0.x) / width, 0.0f, 1.0f);
}

std::pair<MarkerTrack::HitKind, int64_t> MarkerTrack::hitTest(const ImVec2& mouse_pos) const
{
    if ((m_marker_p0.x - m_marker_size.x * 0.5f <= mouse_pos.x && mouse_pos.x < m_marker_p1.x + m_marker_size.x * 0.5f) &&
        (m_marker_p0.y <= mouse_pos.y && mouse_pos.y < m_marker_p1.y)) {
        const size_t count = m_cached_rects.size();
        for (size_t i = 0; i < count; ++i) {
            const auto& r = m_cached_rects[i];
            // 中間点を優先して判定
            if (i + 1 < count) {
                if (mouse_pos.x >= r.midpoint_p0.x && mouse_pos.x <= r.midpoint_p1.x &&
                    mouse_pos.y >= r.midpoint_p0.y && mouse_pos.y <= r.midpoint_p1.y) {
                    return {HitKind::Midpoint, r.id};
                }
            }
            if (mouse_pos.x >= r.marker_p0.x && mouse_pos.x <= r.marker_p1.x &&
                mouse_pos.y >= r.marker_p0.y && mouse_pos.y <= r.marker_p1.y) {
                return {HitKind::Marker, r.id};
            }
        }
        return {HitKind::MarkerRegion, std::to_underlying(HitKind::Marker)};
    }
    return {HitKind::Outside, std::to_underlying(HitKind::Outside)};
}

void MarkerTrack::drawSingleMarker(int64_t id, const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& rect_color) const
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 p0             = rect_p0;
    ImVec2 p1             = rect_p1;

    if (m_is_upward) {
        draw_list->AddTriangleFilled(
            ImVec2(p0.x + m_marker_size.x * 0.5f, p0.y),
            ImVec2(p1.x, p0.y + m_marker_arrow_size.y),
            ImVec2(p0.x, p0.y + m_marker_arrow_size.y),
            ImGui::ColorConvertFloat4ToU32(m_arrow_color));
        draw_list->AddTriangle(
            ImVec2(p0.x + m_marker_size.x * 0.5f, p0.y),
            ImVec2(p1.x, p0.y + m_marker_arrow_size.y),
            ImVec2(p0.x, p0.y + m_marker_arrow_size.y),
            ImGui::ColorConvertFloat4ToU32(m_outer_border_color));
        p0.y += m_marker_arrow_size.y;
    } else {
        draw_list->AddTriangleFilled(
            ImVec2(p0.x + m_marker_size.x * 0.5f, p1.y),
            ImVec2(p1.x, p1.y - m_marker_arrow_size.y),
            ImVec2(p0.x, p1.y - m_marker_arrow_size.y),
            ImGui::ColorConvertFloat4ToU32(m_arrow_color));
        draw_list->AddTriangle(
            ImVec2(p0.x + m_marker_size.x * 0.5f, p1.y),
            ImVec2(p1.x, p1.y - m_marker_arrow_size.y),
            ImVec2(p0.x, p1.y - m_marker_arrow_size.y),
            ImGui::ColorConvertFloat4ToU32(m_outer_border_color));
    }

    ImGui::PushID(std::format("{}", id).c_str());
    {
        ImVec2 backup = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(p0);
        constexpr ImGuiColorEditFlags flags =
            ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_NoInputs |
            ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop;
        ImGui::ColorButton("draw_markers##marker_color", rect_color, flags, m_marker_size);
        ImGui::SetCursorScreenPos(backup);
    }
    ImGui::PopID();

    if (!m_is_upward) {
        p1.y -= m_marker_arrow_size.y;
    }

    draw_list->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(m_inner_border_color), 0.0f, 3.0f, 0);
    draw_list->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(m_outer_border_color), 0.0f, 1.0f, 0);
}

void MarkerTrack::highlightSingleMarker(const ImVec2& rect_p0, const ImVec2& rect_p1) const
{
    ImDrawList* draw_list     = ImGui::GetWindowDrawList();
    ImVec2 p0                 = rect_p0;
    ImVec2 p1                 = rect_p1;
    constexpr float offset    = 2.0f;
    constexpr float thickness = 2.0f;

    if (m_is_upward) {
        p0.y += m_marker_arrow_size.y;
    } else {
        p1.y -= m_marker_arrow_size.y;
    }

    p0 = ImVec2(p0.x - offset, p0.y - offset);
    p1 = ImVec2(p1.x + offset, p1.y + offset);
    draw_list->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(m_outer_border_color), 0.0f, thickness, 0);
}

void MarkerTrack::drawSingleMidpoint(const ImVec2& rect_p0, const ImVec2& rect_p1) const
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 center(rect_p0.x + (rect_p1.x - rect_p0.x) * 0.5f, rect_p0.y + (rect_p1.y - rect_p0.y) * 0.5f);
    draw_list->AddNgon(center, m_midpoint_size.x * 0.5f, ImGui::ColorConvertFloat4ToU32(m_midpoint_color), 4, m_midpoint_thickness);
}

void MarkerTrack::highlightSingleMidpoint(const ImVec2& rect_p0, const ImVec2& rect_p1) const
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 center(rect_p0.x + (rect_p1.x - rect_p0.x) * 0.5f, rect_p0.y + (rect_p1.y - rect_p0.y) * 0.5f);
    draw_list->AddNgonFilled(center, m_midpoint_size.x * 0.5f, ImGui::ColorConvertFloat4ToU32(m_midpoint_color), 4);
}

void MarkerTrack::draw(gradient::MarkerList& list, bool show_midpoints)
{
    list.updateMidpointsPos();
    const auto& markers = list.getMarkers();
    const size_t count  = markers.size();

    // 描画矩形を計算してキャッシュ
    m_cached_rects.resize(count);
    const float region_height   = m_marker_p1.y - m_marker_p0.y;
    const float midpoint_height = m_midpoint_size.y + m_midpoint_thickness;
    const float diff            = region_height - midpoint_height;

    for (size_t i = 0; i < count; ++i) {
        auto [mp0, mp1]   = calcDrawPos(markers[i].pos, m_marker_size.x);
        auto [mid0, mid1] = calcDrawPos(markers[i].midpoint.pos, m_midpoint_size.x);
        mid0.y            = m_is_upward ? mid0.y - diff : mid0.y + diff;

        m_cached_rects[i] = CachedRects{markers[i].id, mp0, mp1, mid0, mid1};
    }

    // マーカー描画（選択中のものを最前面に）
    ImGui::PushID(this);
    const int64_t selected_marker_id = list.getSelectedMarkerId();
    int32_t selected_marker_idx      = -1;

    for (size_t i = 0; i < count; ++i) {
        if (markers[i].id == selected_marker_id) {
            selected_marker_idx = static_cast<int32_t>(i);
            continue;
        }
        drawSingleMarker(markers[i].id, m_cached_rects[i].marker_p0, m_cached_rects[i].marker_p1, imgui_utils::toImVec4(markers[i].value));
    }

    if (selected_marker_idx >= 0) {
        const auto idx = static_cast<size_t>(selected_marker_idx);
        drawSingleMarker(markers[idx].id, m_cached_rects[idx].marker_p0, m_cached_rects[idx].marker_p1, imgui_utils::toImVec4(markers[idx].value));
        highlightSingleMarker(m_cached_rects[idx].marker_p0, m_cached_rects[idx].marker_p1);
    }
    ImGui::PopID();

    if (!show_midpoints || count < 2) return;

    // 中間点描画（選択中のものを最前面に）
    const int64_t selected_midpoint_id = list.getSelectedMidpointId();
    int32_t selected_midpoint_idx      = -1;

    for (size_t i = 0; i + 1 < count; ++i) {
        if (markers[i].id == selected_midpoint_id) {
            selected_midpoint_idx = static_cast<int32_t>(i);
            continue;
        }
        drawSingleMidpoint(m_cached_rects[i].midpoint_p0, m_cached_rects[i].midpoint_p1);
    }

    if (selected_midpoint_idx >= 0) {
        const auto idx = static_cast<size_t>(selected_midpoint_idx);
        drawSingleMidpoint(m_cached_rects[idx].midpoint_p0, m_cached_rects[idx].midpoint_p1);
        highlightSingleMidpoint(m_cached_rects[idx].midpoint_p0, m_cached_rects[idx].midpoint_p1);
    }
}

bool MarkerTrack::handleInput(gradient::MarkerList& list, const ImVec2& mouse_pos, const gradient::Color4& new_marker_value)
{
    if (!m_io_enable || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        return false;
    }

    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        auto [hit, id] = hitTest(mouse_pos);
        m_active_hit   = hit;
        if (m_active_hit == HitKind::Marker || m_active_hit == HitKind::Midpoint) {
            list.setSelectedMarkerId(id);
            list.setSelectedMidpointId(id);
            return true;
        }
    }

    if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        const float norm_x = mousePosToNormX(mouse_pos);
        if (m_active_hit == HitKind::Marker && list.getSelectedMarkerId() >= 0) {
            list.moveMarker(list.getSelectedMarkerId(), norm_x);
            return true;
        }
        if (m_active_hit == HitKind::Midpoint && list.getSelectedMidpointId() >= 0) {
            list.moveMidpoint(list.getSelectedMidpointId(), norm_x);
            return true;
        }
    } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
               m_active_hit == HitKind::MarkerRegion &&
               list.size() < m_max_marker_count) {
        const float norm_x   = mousePosToNormX(mouse_pos);
        const int64_t new_id = list.addMarker(norm_x, new_marker_value, 0.5f);
        list.setSelectedMarkerId(new_id);
        list.setSelectedMidpointId(new_id);
        m_active_hit = HitKind::Marker;
        return true;
    }

    return false;
}

bool MarkerTrack::isDoubleClickedMarker(const ImVec2& mouse_pos) const
{
    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        auto [hit, id] = hitTest(mouse_pos);
        return hit == HitKind::Marker;
    }
    return false;
}

}  // namespace ui
