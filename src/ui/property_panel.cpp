#include "ui/property_panel.h"

#include <algorithm>

#include "gradient/gradient_types.h"
#include "imgui.h"
#include "ui/widgets/imgui_utils.h"
#include "utils/str_conv.h"

namespace ui {
namespace {

constexpr float ITEM_NAME_BUTTON_WIDTH_SCALE = 5.0f;

void renderLabelColumn(const char* child_id, std::initializer_list<const wchar_t*> labels, const aviutl2::ConfigService& config)
{
    const auto count    = static_cast<float>(labels.size());
    const float height  = ImGui::GetFrameHeight() * count + ImGui::GetStyle().ItemSpacing.y * (count - 1.0f);
    const float label_w = ImGui::GetFrameHeight() * ITEM_NAME_BUTTON_WIDTH_SCALE;

    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_SeparatorHovered, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_SeparatorActive, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

    ImGui::BeginChild(child_id, ImVec2(label_w, height), ImGuiChildFlags_ResizeX, ImGuiWindowFlags_NoScrollbar);
    {
        const ImVec2 size(ImGui::GetWindowSize().x, ImGui::GetFrameHeight());
        const auto& btn_col = ImGui::GetStyle().Colors[ImGuiCol_Button];
        ImGui::PushStyleColor(ImGuiCol_Button, btn_col);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, btn_col);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, btn_col);
        for (const wchar_t* label : labels) {
            ImGui::Button(config.tr(label).c_str(), size);
        }
        ImGui::PopStyleColor(3);
    }
    ImGui::EndChild();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

PropertyPanelResult renderColorProperties(gradient::Gradient& grad, const aviutl2::ConfigService& config)
{
    PropertyPanelResult result{};
    constexpr ImGuiSliderFlags slider_flags = ImGuiSliderFlags_AlwaysClamp;

    renderLabelColumn("##color_item_labels", {L"色", L"位置", L"中間点", L"ぼかし幅", L"色空間", L"補間経路"}, config);

    ImGui::SameLine();
    ImGui::BeginGroup();
    {
        const gradient::Color4 selected_color = grad.color_markers.getSelectedMarkerValue();
        float col[4]                          = {selected_color.r, selected_color.g, selected_color.b, selected_color.a};
        const float width                     = ImGui::GetContentRegionAvail().x;
        const float btn_sz                    = ImGui::GetFrameHeight();

        ImGui::SetNextItemWidth(width - ImGui::GetStyle().ItemInnerSpacing.x - btn_sz);
        const bool click_edit = ImGui::ColorEdit4("##selected_color", col, ImGuiColorEditFlags_NoSmallPreview);
        const ImVec4 new_col(col[0], col[1], col[2], col[3]);
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        const bool click_btn = ImGui::ColorButton("##marker_color_button", new_col, ImGuiColorEditFlags_NoTooltip);

        if (click_edit) {
            grad.color_markers.setSelectedMarkerValue(imgui_utils::toColor4(new_col));
            result.modified = true;
        }
        if (click_btn) {
            result.open_color_picker = true;
        }

        ImGui::SetNextItemWidth(width);
        float pos = grad.color_markers.getSelectedMarkerPosition() * 100.0f;
        if (ImGui::DragFloat("##marker_pos", &pos, 1.0f, 0.0f, 100.0f, "%.2f", slider_flags)) {
            grad.color_markers.setSelectedMarkerPosition(pos / 100.0f);
            result.modified = true;
        }

        ImGui::SetNextItemWidth(width);
        float mid = grad.color_markers.getSelectedMidpointRatio() * 100.0f;
        if (ImGui::DragFloat("##midpoint_ratio", &mid, 1.0f, 0.0f, 100.0f, "%.2f", slider_flags)) {
            grad.color_markers.setSelectedMidpointRatio(mid / 100.0f);
            result.modified = true;
        }

        ImGui::SetNextItemWidth(width);
        float blur = grad.blur_width * 100.0f;
        if (ImGui::DragFloat("##blur_width", &blur, 1.0f, 0.0f, 100.0f, "%.0f", slider_flags)) {
            grad.blur_width = blur / 100.0f;
            result.modified = true;
        }

        ImGui::SetNextItemWidth(width);
        const auto cs_index = static_cast<size_t>(
            std::clamp(grad.color_space, 0, static_cast<int32_t>(gradient::COLOR_SPACE_NAMES.size()) - 1));
        if (ImGui::BeginCombo("##color_space", gradient::COLOR_SPACE_NAMES[cs_index])) {
            for (size_t i = 0; i < gradient::COLOR_SPACE_NAMES.size(); ++i) {
                if (ImGui::Selectable(gradient::COLOR_SPACE_NAMES[i], cs_index == i)) {
                    grad.color_space = static_cast<int32_t>(i);
                    result.modified  = true;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(width);
        const auto id_index = static_cast<size_t>(
            std::clamp(grad.interp_dir, 0, static_cast<int32_t>(gradient::INTERP_DIR_NAMES.size()) - 1));
        const std::string cur_interp_label =
            config.tr(str_conv::multiByteToWideChar(gradient::INTERP_DIR_NAMES[id_index]));
        if (ImGui::BeginCombo("##interp_dir", cur_interp_label.c_str())) {
            for (size_t i = 0; i < gradient::INTERP_DIR_NAMES.size(); ++i) {
                const std::string label = config.tr(str_conv::multiByteToWideChar(gradient::INTERP_DIR_NAMES[i]));
                if (ImGui::Selectable(label.c_str(), id_index == i)) {
                    grad.interp_dir = static_cast<int32_t>(i);
                    result.modified = true;
                }
            }
            ImGui::EndCombo();
        }
    }
    ImGui::EndGroup();

    return result;
}

PropertyPanelResult renderAlphaProperties(gradient::Gradient& grad, const aviutl2::ConfigService& config)
{
    PropertyPanelResult result{};
    constexpr ImGuiSliderFlags slider_flags = ImGuiSliderFlags_AlwaysClamp;

    renderLabelColumn("##alpha_item_labels", {L"アルファ値", L"位置", L"中間点", L"ぼかし幅"}, config);

    ImGui::SameLine();
    ImGui::BeginGroup();
    {
        const float width = ImGui::GetContentRegionAvail().x;

        ImGui::SetNextItemWidth(width);
        float value = grad.alpha_markers.getSelectedMarkerValue().a * 100.0f;
        if (ImGui::DragFloat("##alpha_marker_value", &value, 1.0f, 0.0f, 100.0f, "%.2f", slider_flags)) {
            grad.alpha_markers.setSelectedMarkerValue(gradient::Color4{0.0f, 0.0f, 0.0f, value / 100.0f});
            result.modified = true;
        }

        ImGui::SetNextItemWidth(width);
        float pos = grad.alpha_markers.getSelectedMarkerPosition() * 100.0f;
        if (ImGui::DragFloat("##alpha_marker_pos", &pos, 1.0f, 0.0f, 100.0f, "%.2f", slider_flags)) {
            grad.alpha_markers.setSelectedMarkerPosition(pos / 100.0f);
            result.modified = true;
        }

        ImGui::SetNextItemWidth(width);
        float midpoint = grad.alpha_markers.getSelectedMidpointRatio() * 100.0f;
        if (ImGui::DragFloat("##alpha_marker_midpoint", &midpoint, 1.0f, 0.0f, 100.0f, "%.2f", slider_flags)) {
            grad.alpha_markers.setSelectedMidpointRatio(midpoint / 100.0f);
            result.modified = true;
        }

        ImGui::SetNextItemWidth(width);
        float blur = grad.alpha_blur_width * 100.0f;
        if (ImGui::DragFloat("##alpha_blur_width", &blur, 1.0f, 0.0f, 100.0f, "%.0f", slider_flags)) {
            grad.alpha_blur_width = blur / 100.0f;
            result.modified       = true;
        }
    }
    ImGui::EndGroup();

    return result;
}

}  // namespace

PropertyPanelResult renderPropertyPanel(
    gradient::Gradient& grad,
    const aviutl2::ConfigService& config,
    std::optional<gradient::MarkerType> force_select_tab)
{
    PropertyPanelResult result{};
    bool draw_color_panel = false;

    if (ImGui::BeginTabBar("##PropertyEditorTabBar", ImGuiTabBarFlags_None)) {
        ImGuiTabItemFlags color_flag = ImGuiTabItemFlags_None;
        ImGuiTabItemFlags alpha_flag = ImGuiTabItemFlags_None;
        if (force_select_tab.has_value()) {
            if (*force_select_tab == gradient::MarkerType::Color) {
                color_flag = ImGuiTabItemFlags_SetSelected;
            } else {
                alpha_flag = ImGuiTabItemFlags_SetSelected;
            }
        }

        if (ImGui::BeginTabItem(config.tr(L"色設定").c_str(), nullptr, color_flag)) {
            draw_color_panel = true;
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(config.tr(L"アルファ設定").c_str(), nullptr, alpha_flag)) {
            result = renderAlphaProperties(grad, config);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    // 内部でカラーピッカーポップアップの起動フラグを返すためタブ外で描画
    if (draw_color_panel) {
        result = renderColorProperties(grad, config);
    }

    return result;
}

}  // namespace ui
