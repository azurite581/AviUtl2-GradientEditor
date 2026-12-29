#include "ui/popups/ui_settings_popup.h"

#include <algorithm>

namespace ui {

void renderUISettingsPopup(
    const char* popup_name,
    uint32_t* out_ui_scale,
    const aviutl2::ConfigService& config,
    ImGuiWindowFlags flags)
{
    static float old_font_scale_main = ImGui::GetStyle().FontScaleMain;
    static float font_scale_main     = old_font_scale_main;

    if (ImGui::BeginPopupModal(popup_name, nullptr, flags)) {
        if (ImGui::IsWindowAppearing()) {
            old_font_scale_main = ImGui::GetStyle().FontScaleMain;
            font_scale_main     = old_font_scale_main;
        }

        constexpr float ITEM_SPACING_SCALE_Y = 0.25f;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(config.tr(L"UI のサイズ").c_str());
        ImGui::SameLine();

        int32_t font_scale = static_cast<int32_t>(font_scale_main * 100.0f + 0.5f);
        if (ImGui::DragInt("##ui_size", &font_scale, 1.0f, 50, 400, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
            font_scale_main                 = std::clamp(font_scale, 50, 400) / 100.0f;
            ImGui::GetStyle().FontScaleMain = font_scale_main;
        }

        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

        const float button_width          = ImGui::GetFrameHeight() * 4.0f;
        const float combined_button_width = button_width * 2.0f + ImGui::GetStyle().ItemSpacing.x;
        const float avail                 = ImGui::GetContentRegionAvail().x;
        const float off                   = (avail - combined_button_width) * 0.5f;
        if (off > 0.0f) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + off);

        if (ImGui::Button(config.tr(L"キャンセル").c_str(), ImVec2(button_width, 0.0f))) {
            font_scale_main                 = old_font_scale_main;
            ImGui::GetStyle().FontScaleMain = old_font_scale_main;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button(config.tr(L"OK").c_str(), ImVec2(button_width, 0.0f))) {
            if (out_ui_scale) {
                *out_ui_scale = static_cast<uint32_t>(font_scale_main * 100.0f + 0.5f);
            }
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

}  // namespace ui
