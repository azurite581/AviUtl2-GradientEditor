#include "ui/popups/about_popup.h"

namespace ui {

void renderAboutPopup(
    const char* popup_name,
    const PluginMetaInfo& plugin_info,
    const aviutl2::ConfigService& config,
    ImGuiWindowFlags flags)
{
    if (ImGui::BeginPopupModal(popup_name, nullptr, flags)) {
        ImGui::Text("%s v%s", plugin_info.name.c_str(), plugin_info.version.c_str());

        ImGui::Separator();
        ImGui::Text("(c) 2026 %s", plugin_info.author.c_str());

        ImGui::TextLinkOpenURL("Wiki", "https://github.com/azurite581/AviUtl2-GradientEditor/wiki");
        ImGui::SameLine();
        ImGui::TextLinkOpenURL("GitHub", "https://github.com/azurite581/AviUtl2-GradientEditor");

        constexpr float ITEM_SPACING_SCALE_Y = 0.25f;
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));
        if (ImGui::Button(config.tr(L"閉じる").c_str())) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

}  // namespace ui
