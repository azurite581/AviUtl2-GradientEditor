#include "ui/history_window.h"

#include "assets/icon_resources.h"
#include "imgui.h"
#include "ui/widgets/gradient_editor_widget.h"
#include "ui/widgets/imgui_utils.h"

namespace ui {

std::optional<gradient::Gradient> HistoryWindow::render(gradient::HistoryStore& store)
{
    std::optional<gradient::Gradient> selected;
    const auto& cfg = *m_ctx.config;

    constexpr ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;
    const bool visible                      = ImGui::Begin((cfg.tr(L"履歴") + "###history_window").c_str(), nullptr, window_flags);
    if (visible) {
        imgui_utils::alignForWidth(ImGui::GetFrameHeight(), 1.0f);
        if (imgui_utils::squareIconButton(*m_ctx.svg_icons, IDR_ICON_DELETE_HISTORY, "##delete_history")) {
            ImGui::OpenPopup((cfg.tr(L"すべての履歴を削除") + "###delete_history").c_str());
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", cfg.tr(L"すべての履歴を削除").c_str());
        }

        // 履歴削除確認ポップアップ
        constexpr ImGuiWindowFlags modal_flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
        const ImVec2 center                    = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal((cfg.tr(L"すべての履歴を削除") + "###delete_history").c_str(), nullptr, modal_flags)) {
            ImGui::TextUnformatted(cfg.tr(L"すべての履歴を削除しますか?").c_str());
            ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

            const float button_width = ImGui::GetFrameHeight() * 4.0f;
            imgui_utils::alignForWidth(button_width * 2.0f + ImGui::GetStyle().ItemSpacing.x, 0.5f);

            if (ImGui::Button((cfg.tr(L"キャンセル") + "###cancel").c_str(), ImVec2(button_width, 0.0f))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetItemDefaultFocus();
            ImGui::SameLine();

            if (ImGui::Button((cfg.tr(L"削除") + "###delete_history").c_str(), ImVec2(button_width, 0.0f))) {
                if (auto r = store.clear(); !r && m_ctx.logger) {
                    m_ctx.logger->error("{}", r.error());
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        const auto& entries = store.entries();
        if (!entries.empty()) {
            const ImVec2 button_size(
                ImMax(1.0f, ImGui::GetContentRegionAvail().x),
                ImMax(1.0f, ImGui::GetFrameHeight() * PRESET_GRADIENT_HEIGHT));

            for (int32_t i = static_cast<int32_t>(entries.size()) - 1; i >= 0; --i) {
                const auto& entry = entries[static_cast<size_t>(i)];

                ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, 0.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FrameBorderSize, ImGui::GetStyle().FrameBorderSize));

                if (drawGradientButton(entry.name, button_size, entry.gradient, *m_ctx.texture_cache)) {
                    selected = entry.gradient;
                }
                ImGui::PopStyleVar(2);

                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNone)) {
                    ImGui::SetTooltip("%s", entry.name.c_str());
                }
            }
        }
    }
    ImGui::End();

    return selected;
}

}  // namespace ui
