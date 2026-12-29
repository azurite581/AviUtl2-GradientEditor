#include "ui/popups/color_picker_popup.h"

namespace ui {

bool renderColorPickerPopup(
    const char* popup_id,
    ImVec4& current_color,
    const ImVec4& previous_color,
    const PALETTE_INFO& palette_info,
    const aviutl2::ConfigService& config)
{
    bool changed = false;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 2.0f));
    ImGui::PushStyleVarX(ImGuiStyleVar_ItemInnerSpacing, 2.0f);

    if (ImGui::BeginPopup(popup_id)) {
        changed |= ImGui::ColorPicker4(
            "##marker_color_picker",
            reinterpret_cast<float*>(&current_color),
            ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoSmallPreview | ImGuiColorEditFlags_AlphaBar);
        ImGui::SameLine();

        ImGui::BeginGroup();
        {
            ImGui::TextUnformatted(config.tr(L"現在の色").c_str());
            constexpr ImGuiColorEditFlags color_button_flags = ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_AlphaPreviewHalf;
            const ImVec2 color_button_size(ImGui::GetFrameHeight() * 2.5f, ImGui::GetFrameHeight() * 1.75f);
            changed |= ImGui::ColorButton("##current_color", current_color, color_button_flags, color_button_size);

            const ImVec2 space_y(0.0f, ImGui::GetFrameHeight() * 0.25f);
            ImGui::Dummy(space_y);
            ImGui::TextUnformatted(config.tr(L"以前の色").c_str());
            if (ImGui::ColorButton("##previous_color", previous_color, color_button_flags, color_button_size)) {
                changed       = true;
                current_color = previous_color;
            }

            // AviUtl2 パレット
            ImGui::Dummy(space_y);
            auto normColor = [](unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
                return ImVec4{r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f};
            };
            const ImVec2 palette_button_size(ImGui::GetFrameHeight() * 0.8f, ImGui::GetFrameHeight() * 0.8f);
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.0f, 0.0f});
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
            for (int i = 0; i < IM_COUNTOF(palette_info.color); ++i) {
                ImGui::PushID(i);
                if ((i % 8) != 0) {
                    ImGui::SameLine(0.0f, 0.0f);
                }
                constexpr ImGuiColorEditFlags palette_button_flags =
                    ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoTooltip;
                const auto& c = palette_info.color[i];
                if (ImGui::ColorButton("##palette", normColor(c.r, c.g, c.b, c.a), palette_button_flags, palette_button_size)) {
                    current_color = normColor(c.r, c.g, c.b, c.a);
                    changed       = true;
                }
                ImGui::PopID();
            }
            ImGui::PopStyleVar(2);

            ImGui::Dummy(space_y);
            const ImVec2 button_sz(ImGui::GetFrameHeight() * 4.0f, ImGui::GetFrameHeight());
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            ImGui::Dummy(ImVec2(0.0f, avail.y - ImGui::GetFrameHeightWithSpacing()));
            const float off = avail.x - button_sz.x;
            if (off > 0.0f) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + off);
            if (ImGui::Button(config.tr(L"閉じる").c_str(), button_sz)) {
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndGroup();

        ImGui::EndPopup();
    }

    ImGui::PopStyleVar(2);
    return changed;
}

}  // namespace ui
