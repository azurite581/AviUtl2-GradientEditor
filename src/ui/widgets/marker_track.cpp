#include "ui/widgets/marker_track.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <utility>

#include "ui/widgets/imgui_utils.h"

namespace ui {
namespace {

bool containsPoint(const ImVec2& p0, const ImVec2& p1, const ImVec2& pt, float pad_x = 0.0f, float pad_y = 0.0f) noexcept
{
    return pt.x >= (p0.x - pad_x) && pt.x <= (p1.x + pad_x) &&
           pt.y >= (p0.y - pad_y) && pt.y <= (p1.y + pad_y);
}

float distSqToCenter(const ImVec2& p0, const ImVec2& p1, const ImVec2& pt) noexcept
{
    const float cx = (p0.x + p1.x) * 0.5f;
    const float cy = (p0.y + p1.y) * 0.5f;
    const float dx = pt.x - cx;
    const float dy = pt.y - cy;
    return dx * dx + dy * dy;
}

}  // namespace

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
    const float x  = m_marker_p0.x + (m_marker_p1.x - m_marker_p0.x) * pos_norm;
    const float w  = std::floor(width);
    const float x0 = std::floor(x - w * 0.5f);
    return {
        ImVec2(x0, std::floor(m_marker_p0.y)),
        ImVec2(x0 + w, std::floor(m_marker_p1.y)),
    };
}

float MarkerTrack::mousePosToNormX(const ImVec2& mouse_pos) const
{
    const float width = m_gradient_p1.x - m_gradient_p0.x;
    if (width <= 0.0f) return 0.0f;
    return std::clamp((mouse_pos.x - m_gradient_p0.x) / width, 0.0f, 1.0f);
}

std::pair<MarkerTrack::HitKind, int64_t> MarkerTrack::hitTest(const ImVec2& mouse_pos,
                                                              int64_t preferred_marker_id,
                                                              int64_t preferred_midpoint_id) const
{
    // 見た目よりも広めのヒット判定パディングを設け、マーカー付近での誤追加を防ぐ
    const float marker_pad_x = (std::max)(4.0f, m_marker_size.x * 0.5f);
    const float marker_pad_y = (std::max)(3.0f, m_marker_size.y * 0.35f);
    const float mid_pad      = (std::max)(3.0f, m_midpoint_size.x * 0.35f);

    // 既存マーカーの候補検索（最近傍優先、同距離時は選択中を優先）
    int64_t best_marker_id    = -1;
    float best_marker_dist_sq = (std::numeric_limits<float>::max)();
    bool best_marker_exact    = false;

    const size_t count = m_cached_rects.size();
    for (size_t i = 0; i < count; ++i) {
        const auto& r = m_cached_rects[i];
        if (!containsPoint(r.marker_p0, r.marker_p1, mouse_pos, marker_pad_x, marker_pad_y)) {
            continue;
        }
        const bool exact     = containsPoint(r.marker_p0, r.marker_p1, mouse_pos);
        const float dist_sq  = distSqToCenter(r.marker_p0, r.marker_p1, mouse_pos);
        const bool preferred = (r.id == preferred_marker_id);
        const bool cur_pref  = (best_marker_id == preferred_marker_id);

        const bool is_better =
            (best_marker_id == -1) ||
            (dist_sq + 0.5f < best_marker_dist_sq) ||
            (std::abs(dist_sq - best_marker_dist_sq) <= 0.5f && preferred && !cur_pref);
        if (is_better) {
            best_marker_id      = r.id;
            best_marker_dist_sq = dist_sq;
            best_marker_exact   = exact;
        }
    }

    // 中間点の候補検索
    int64_t best_mid_id    = -1;
    float best_mid_dist_sq = (std::numeric_limits<float>::max)();
    bool best_mid_exact    = false;

    if (m_show_midpoints && count >= 2) {
        for (size_t i = 0; i + 1 < count; ++i) {
            const auto& r = m_cached_rects[i];
            if (!containsPoint(r.midpoint_p0, r.midpoint_p1, mouse_pos, mid_pad, mid_pad)) {
                continue;
            }
            const bool exact     = containsPoint(r.midpoint_p0, r.midpoint_p1, mouse_pos);
            const float dist_sq  = distSqToCenter(r.midpoint_p0, r.midpoint_p1, mouse_pos);
            const bool preferred = (r.id == preferred_midpoint_id);
            const bool cur_pref  = (best_mid_id == preferred_midpoint_id);

            const bool is_better =
                (best_mid_id == -1) ||
                (dist_sq + 0.5f < best_mid_dist_sq) ||
                (std::abs(dist_sq - best_mid_dist_sq) <= 0.5f && preferred && !cur_pref);
            if (is_better) {
                best_mid_id      = r.id;
                best_mid_dist_sq = dist_sq;
                best_mid_exact   = exact;
            }
        }
    }

    // マーカーと中間点の両方にヒットした場合は、本体直上または中心に近い方を優先
    if (best_marker_id != -1 && best_mid_id != -1) {
        if (best_mid_exact && !best_marker_exact) {
            return {HitKind::Midpoint, best_mid_id};
        }
        if (best_marker_exact && !best_mid_exact) {
            return {HitKind::Marker, best_marker_id};
        }
        return (best_mid_dist_sq < best_marker_dist_sq)
                   ? std::pair{HitKind::Midpoint, best_mid_id}
                   : std::pair{HitKind::Marker, best_marker_id};
    }
    if (best_marker_id != -1) {
        return {HitKind::Marker, best_marker_id};
    }
    if (best_mid_id != -1) {
        return {HitKind::Midpoint, best_mid_id};
    }

    // いずれのマーカー／中間点にも該当せず、トラック領域内であれば新規追加対象
    if ((m_marker_p0.x - m_marker_size.x * 0.5f <= mouse_pos.x && mouse_pos.x < m_marker_p1.x + m_marker_size.x * 0.5f) &&
        (m_marker_p0.y <= mouse_pos.y && mouse_pos.y < m_marker_p1.y)) {
        return {HitKind::MarkerRegion, std::to_underlying(HitKind::Marker)};
    }

    return {HitKind::Outside, std::to_underlying(HitKind::Outside)};
}

