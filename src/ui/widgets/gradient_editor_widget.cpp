#include "ui/widgets/gradient_editor_widget.h"

#include <algorithm>

#include "imgui_internal.h"

namespace ui {

GradientEditorInteraction GradientEditorWidget::draw(
    const std::string& label,
    const ImVec2& display_size,
    gradient::Gradient& grad,
    rendering::GradientTextureCache& texture_cache,
    bool force_redraw,
    GradientEditorFlags flags,
    GradientEditorConfig config)
{
    GradientEditorInteraction interaction{};
    if (!texture_cache.isInitialized()) return interaction;

    const bool show_markers   = !(flags & GradientEditorFlags_NoMarker);
    const bool show_midpoints = !(flags & GradientEditorFlags_NoMidpoint);
    const bool show_alpha     = (flags & GradientEditorFlags_AlphaMarker) != 0;

    m_color_track.setIOEnable(config.io_enable);
    m_color_track.setMaxMarkerCount(config.max_marker_count);
    m_color_track.setMarkerSize(config.marker_size);
    m_color_track.setMidpointSize(config.midpoint_size);
    m_color_track.setUpward(true);

    m_alpha_track.setIOEnable(config.io_enable);
    m_alpha_track.setMaxMarkerCount(config.max_marker_count);
    m_alpha_track.setMarkerSize(config.marker_size);
    m_alpha_track.setMidpointSize(config.midpoint_size);
    m_alpha_track.setUpward(false);

    const float marker_half_width = config.marker_size.x * 0.5f;
    const float window_padding_x  = ImGui::GetStyle().WindowPadding.x;
    const ImVec2 dsize(ImMax(1.0f, display_size.x), ImMax(1.0f, display_size.y));

    if (show_markers) {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
    }

    // 上部：アルファマーカートラック
    if (show_alpha) {
        ImVec2 alpha_region_size(display_size.x, m_alpha_track.getRegionHeight());
        ImVec2 cursor = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(cursor.x + marker_half_width, cursor.y));
        alpha_region_size.x = (std::max)(1.0f, alpha_region_size.x - (marker_half_width + window_padding_x));

        ImGui::InvisibleButton("alpha_markers_draw_region", alpha_region_size);
        m_alpha_track.setMarkerRegion(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        m_alpha_track.draw(grad.alpha_markers, show_midpoints);
    }

    // 中央：グラデーションバー領域の確保
    ImVec2 gradient_region_size = dsize;
    ImVec2 cursor               = ImGui::GetCursorScreenPos();
    ImVec2 gradient_cursor(cursor.x + marker_half_width, cursor.y);
    ImGui::SetCursorScreenPos(gradient_cursor);
    gradient_region_size.x = (std::max)(1.0f, gradient_region_size.x - (marker_half_width + window_padding_x));

    ImGui::InvisibleButton("gradient_region", gradient_region_size);
    const ImVec2 grad_p0  = ImGui::GetItemRectMin();
    const ImVec2 grad_p1  = ImGui::GetItemRectMax();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    m_color_track.setGradientRegion(grad_p0, grad_p1);
    m_alpha_track.setGradientRegion(grad_p0, grad_p1);

    if (show_markers) {
        ImGui::PopStyleVar();
    }

    // 下部：カラーマーカートラック
    ImVec2 color_region_size{};
    if (show_markers) {
        color_region_size    = ImVec2(dsize.x, m_color_track.getRegionHeight());
        ImVec2 screen_cursor = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(screen_cursor.x + marker_half_width, screen_cursor.y));
        color_region_size.x = (std::max)(1.0f, color_region_size.x - (marker_half_width + window_padding_x));

        ImGui::InvisibleButton("markers_draw_region_", color_region_size);
        m_color_track.setMarkerRegion(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        m_color_track.draw(grad.color_markers, show_midpoints);
    }

    const ImVec2 mouse_pos = ImGui::GetIO().MousePos;

    // 新規追加マーカーの色を決定
    gradient::Color4 new_color_value = grad.color_markers.getSelectedMarkerValue();
    if (flags & GradientEditorFlags_NewMarkerColorFromClick) {
        if (const auto* tex = texture_cache.find("editor:" + label)) {
            const float scale_x = static_cast<float>(tex->getWidth()) / dsize.x;
            const int32_t tx    = static_cast<int32_t>((mouse_pos.x - grad_p0.x) * scale_x);
            const int32_t ty    = static_cast<int32_t>((mouse_pos.y - grad_p0.y) * scale_x);
            new_color_value     = texture_cache.samplePixel("editor:" + label, tx, ty);
        }
    }
    const gradient::Color4 new_alpha_value{0.0f, 0.0f, 0.0f, 1.0f};

    ImGui::Dummy({0.0f, 0.0f});

    // マウス入力処理
    const bool clicked_color = show_markers && m_color_track.handleInput(grad.color_markers, mouse_pos, new_color_value);
    const bool clicked_alpha = show_alpha && m_alpha_track.handleInput(grad.alpha_markers, mouse_pos, new_alpha_value);

    if (clicked_color) {
        interaction.interacted             = true;
        interaction.interacted_marker_type = gradient::MarkerType::Color;
    }
    if (clicked_alpha) {
        interaction.interacted             = true;
        interaction.interacted_marker_type = gradient::MarkerType::Alpha;
    }

    interaction.color_marker_double_clicked = show_markers && m_color_track.isDoubleClickedMarker(mouse_pos);
    interaction.alpha_marker_double_clicked = show_alpha && m_alpha_track.isDoubleClickedMarker(mouse_pos);

    // GPU テクスチャを最新化して描画
    auto* srv = texture_cache.getOrRender("editor:" + label, grad, dsize.x, dsize.y, force_redraw);
    ImGui::SetCursorScreenPos(gradient_cursor);
    ImGui::Image(reinterpret_cast<ImTextureID>(srv), gradient_region_size);
    const ImVec2 img_p0 = ImGui::GetItemRectMin();
    const ImVec2 img_p1 = ImGui::GetItemRectMax();
    const ImU32 border  = ImGui::ColorConvertFloat4ToU32(ImGui::GetStyle().Colors[ImGuiCol_Border]);
    draw_list->AddRect(img_p0, img_p1, border, 0.0f, 1.0f, 0);

    if (show_markers) {
        ImGui::InvisibleButton("markers_draw_region", color_region_size);
    }

    return interaction;
}

bool drawGradientButton(
    const std::string& label,
    const ImVec2& display_size,
    const gradient::Gradient& grad,
    rendering::GradientTextureCache& texture_cache)
{
    const ImVec2 dsize(ImMax(1.0f, display_size.x), ImMax(1.0f, display_size.y));
    ImVec2 gradient_size(dsize.x - ImGui::GetStyle().FramePadding.x * 2.0f,
                         dsize.y - ImGui::GetStyle().FramePadding.y * 2.0f);
    gradient_size = ImVec2(ImMax(1.0f, gradient_size.x), ImMax(1.0f, gradient_size.y));

    auto* srv = texture_cache.getOrRender("btn:" + label, grad, gradient_size.x, gradient_size.y);
    return ImGui::ImageButton(label.c_str(), reinterpret_cast<ImTextureID>(srv), gradient_size);
}

}  // namespace ui
