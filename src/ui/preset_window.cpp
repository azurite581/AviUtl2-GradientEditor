#include "ui/preset_window.h"

#include <algorithm>
#include <ranges>

#include "assets/icon_resources.h"
#include "codecs/grd_codec.h"
#include "gradient/grd_converter.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include "platform/file_dialog.h"
#include "ui/widgets/gradient_editor_widget.h"
#include "ui/widgets/imgui_utils.h"

namespace ui {

void PresetWindow::init(const UiContext& ctx, const gradient::PresetStore& store)
{
    m_ctx = ctx;
    reloadCategories(store);

    m_selected_category_index = std::clamp(
        store.data().selected_category,
        0,
        static_cast<int32_t>(m_categories.size()) - 1);
    m_selected_category_name = m_categories[static_cast<size_t>(m_selected_category_index)];
    m_old_category_name      = m_selected_category_name;
}

void PresetWindow::reloadCategories(const gradient::PresetStore& store)
{
    m_categories = store.getUniqueCategories();
    if (m_categories.empty()) {
        m_categories.push_back(gradient::PresetStore::DEFAULT_CATEGORY);
    }
    m_selected_category_index = std::clamp(
        m_selected_category_index,
        0,
        static_cast<int32_t>(m_categories.size()) - 1);
    m_selected_category_name = m_categories[static_cast<size_t>(m_selected_category_index)];
}

void PresetWindow::selectLastCategory()
{
    if (!m_categories.empty()) {
        m_selected_category_index = static_cast<int32_t>(m_categories.size()) - 1;
        m_selected_category_name  = m_categories[static_cast<size_t>(m_selected_category_index)];
    }
}

void PresetWindow::saveSelectedCategory(gradient::PresetStore& store)
{
    store.data().selected_category = m_selected_category_index;
    if (auto res = store.save(); !res && m_ctx.logger) {
        m_ctx.logger->error("{}", res.error());
    }
}

void PresetWindow::exportPresetsToGrd(const std::vector<gradient::GradientPreset>& presets) const
{
    auto dialog = platform::saveGrdFile(m_ctx.host_hwnd);
    if (dialog.result == platform::FileDialogResult::Error) {
        if (m_ctx.logger) m_ctx.logger->error(L"{}", std::get<std::wstring>(dialog.value));
        return;
    }
    if (dialog.result != platform::FileDialogResult::Okay) {
        return;
    }

    const auto& path    = std::get<std::filesystem::path>(dialog.value);
    const auto grd_data = gradient::presetsToGrd(presets);
    if (!grd_data) {
        if (m_ctx.logger) m_ctx.logger->error("{}", grd_data.error());
        return;
    }

    if (const auto res = grd::writeGRD(grd_data.value(), path); !res) {
        if (m_ctx.logger) m_ctx.logger->error("{}", res.error());
        return;
    }
    if (m_ctx.logger) {
        m_ctx.logger->log("Successfully exported GRD file: {}", path.string());
    }
}

std::optional<gradient::Gradient> PresetWindow::render(gradient::PresetStore& store, const gradient::Gradient& active_gradient)
{
    std::optional<gradient::Gradient> clicked_gradient;

    constexpr ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;
    const bool visible                      = ImGui::Begin((m_ctx.config->tr(L"プリセット") + "###preset_window").c_str(), nullptr, window_flags);
    if (visible) {
        if (renderCategorySelector()) {
            ImGui::OpenPopup("preset_category_editor");
        }
        renderCategoryEditorPopup(store);

        renderPresetToolbar(store, active_gradient);
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

        clicked_gradient = renderPresetList(store);
    }
    ImGui::End();

    return clicked_gradient;
}

bool PresetWindow::renderCategorySelector()
{
    bool open_popup            = false;
    const float item_spacing_x = ImGui::GetStyle().ItemSpacing.x * 0.5f;

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(item_spacing_x, 0.0f));
    if (ImGui::BeginTable("##align_table1", 3)) {
        const std::string text = m_ctx.config->tr(L"カテゴリー");
        const float text_width = ImGui::CalcTextSize(text.c_str()).x;
        ImGui::TableSetupColumn("##text", ImGuiTableColumnFlags_WidthFixed, text_width);
        ImGui::TableSetupColumn("##combo", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("##button", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text.c_str());

        ImGui::TableNextColumn();
        const char* preview = m_categories[static_cast<size_t>(m_selected_category_index)].c_str();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##category_combo", preview, 0)) {
            for (int32_t i = 0; i < static_cast<int32_t>(m_categories.size()); ++i) {
                const bool is_selected = (m_selected_category_index == i);
                if (ImGui::Selectable(m_categories[static_cast<size_t>(i)].c_str(), is_selected)) {
                    m_selected_category_index = i;
                }
                if (is_selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        m_selected_category_name = m_categories[static_cast<size_t>(m_selected_category_index)];

        ImGui::TableNextColumn();
        open_popup = imgui_utils::squareIconButton(*m_ctx.svg_icons, IDR_ICON_MENU, "##category_menu");
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay)) {
            ImGui::SetTooltip("%s", m_ctx.config->tr(L"カテゴリーを編集").c_str());
        }

        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
    return open_popup;
}

void PresetWindow::renderCategoryEditorPopup(gradient::PresetStore& store)
{
    auto& icons                 = *m_ctx.svg_icons;
    const auto& cfg             = *m_ctx.config;
    const std::string hint      = cfg.tr(L"カテゴリーを検索または作成");
    const float hint_width      = ImGui::GetFontSize() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(hint.c_str()).x;
    const float popup_min_width = hint_width + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().WindowPadding.x * 2.0f;

    ImGui::SetNextWindowSize({popup_min_width, 0.0f});
    ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y);

    if (ImGui::BeginPopup("preset_category_editor")) {
        ImGui::TextUnformatted(cfg.tr(L"カテゴリーを編集").c_str());
        ImGui::SameLine();
        imgui_utils::helpMarker(icons, IDR_ICON_HELP, cfg.tr(L"カテゴリーをドラッグで並び替え、右クリックからメニューを表示して編集できます").c_str());
        ImGui::Separator();

        static ImGuiTextFilter filter;
        static int32_t selected_index = -1;
        if (ImGui::IsWindowAppearing()) {
            filter.Clear();
            selected_index = -1;
        }

        imgui_utils::drawSvgIconAlignedToFrame(icons, IDR_ICON_SEARCH, ImGuiCol_TextDisabled);
        ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::PushItemFlag(ImGuiItemFlags_NoNavDefaultFocus, true);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##filter", hint.c_str(), filter.InputBuf, IM_COUNTOF(filter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll)) {
            filter.Build();
        }
        ImGui::PopItemFlag();

        const std::string input_text = filter.InputBuf;

        // 並び替え中の1フレームID競合を許容
        ImGui::PushItemFlag(ImGuiItemFlags_AllowDuplicateId, true);

        int32_t swap_a = -1;
        int32_t swap_b = -1;
        for (int32_t j = 0; j < static_cast<int32_t>(m_categories.size()); ++j) {
            const std::string& category = m_categories[static_cast<size_t>(j)];
            if (!filter.PassFilter(category.c_str())) continue;

            const std::string item_id = "##cat_" + category;
            imgui_utils::iconSelectable(icons, {IDR_ICON_DRAG_INDICATOR, IDR_ICON_FOLDER}, category.c_str(), item_id.c_str(),
                                        selected_index == j, ImGuiSelectableFlags_NoAutoClosePopups);

            if (ImGui::IsItemActive() && !ImGui::IsItemHovered()) {
                const int32_t j_next = j + (ImGui::GetMouseDragDelta(0).y < 0.0f ? -1 : 1);
                if (j_next >= 0 && j_next < static_cast<int32_t>(m_categories.size())) {
                    swap_a = j;
                    swap_b = j_next;
                    ImGui::ResetMouseDragDelta();
                }
            }

            static std::string editing_name;
            static bool contains_same = false;
            if (ImGui::BeginPopupContextItem()) {
                selected_index = j;
                if (ImGui::IsWindowAppearing()) {
                    editing_name        = m_categories[static_cast<size_t>(j)];
                    m_old_category_name = editing_name;
                    contains_same       = false;
                }

                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(cfg.tr(L"名前を変更").c_str());
                ImGui::SameLine();

                constexpr ImGuiInputTextFlags input_flags = ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_AutoSelectAll;
                if (ImGui::InputText("##edit", &editing_name, input_flags)) {
                    contains_same = store.containsCategory(editing_name);
                }
                ImGui::SameLine();

                const bool disable_save = contains_same || editing_name.empty();
                if (disable_save) ImGui::BeginDisabled();
                const bool save_clicked = ImGui::Button(cfg.tr(L"保存").c_str());
                if (disable_save) ImGui::EndDisabled();

                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
                    if (editing_name.empty()) {
                        ImGui::SetTooltip("%s", cfg.tr(L"カテゴリ名が空です").c_str());
                    } else if (contains_same) {
                        ImGui::SetTooltip("%s", cfg.tr(L"すでに同じ名前のカテゴリが存在します").c_str());
                    }
                }

                const bool commit_edit = (!disable_save && ImGui::IsItemDeactivatedAfterEdit() && ImGui::IsKeyPressed(ImGuiKey_Enter)) || save_clicked;
                if (commit_edit && !store.containsCategory(editing_name)) {
                    m_categories[static_cast<size_t>(j)] = editing_name;
                    if (auto r = store.setCategories(m_categories); !r && m_ctx.logger) m_ctx.logger->error("{}", r.error());
                    if (auto r = store.replaceCategoryNameInPresets(m_old_category_name, editing_name); !r && m_ctx.logger) {
                        m_ctx.logger->error("{}", r.error());
                    } else {
                        reloadCategories(store);
                    }
                    m_old_category_name = editing_name;
                    contains_same       = false;
                }

                if (ImGui::BeginMenu(cfg.tr(L"プリセットをまとめて移動").c_str())) {
                    ImGui::TextUnformatted(cfg.tr(L"移動先").c_str());
                    ImGui::Separator();
                    for (const auto& c : m_categories) {
                        if (c == m_old_category_name) continue;
                        if (ImGui::MenuItem(c.c_str())) {
                            if (auto r = store.replaceCategoryNameInPresets(m_old_category_name, c); !r && m_ctx.logger) {
                                m_ctx.logger->error("{}", r.error());
                            }
                        }
                    }
                    ImGui::EndMenu();
                }

                const bool only_one_category = m_categories.size() <= 1;
                if (only_one_category) ImGui::BeginDisabled();
                if (ImGui::BeginMenu(cfg.tr(L"削除").c_str())) {
                    auto adjustIndexBeforeDelete = [&]() {
                        for (int32_t idx = 0; idx < static_cast<int32_t>(m_categories.size()); ++idx) {
                            if (m_categories[static_cast<size_t>(idx)] == m_old_category_name) {
                                if (idx != 0 && m_selected_category_index >= idx) {
                                    --m_selected_category_index;
                                }
                                break;
                            }
                        }
                    };

                    const bool is_default_category = (m_old_category_name == gradient::PresetStore::DEFAULT_CATEGORY);
                    const bool has_presets         = !store.getPresetsInCategory(m_old_category_name).empty();
                    const bool disable_delete_only = is_default_category && has_presets;

                    if (disable_delete_only) ImGui::BeginDisabled();
                    if (ImGui::MenuItem(cfg.tr(L"カテゴリのみ").c_str())) {
                        adjustIndexBeforeDelete();
                        if (has_presets) {
                            if (auto r = store.addCategory(gradient::PresetStore::DEFAULT_CATEGORY); !r && m_ctx.logger) m_ctx.logger->error("{}", r.error());
                            if (auto r = store.replaceCategoryNameInPresets(m_old_category_name, gradient::PresetStore::DEFAULT_CATEGORY); !r && m_ctx.logger) m_ctx.logger->error("{}", r.error());
                        }
                        if (auto r = store.deleteOnlyCategory(m_old_category_name); !r && m_ctx.logger) {
                            m_ctx.logger->error("{}", r.error());
                        } else {
                            reloadCategories(store);
                        }
                    }
                    if (disable_delete_only) ImGui::EndDisabled();

                    if (ImGui::MenuItem(cfg.tr(L"プリセットごと").c_str())) {
                        adjustIndexBeforeDelete();
                        if (auto r = store.deleteCategoryAndPresets(m_old_category_name); !r && m_ctx.logger) {
                            m_ctx.logger->error("{}", r.error());
                        } else {
                            reloadCategories(store);
                        }
                    }
                    ImGui::EndMenu();
                }
                if (only_one_category) ImGui::EndDisabled();

                if (ImGui::MenuItem(cfg.tr(L"出力").c_str())) {
                    exportPresetsToGrd(store.getPresetsInCategory(editing_name));
                }

                if (ImGui::Button(cfg.tr(L"閉じる").c_str())) {
                    contains_same  = false;
                    selected_index = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }

        if (swap_a != -1 && swap_b != -1) {
            std::swap(m_categories[static_cast<size_t>(swap_a)], m_categories[static_cast<size_t>(swap_b)]);
            if (auto r = store.swapCategory(static_cast<uint32_t>(swap_a), static_cast<uint32_t>(swap_b)); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            }
        }

        const bool exist_same_name = std::ranges::contains(m_categories, input_text);
        if (!exist_same_name && !input_text.empty()) {
            if (imgui_utils::iconSelectable(icons, {IDR_ICON_ADD}, input_text.c_str(), "##add_category")) {
                if (auto r = store.addCategory(input_text); !r && m_ctx.logger) {
                    m_ctx.logger->error("{}", r.error());
                } else {
                    reloadCategories(store);
                }
                ImGui::CloseCurrentPopup();
            }
        }

        ImGui::PopItemFlag();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

void PresetWindow::renderPresetToolbar(gradient::PresetStore& store, const gradient::Gradient& active_gradient)
{
    const auto& cfg            = *m_ctx.config;
    const float item_spacing_x = ImGui::GetStyle().ItemSpacing.x * 0.5f;

    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(item_spacing_x, 0.0f));
    if (ImGui::BeginTable("##align_table2", 5)) {
        const std::string label = cfg.tr(L"プリセット名") + ":";
        ImGui::TableSetupColumn("##text1", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize(label.c_str()).x);
        ImGui::TableSetupColumn("##text2", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("##button1", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
        ImGui::TableSetupColumn("##button2", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
        ImGui::TableSetupColumn("##button3", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label.c_str());

        ImGui::TableNextColumn();
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(m_preset_name.c_str());

        const bool no_selection = (m_selected_preset_index < 0 ||
                                   static_cast<size_t>(m_selected_preset_index) >= store.data().presets.size());

        // 名前変更ボタン
        ImGui::TableNextColumn();
        if (no_selection) ImGui::BeginDisabled();
        if (imgui_utils::squareIconButton(*m_ctx.svg_icons, IDR_ICON_EDIT, "##edit_name")) {
            ImGui::OpenPopup((cfg.tr(L"名前を変更") + "###edit_name_popup").c_str());
        }
        if (no_selection) ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", cfg.tr(no_selection ? L"プリセットが未選択です" : L"名前を変更").c_str());
        }
        renderRenamePresetModal(store);

        // 上書き保存ボタン
        ImGui::TableNextColumn();
        if (no_selection) ImGui::BeginDisabled();
        if (imgui_utils::squareIconButton(*m_ctx.svg_icons, IDR_ICON_SAVE, "##overwrite")) {
            ImGui::OpenPopup((cfg.tr(L"上書き保存") + "###overwrite_confirmation").c_str());
        }
        if (no_selection) ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", cfg.tr(no_selection ? L"プリセットが未選択です" : L"上書き保存").c_str());
        }
        renderOverwritePresetModal(store, active_gradient);

        // 新規保存ボタン
        ImGui::TableNextColumn();
        if (imgui_utils::squareIconButton(*m_ctx.svg_icons, IDR_ICON_SAVE_AS, "##save_as")) {
            ImGui::OpenPopup((cfg.tr(L"新規保存") + "###save_as_confirmation").c_str());
        }
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", cfg.tr(L"新規保存").c_str());
        }
        renderSaveAsPresetModal(store, active_gradient);

        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
}

void PresetWindow::renderRenamePresetModal(gradient::PresetStore& store)
{
    const auto& cfg                  = *m_ctx.config;
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
    const ImVec2 center              = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal((cfg.tr(L"名前を変更") + "###edit_name_popup").c_str(), nullptr, flags)) {
        static std::string original_name;
        static std::string input_name;
        if (ImGui::IsWindowAppearing() && m_selected_preset_index >= 0 &&
            static_cast<size_t>(m_selected_preset_index) < store.data().presets.size()) {
            original_name = store.data().presets[static_cast<size_t>(m_selected_preset_index)].name;
            input_name    = original_name;
        }

        ImGui::TextUnformatted(cfg.tr(L"元の名前").c_str());
        ImGui::SameLine();
        ImGui::Text(": \"%s\"", original_name.c_str());
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

        ImGui::InputTextWithHint("##preset_name", original_name.c_str(), &input_name,
                                 ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_AutoSelectAll);
        const bool is_empty   = input_name.empty();
        const bool is_dup     = store.containsPresetName(input_name);
        const bool cant_apply = is_empty || is_dup;

        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));
        imgui_utils::alignForWidth(MODAL_WINDOW_WIDTH * 2.0f + ImGui::GetStyle().ItemSpacing.x, 0.5f);

        if (ImGui::Button((cfg.tr(L"キャンセル") + "###cancel").c_str(), ImVec2(MODAL_WINDOW_WIDTH, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();

        if (cant_apply) ImGui::BeginDisabled();
        if (ImGui::Button((cfg.tr(L"上書き") + "###overwrite").c_str(), ImVec2(MODAL_WINDOW_WIDTH, 0.0f))) {
            const auto idx = static_cast<uint32_t>(m_selected_preset_index);
            if (auto r = store.overwritePreset(store.data().presets[idx], idx, input_name, m_selected_category_name); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            } else {
                reloadCategories(store);
            }
            m_preset_name = input_name;
            ImGui::CloseCurrentPopup();
        }
        if (cant_apply) ImGui::EndDisabled();

        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
            if (is_empty) {
                ImGui::SetTooltip("%s", cfg.tr(L"プリセット名が空です").c_str());
            } else if (is_dup) {
                ImGui::SetTooltip("%s", cfg.tr(L"すでに同じ名前のプリセットが存在します").c_str());
            }
        }
        ImGui::EndPopup();
    }
}

void PresetWindow::renderOverwritePresetModal(gradient::PresetStore& store, const gradient::Gradient& active_gradient)
{
    const auto& cfg                  = *m_ctx.config;
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
    const ImVec2 center              = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal((cfg.tr(L"上書き保存") + "###overwrite_confirmation").c_str(), nullptr, flags)) {
        static std::string original_name;
        if (ImGui::IsWindowAppearing() && m_selected_preset_index >= 0 &&
            static_cast<size_t>(m_selected_preset_index) < store.data().presets.size()) {
            original_name = store.data().presets[static_cast<size_t>(m_selected_preset_index)].name;
        }

        ImGui::Text(cfg.tr(L"選択中のプリセット \"%s\" を現在のグラデーションで上書きしますか?").c_str(), original_name.c_str());
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

        const float button_width = ImGui::GetFrameHeight() * 4.0f;
        imgui_utils::alignForWidth(button_width * 2.0f + ImGui::GetStyle().ItemSpacing.x, 0.5f);

        if (ImGui::Button((cfg.tr(L"キャンセル") + "###cancel").c_str(), ImVec2(button_width, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();

        if (ImGui::Button((cfg.tr(L"上書き保存") + "###overwrite").c_str(), ImVec2(button_width, 0.0f))) {
            auto preset = gradient::PresetStore::gradientToPreset(active_gradient);
            if (auto r = store.overwritePreset(std::move(preset), static_cast<uint32_t>(m_selected_preset_index), original_name, m_selected_category_name); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            } else {
                reloadCategories(store);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void PresetWindow::renderSaveAsPresetModal(gradient::PresetStore& store, const gradient::Gradient& active_gradient)
{
    const auto& cfg                  = *m_ctx.config;
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
    const ImVec2 center              = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal((cfg.tr(L"新規保存") + "###save_as_confirmation").c_str(), nullptr, flags)) {
        static std::string input_name;
        if (ImGui::IsWindowAppearing()) {
            input_name = m_preset_name;
        }

        ImGui::InputTextWithHint("##preset_name", cfg.tr(L"プリセット名").c_str(), &input_name,
                                 ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_AutoSelectAll);
        const bool is_empty  = input_name.empty();
        const bool is_dup    = store.containsPresetName(input_name);
        const bool cant_save = is_empty || is_dup;

        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

        const float button_width = ImGui::GetFrameHeight() * 4.0f;
        imgui_utils::alignForWidth(button_width * 2.0f + ImGui::GetStyle().ItemSpacing.x, 0.5f);

        if (ImGui::Button((cfg.tr(L"キャンセル") + "###cancel").c_str(), ImVec2(button_width, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();

        if (cant_save) ImGui::BeginDisabled(true);
        if (ImGui::Button((cfg.tr(L"保存") + "###save").c_str(), ImVec2(button_width, 0.0f))) {
            auto preset = gradient::PresetStore::gradientToPreset(active_gradient);
            if (auto r = store.addPreset(std::move(preset), input_name, m_selected_category_name); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            } else {
                reloadCategories(store);
                m_selected_preset_index = static_cast<int32_t>(store.data().presets.size()) - 1;
            }
            m_preset_name = input_name;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        if (cant_save) ImGui::EndDisabled();

        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
            if (is_empty) {
                ImGui::SetTooltip("%s", cfg.tr(L"プリセット名が空です").c_str());
            } else if (is_dup) {
                ImGui::SetTooltip("%s", cfg.tr(L"すでに同じ名前のプリセットが存在します").c_str());
            }
        }
        ImGui::EndPopup();
    }
}

std::optional<gradient::Gradient> PresetWindow::renderPresetList(gradient::PresetStore& store)
{
    std::optional<gradient::Gradient> clicked_gradient;
    bool open_delete_modal = false;

    const auto& cfg = *m_ctx.config;
    ImVec2 gradient_size(ImMax(1.0f, ImGui::GetContentRegionAvail().x),
                         ImMax(1.0f, ImGui::GetFrameHeight() * PRESET_GRADIENT_HEIGHT));

    auto& presets = store.data().presets;
    for (size_t i = 0; i < presets.size(); ++i) {
        auto& preset = presets[i];
        if (preset.category != m_selected_category_name) continue;

        ImGui::PushID(static_cast<int32_t>(i));
        gradient::Gradient grad = gradient::PresetStore::presetToGradient(preset);

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FrameBorderSize, ImGui::GetStyle().FrameBorderSize));
        ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, 0.0f);

        if (drawGradientButton(preset.name, gradient_size, grad, *m_ctx.texture_cache)) {
            m_selected_preset_index = static_cast<int32_t>(i);
            m_preset_name           = preset.name;
            clicked_gradient        = grad;
        }
        ImGui::PopStyleVar(2);

        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNone)) {
            ImGui::SetTooltip("%s", preset.name.c_str());
        }

        // 右クリックメニュー
        bool open_category_popup = false;
        static std::string input_preset_name;
        static bool contains_same = false;
        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::IsWindowAppearing()) {
                input_preset_name = preset.name;
                contains_same     = false;
            }

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(cfg.tr(L"名前を変更").c_str());
            ImGui::SameLine();

            constexpr ImGuiInputTextFlags input_flags = ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_AutoSelectAll;
            if (ImGui::InputText("##edit", &input_preset_name, input_flags)) {
                contains_same = store.containsPresetName(input_preset_name);
            }
            ImGui::SameLine();

            const bool cant_save = contains_same || input_preset_name.empty();
            if (cant_save) ImGui::BeginDisabled();
            const bool save_clicked = ImGui::Button(cfg.tr(L"保存").c_str());
            if (cant_save) ImGui::EndDisabled();

            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay | ImGuiHoveredFlags_AllowWhenDisabled)) {
                if (input_preset_name.empty()) {
                    ImGui::SetTooltip("%s", cfg.tr(L"プリセット名が空です").c_str());
                } else if (contains_same) {
                    ImGui::SetTooltip("%s", cfg.tr(L"すでに同じ名前のプリセットが存在します").c_str());
                }
            }

            if ((!cant_save && ImGui::IsItemDeactivatedAfterEdit() && ImGui::IsKeyPressed(ImGuiKey_Enter)) || save_clicked) {
                if (auto r = store.renamePreset(static_cast<uint32_t>(i), input_preset_name); !r && m_ctx.logger) {
                    m_ctx.logger->error("{}", r.error());
                }
                if (static_cast<int32_t>(i) == m_selected_preset_index) {
                    m_preset_name = input_preset_name;
                }
                ImGui::CloseCurrentPopup();
            }

            if (ImGui::Selectable(cfg.tr(L"カテゴリーを変更").c_str())) {
                open_category_popup = true;
                ImGui::CloseCurrentPopup();
            }

            if (ImGui::Selectable(cfg.tr(L"出力").c_str())) {
                exportPresetsToGrd({preset});
            }

            if (ImGui::Selectable(cfg.tr(L"削除").c_str())) {
                open_delete_modal = true;
                m_delete_index    = static_cast<uint32_t>(i);
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (open_category_popup) {
            ImGui::OpenPopup("preset_category_selector");
        }
        renderMovePresetCategoryPopup(store, static_cast<uint32_t>(i));

        // ドラッグ&ドロップ並び替え
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
            uint32_t idx_u32 = static_cast<uint32_t>(i);
            ImGui::SetDragDropPayload("GRADIENT_PRESET", &idx_u32, sizeof(uint32_t));
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("GRADIENT_PRESET")) {
                IM_ASSERT(payload->DataSize == sizeof(uint32_t));
                const uint32_t target_index  = static_cast<uint32_t>(i);
                const uint32_t payload_index = *static_cast<const uint32_t*>(payload->Data);
                if (target_index != payload_index && payload_index < presets.size()) {
                    if (auto r = store.swapPreset(target_index, payload_index); !r && m_ctx.logger) {
                        m_ctx.logger->error("{}", r.error());
                    }
                    if (m_selected_preset_index == static_cast<int32_t>(target_index)) {
                        m_selected_preset_index = static_cast<int32_t>(payload_index);
                    } else if (m_selected_preset_index == static_cast<int32_t>(payload_index)) {
                        m_selected_preset_index = static_cast<int32_t>(target_index);
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }

        ImGui::PopID();
    }

    if (open_delete_modal) {
        ImGui::OpenPopup((cfg.tr(L"削除") + "###delete_confirmation").c_str());
    }
    renderDeletePresetModal(store);

    return clicked_gradient;
}

void PresetWindow::renderMovePresetCategoryPopup(gradient::PresetStore& store, uint32_t preset_index)
{
    auto& icons            = *m_ctx.svg_icons;
    const auto& cfg        = *m_ctx.config;
    const std::string hint = cfg.tr(L"カテゴリーを検索または作成");
    const float hint_width = ImGui::GetFontSize() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(hint.c_str()).x;
    const float min_width  = hint_width + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().WindowPadding.x * 2.0f;

    ImGui::SetNextWindowSize({min_width, 0.0f});
    if (!ImGui::BeginPopup("preset_category_selector")) {
        return;
    }

    ImGui::TextUnformatted(cfg.tr(L"カテゴリーを変更").c_str());
    ImGui::SameLine();
    imgui_utils::helpMarker(icons, IDR_ICON_HELP, cfg.tr(L"カテゴリーをクリックしてプリセットを移動します").c_str());
    ImGui::Separator();

    static ImGuiTextFilter filter;
    if (ImGui::IsWindowAppearing()) {
        filter.Clear();
    }

    ImGui::PushItemFlag(ImGuiItemFlags_AllowDuplicateId, true);
    imgui_utils::drawSvgIconAlignedToFrame(icons, IDR_ICON_SEARCH, ImGuiCol_TextDisabled);
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNavDefaultFocus, true);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##filter", hint.c_str(), filter.InputBuf, IM_COUNTOF(filter.InputBuf), ImGuiInputTextFlags_EscapeClearsAll)) {
        filter.Build();
    }
    ImGui::PopItemFlag();

    const std::string input_text = filter.InputBuf;
    const std::string move_text  = cfg.tr(L"移動");

    for (const auto& category : m_categories) {
        if (category == m_selected_category_name) continue;
        if (!filter.PassFilter(category.c_str())) continue;

        const std::string item_id = "##move_cat_" + category;
        if (imgui_utils::iconSelectable(icons, {IDR_ICON_FOLDER}, category.c_str(), item_id.c_str(), false, ImGuiSelectableFlags_NoAutoClosePopups)) {
            if (auto r = store.changePresetCategory(preset_index, category); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            } else {
                reloadCategories(store);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        ImGui::SetCursorPosX(
            ImGui::GetCursorPosX() +
            ImMax(0.0f, ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(move_text.c_str()).x - ImGui::GetStyle().WindowPadding.x));
        ImGui::TextUnformatted(move_text.c_str());
    }

    const bool exist_same = std::ranges::contains(m_categories, input_text);
    if (!exist_same && !input_text.empty()) {
        ImGui::SetNextItemAllowOverlap();
        if (imgui_utils::iconSelectable(icons, {IDR_ICON_ADD}, input_text.c_str(), "##add_and_move_cat")) {
            if (auto r = store.addCategory(input_text); !r && m_ctx.logger) m_ctx.logger->error("{}", r.error());
            if (auto r = store.changePresetCategory(preset_index, input_text); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            } else {
                reloadCategories(store);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        ImGui::SetCursorPosX(
            ImGui::GetCursorPosX() +
            ImMax(0.0f, ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(move_text.c_str()).x - ImGui::GetStyle().WindowPadding.x));
        ImGui::TextUnformatted(move_text.c_str());
    }

    ImGui::PopItemFlag();
    ImGui::EndPopup();
}

void PresetWindow::renderDeletePresetModal(gradient::PresetStore& store)
{
    const auto& cfg                  = *m_ctx.config;
    const ImVec2 center              = ImGui::GetMainViewport()->GetCenter();
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal((cfg.tr(L"削除") + "###delete_confirmation").c_str(), nullptr, flags)) {
        const std::string target_name =
            (m_delete_index < store.data().presets.size()) ? store.data().presets[m_delete_index].name : "";
        ImGui::Text(cfg.tr(L"プリセット \"%s\" を削除しますか?").c_str(), target_name.c_str());

        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetFrameHeight() * ITEM_SPACING_SCALE_Y));

        imgui_utils::alignForWidth(MODAL_WINDOW_WIDTH * 2.0f + ImGui::GetStyle().ItemSpacing.x, 0.5f);

        if (ImGui::Button((cfg.tr(L"はい") + "###yes").c_str(), ImVec2(MODAL_WINDOW_WIDTH, 0.0f))) {
            if (auto r = store.deletePreset(m_delete_index); !r && m_ctx.logger) {
                m_ctx.logger->error("{}", r.error());
            } else if (m_selected_preset_index == static_cast<int32_t>(m_delete_index)) {
                m_selected_preset_index = -1;
                m_preset_name.clear();
            } else if (m_selected_preset_index > static_cast<int32_t>(m_delete_index)) {
                --m_selected_preset_index;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button((cfg.tr(L"いいえ") + "###no").c_str(), ImVec2(MODAL_WINDOW_WIDTH, 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

}  // namespace ui