void MarkerTrack::drawSingleMarker(int64_t id, const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& rect_color) const
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float sq_w      = std::floor(m_marker_size.x);
    const float sq_h      = std::floor(m_marker_size.y);
    const float arrow_h   = std::floor(m_marker_arrow_size.y);
    const float x0        = rect_p0.x;
    const float x1        = x0 + sq_w;
    const float cx        = (x0 + x1) * 0.5f;

    ImVec2 sq_p0{};
    ImVec2 sq_p1{};

    // ImGui 1.93+ の AddTriangle は StrokeInside が既定のため、上下ともに時計回り（CW）で頂点を渡す
    if (m_is_upward) {
        const float base_y = rect_p0.y + arrow_h;
        const ImVec2 p_apex(cx, rect_p0.y);
        const ImVec2 p_right(x1, base_y);
        const ImVec2 p_left(x0, base_y);
        draw_list->AddTriangleFilled(p_apex, p_right, p_left, ImGui::ColorConvertFloat4ToU32(m_arrow_color));
        draw_list->AddTriangle(p_apex, p_right, p_left, ImGui::ColorConvertFloat4ToU32(m_outer_border_color));
        sq_p0 = ImVec2(x0, base_y);
        sq_p1 = ImVec2(x1, base_y + sq_h);
    } else {
        const float base_y = rect_p1.y - arrow_h;
        const ImVec2 p_apex(cx, rect_p1.y);
        const ImVec2 p_left(x0, base_y);
        const ImVec2 p_right(x1, base_y);
        draw_list->AddTriangleFilled(p_apex, p_left, p_right, ImGui::ColorConvertFloat4ToU32(m_arrow_color));
        draw_list->AddTriangle(p_apex, p_left, p_right, ImGui::ColorConvertFloat4ToU32(m_outer_border_color));
        sq_p0 = ImVec2(x0, base_y - sq_h);
        sq_p1 = ImVec2(x1, base_y);
    }

    ImGui::PushID(std::format("{}", id).c_str());
    {
        ImVec2 backup = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(sq_p0);
        constexpr ImGuiColorEditFlags flags =
            ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_NoInputs |
            ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop |
            ImGuiColorEditFlags_NoBorder;
        ImGui::ColorButton("draw_markers##marker_color", rect_color, flags, ImVec2(sq_w, sq_h));
        ImGui::SetCursorScreenPos(backup);
    }
    ImGui::PopID();

    draw_list->AddRect(sq_p0, sq_p1, ImGui::ColorConvertFloat4ToU32(m_outer_border_color), 0.0f, 1.0f, 0);
}

void MarkerTrack::highlightSingleMarker(const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& color, float thickness) const
{
    ImDrawList* draw_list  = ImGui::GetWindowDrawList();
    const float sq_w       = std::floor(m_marker_size.x);
    const float sq_h       = std::floor(m_marker_size.y);
    const float arrow_h    = std::floor(m_marker_arrow_size.y);
    constexpr float offset = 2.0f;

    ImVec2 p0{};
    ImVec2 p1{};
    if (m_is_upward) {
        p0 = ImVec2(rect_p0.x, rect_p0.y + arrow_h);
        p1 = ImVec2(rect_p0.x + sq_w, p0.y + sq_h);
    } else {
        p1 = ImVec2(rect_p0.x + sq_w, rect_p1.y - arrow_h);
        p0 = ImVec2(rect_p0.x, p1.y - sq_h);
    }

    p0 = ImVec2(p0.x - offset, p0.y - offset);
    p1 = ImVec2(p1.x + offset, p1.y + offset);
    draw_list->AddRect(p0, p1, ImGui::ColorConvertFloat4ToU32(color), 0.0f, thickness, 0);
}

void MarkerTrack::drawSingleMidpoint(const ImVec2& rect_p0, const ImVec2& rect_p1) const
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 center(rect_p0.x + (rect_p1.x - rect_p0.x) * 0.5f, rect_p0.y + (rect_p1.y - rect_p0.y) * 0.5f);
    draw_list->AddNgon(center, m_midpoint_size.x * 0.5f, ImGui::ColorConvertFloat4ToU32(m_midpoint_color), 4, m_midpoint_thickness);
}

void MarkerTrack::highlightSingleMidpoint(const ImVec2& rect_p0, const ImVec2& rect_p1, const ImVec4& color) const
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 center(rect_p0.x + (rect_p1.x - rect_p0.x) * 0.5f, rect_p0.y + (rect_p1.y - rect_p0.y) * 0.5f);
    draw_list->AddNgonFilled(center, m_midpoint_size.x * 0.5f, ImGui::ColorConvertFloat4ToU32(color), 4);
}

void MarkerTrack::draw(gradient::MarkerList& list, bool show_midpoints)
{
    m_show_midpoints       = show_midpoints;
    m_last_selected_marker = list.getSelectedMarkerId();
    m_last_selected_mid    = list.getSelectedMidpointId();

    list.updateMidpointsPos();
    const auto& markers = list.getMarkers();
    const size_t count  = markers.size();

    // 描画矩形を計算してキャッシュ
    m_cached_rects.resize(count);
    const float midpoint_height = m_midpoint_size.y + m_midpoint_thickness;
    const float midpoint_cy     = m_is_upward
                                      ? (m_marker_p0.y + midpoint_height * 0.5f)
                                      : (m_marker_p1.y - midpoint_height * 0.5f);
    const float midpoint_half_w = m_midpoint_size.x * 0.5f;
    const float midpoint_half_h = m_midpoint_size.y * 0.5f;

    for (size_t i = 0; i < count; ++i) {
        auto [mp0, mp1]    = calcDrawPos(markers[i].pos, m_marker_size.x);
        const float mid_cx = m_marker_p0.x + (m_marker_p1.x - m_marker_p0.x) * markers[i].midpoint.pos;
        const ImVec2 mid0(mid_cx - midpoint_half_w, midpoint_cy - midpoint_half_h);
        const ImVec2 mid1(mid_cx + midpoint_half_w, midpoint_cy + midpoint_half_h);

        m_cached_rects[i] = CachedRects{markers[i].id, mp0, mp1, mid0, mid1};
    }

    // ホバー状態の判定（選択可能対象を視覚的に示す）
    HitKind hover_kind = HitKind::Outside;
    int64_t hover_id   = -1;
    if (m_io_enable && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        auto [hk, hid] = hitTest(ImGui::GetIO().MousePos, m_last_selected_marker, m_last_selected_mid);
        hover_kind     = hk;
        hover_id       = hid;
        if (hover_kind == HitKind::Marker || hover_kind == HitKind::Midpoint ||
            m_active_hit == HitKind::Marker || m_active_hit == HitKind::Midpoint) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
    }

    // マーカー描画（選択中のものを最前面に）
    ImGui::PushID(this);
    int32_t selected_marker_idx = -1;

    for (size_t i = 0; i < count; ++i) {
        if (markers[i].id == m_last_selected_marker) {
            selected_marker_idx = static_cast<int32_t>(i);
            continue;
        }
        drawSingleMarker(markers[i].id, m_cached_rects[i].marker_p0, m_cached_rects[i].marker_p1, imgui_utils::toImVec4(markers[i].value));
        if (hover_kind == HitKind::Marker && hover_id == markers[i].id) {
            highlightSingleMarker(m_cached_rects[i].marker_p0, m_cached_rects[i].marker_p1, m_hover_border_color, 1.5f);
        }
    }

    if (selected_marker_idx >= 0) {
        const auto idx = static_cast<size_t>(selected_marker_idx);
        drawSingleMarker(markers[idx].id, m_cached_rects[idx].marker_p0, m_cached_rects[idx].marker_p1, imgui_utils::toImVec4(markers[idx].value));
        highlightSingleMarker(m_cached_rects[idx].marker_p0, m_cached_rects[idx].marker_p1, m_outer_border_color, 2.0f);
    }
    ImGui::PopID();

    if (!show_midpoints || count < 2) return;

    // 中間点描画（選択中のものを最前面に）
    int32_t selected_midpoint_idx = -1;

    for (size_t i = 0; i + 1 < count; ++i) {
        if (markers[i].id == m_last_selected_mid) {
            selected_midpoint_idx = static_cast<int32_t>(i);
            continue;
        }
        drawSingleMidpoint(m_cached_rects[i].midpoint_p0, m_cached_rects[i].midpoint_p1);
        if (hover_kind == HitKind::Midpoint && hover_id == markers[i].id) {
            highlightSingleMidpoint(m_cached_rects[i].midpoint_p0, m_cached_rects[i].midpoint_p1, m_hover_midpoint_color);
        }
    }

    if (selected_midpoint_idx >= 0) {
        const auto idx = static_cast<size_t>(selected_midpoint_idx);
        drawSingleMidpoint(m_cached_rects[idx].midpoint_p0, m_cached_rects[idx].midpoint_p1);
        highlightSingleMidpoint(m_cached_rects[idx].midpoint_p0, m_cached_rects[idx].midpoint_p1, m_midpoint_color);
    }
}

bool MarkerTrack::handleInput(gradient::MarkerList& list, const ImVec2& mouse_pos, const gradient::Color4& new_marker_value)
{
    if (!m_io_enable || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        m_active_hit = HitKind::Outside;
        return false;
    }

    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        m_active_hit = HitKind::Outside;
    }

    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        auto [hit, id] = hitTest(mouse_pos, list.getSelectedMarkerId(), list.getSelectedMidpointId());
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
    if (!m_io_enable || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) ||
        !ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        return false;
    }

    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        auto [hit, id] = hitTest(mouse_pos, m_last_selected_marker, m_last_selected_mid);
        return hit == HitKind::Marker;
    }
    return false;
}

}  // namespace ui
