#include "ui/main_view.h"

#include <algorithm>
#include <filesystem>
#include <vector>

#include "assets/icon_resources.h"
#include "gradient/gradient_types.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/popups/about_popup.h"
#include "ui/popups/color_picker_popup.h"
#include "ui/popups/ui_settings_popup.h"
#include "ui/property_panel.h"
#include "utils/str_conv.h"

namespace ui {

MainView::MainView(UiContext ctx)
    : m_ctx{std::move(ctx)}, m_script_bridge{m_ctx.logger}
{
    const std::filesystem::path config_folder = m_ctx.config->getAppDataPath() / L"Plugin" / CONFIG_FOLDER_NAME;
    if (!std::filesystem::exists(config_folder) || !std::filesystem::is_directory(config_folder)) {
        std::filesystem::create_directories(config_folder);
    }

    if (auto res = m_preset_store.initializeAndLoad(config_folder / PRESET_FILE_NAME); !res && m_ctx.logger) {
        m_ctx.logger->error("{}", res.error());
    }

    if (auto res = m_history_store.initializeAndLoad(config_folder / HISTORY_FILE_NAME); !res && m_ctx.logger) {
        m_ctx.logger->error("{}", res.error());
    }

    if (!m_history_store.empty()) {
        m_gradient = m_history_store.latest().gradient;
    }

    m_preset_window.init(m_ctx, m_preset_store);
    m_history_window.init(m_ctx);
    m_script_bridge.syncSnapshot(m_gradient);
}

void MainView::render()
{
    // ドッキングスペース構築
    const ImGuiID dockspace_id = ImGui::GetID("dockspace");
    ImGuiViewport* viewport    = ImGui::GetMainViewport();

    if (ImGui::DockBuilderGetNode(dockspace_id) == nullptr) {
        ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspace_id, viewport->Size);
        ImGuiID dock_id_right = 0;
        ImGuiID dock_id_main  = dockspace_id;
        ImGui::DockBuilderSplitNode(dock_id_main, ImGuiDir_Right, Scale::Absolute::PRESET_WINDOW_RATIO, &dock_id_right, &dock_id_main);
        ImGui::DockBuilderDockWindow("###gradient_editor_window", dock_id_main);
        ImGui::DockBuilderDockWindow("###preset_window", dock_id_right);
        ImGui::DockBuilderDockWindow("###history_window", dock_id_right);
        ImGui::DockBuilderFinish(dockspace_id);
    }
    ImGui::DockSpaceOverViewport(dockspace_id, viewport, ImGuiDockNodeFlags_PassthruCentralNode);

    constexpr ImGuiWindowFlags window_flags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_MenuBar;
    static ImGuiWindowClass main_window_class;
    main_window_class.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoTabBar;
    ImGui::SetNextWindowClass(&main_window_class);

    const bool editor_visible = ImGui::Begin("###gradient_editor_window", nullptr, window_flags);
    if (editor_visible) {
        const auto& cfg                  = *m_ctx.config;
        const std::string settings_popup = cfg.tr(L"UI の設定") + "###style_settings";
        const std::string about_popup    = cfg.tr(L"情報") + "###plugin_info";

        const auto menu_actions = renderMainMenuBar(m_ctx, m_preset_store, m_gradient, m_visibility);
        if (menu_actions.categories_added) {
            m_preset_window.reloadCategories(m_preset_store);
            m_preset_window.selectLastCategory();
        }
        if (menu_actions.open_ui_settings) ImGui::OpenPopup(settings_popup.c_str());
        if (menu_actions.open_about) ImGui::OpenPopup(about_popup.c_str());

        constexpr ImGuiWindowFlags modal_flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove;
        const ImVec2 center                    = ImGui::GetMainViewport()->GetCenter();

        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        renderUISettingsPopup(settings_popup.c_str(), m_ctx.ui_scale, cfg, modal_flags);

        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        renderAboutPopup(about_popup.c_str(), m_ctx.plugin_info, cfg, modal_flags);

        // サイドウィンドウ（プリセット / 履歴）
        static ImGuiWindowClass side_window_class;
        side_window_class.DockNodeFlagsOverrideSet =
            ImGuiDockNodeFlags_NoCloseButton | ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoUndocking;

        bool applied_from_side_window = false;
        if (m_visibility.preset_window) {
            ImGui::SetNextWindowClass(&side_window_class);
            if (auto chosen = m_preset_window.render(m_preset_store, m_gradient)) {
                m_history_store.push(m_gradient);
                m_gradient               = std::move(*chosen);
                applied_from_side_window = true;
                m_redraw                 = true;
            }
        }

        if (m_visibility.history_window) {
            ImGui::SetNextWindowClass(&side_window_class);
            if (auto chosen = m_history_window.render(m_history_store)) {
                m_gradient               = std::move(*chosen);
                applied_from_side_window = true;
                m_redraw                 = true;
            }
        }

        if (m_visibility.preset_window && !m_is_initialized) {
            ImGui::SetWindowFocus("###preset_window");
        }

        renderGradientEditorSection(applied_from_side_window);
    }
    ImGui::End();

    m_is_initialized = true;
}

MainView::MarkerToolbarActions MainView::renderMarkerToolbar(const char* id_prefix) const
{
    MarkerToolbarActions actions{};
    auto& icons              = *m_ctx.svg_icons;
    const auto& cfg          = *m_ctx.config;
    const float frame_height = ImGui::GetFrameHeight();
    const std::string pfx    = id_prefix;

    actions.reset = imgui_utils::squareIconButton(icons, IDR_ICON_SYNC, "##" + pfx + "_reset");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"マーカーをリセット").c_str());
    ImGui::SameLine();

    constexpr int32_t right_icon_num = 7;
    const float right_width          = frame_height * right_icon_num + ImGui::GetStyle().ItemSpacing.x * (right_icon_num - 2);
    imgui_utils::alignForWidth(right_width, 1.0f);

    actions.select_back = imgui_utils::squareIconButton(icons, IDR_ICON_ARROW_BACK_2, "##" + pfx + "_back");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"前のマーカーを選択").c_str());
    ImGui::SameLine(0.0f, 0.0f);

    actions.select_next = imgui_utils::squareIconButton(icons, IDR_ICON_PLAY_ARROW, "##" + pfx + "_next");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"次のマーカーを選択").c_str());
    ImGui::SameLine();

    actions.distribute = imgui_utils::squareIconButton(icons, IDR_ICON_ARROW_RANGE, "##" + pfx + "_distribute");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"マーカーを等間隔に配置").c_str());
    ImGui::SameLine();

    actions.distribute_with_midpoints = imgui_utils::squareIconButton(icons, IDR_ICON_FORMAT_LETTER_SPACING, "##" + pfx + "_distribute_both");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"マーカーと中間点を等間隔に配置").c_str());
    ImGui::SameLine();

    actions.reset_midpoints = imgui_utils::squareIconButton(icons, IDR_ICON_STAT_0, "##" + pfx + "_reset_midpoints");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"すべての中間点を中央に再配置").c_str());
    ImGui::SameLine();

    actions.reverse = imgui_utils::squareIconButton(icons, IDR_ICON_SWITCH_LEFT, "##" + pfx + "_reverse");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"マーカーを反転").c_str());
    ImGui::SameLine();

    actions.remove = imgui_utils::squareIconButton(icons, IDR_ICON_DELETE, "##" + pfx + "_delete");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"選択中のマーカーを削除").c_str());

    return actions;
}

void MainView::openColorPickerPopup()
{
    if (m_ctx.project_loaded && m_ctx.project_loaded->load()) {
        m_script_bridge.fetchPaletteInfo(m_ctx.edit_handle, m_palette_info);
    }
    m_popup_previous_color = m_popup_current_color;
    m_popup_current_color  = imgui_utils::toImVec4(m_gradient.color_markers.getSelectedMarkerValue());
    ImGui::OpenPopup(COLOR_PICKER_POPUP_ID);
}

void MainView::renderGradientEditorSection(bool applied_from_side_window)
{
    const auto& cfg          = *m_ctx.config;
    const float frame_height = ImGui::GetFrameHeight();

    // 対象スクリプト選択
    static const std::vector<std::string> effect_names = []() {
        std::vector<std::string> res;
        for (const wchar_t* name : aviutl2::ScriptBridge::EFFECT_NAMES) {
            res.push_back(str_conv::wideCharToMultiByte(name));
        }
        return res;
    }();

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(cfg.tr(L"対象").c_str());
    ImGui::SameLine();
    if (ImGui::BeginCombo("##スクリプト", effect_names[m_effect_name_index].c_str(), ImGuiComboFlags_WidthFitPreview)) {
        for (uint32_t i = 0; i < static_cast<uint32_t>(effect_names.size()); ++i) {
            if (ImGui::Selectable(effect_names[i].c_str(), m_effect_name_index == i)) {
                m_effect_name_index = i;
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"編集対象のスクリプト名").c_str());

    // エフェクトインデックス
    if (m_force_reset_effect_index.exchange(false)) {
        m_effect_index = 0;
    }
    bool is_changed_effect_index = false;
    ImGui::SameLine();
    ImGui::PushItemWidth(frame_height * Scale::Relative::EFFECT_INDEX_SPIN_WIDTH);
    if (imgui_utils::spinInt("##effect_index", &m_effect_index)) {
        is_changed_effect_index = true;
        const int32_t count     = m_script_bridge.countFocusObjectEffect(m_ctx.edit_handle, m_effect_name_index);
        m_effect_index          = std::clamp(m_effect_index, 0, count == 0 ? 0 : count - 1);
    }
    ImGui::PopItemWidth();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"編集対象のスクリプトのインデックス").c_str());

    // 新規オブジェクト作成
    if (ImGui::Button(cfg.tr(L"新規").c_str())) {
        if (OBJECT_HANDLE created_obj = m_script_bridge.createGradientObject(m_ctx.edit_handle, m_effect_name_index)) {
            m_created_focus_object = created_obj;
            m_effect_index         = 0;
            m_object_created       = true;
            m_force_update_obj_info.store(true);
        }
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"現在フレームにオブジェクトを作成").c_str());

    // 反映トグルボタン
    ImGui::SameLine();
    bool apply_just_enabled                   = false;
    imgui_utils::ForceState force_apply_state = m_force_apply_state_off.exchange(imgui_utils::ForceState::None);
    if (m_object_created || m_effect_added) {
        force_apply_state = imgui_utils::ForceState::ForceOn;
        m_effect_added    = false;
    }
    imgui_utils::pushToggleButton(cfg.tr(L"反映").c_str(), &m_apply, &force_apply_state);
    if (m_prev_apply != m_apply) {
        if (m_apply) {
            apply_just_enabled = true;
        } else {
            m_created_focus_object = nullptr;
        }
        m_prev_apply = m_apply;
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"スクリプトへ値を反映").c_str());

    // 読込ボタン
    ImGui::SameLine(0.0f, 0.0f);
    const bool load_clicked = ImGui::Button(cfg.tr(L"読込").c_str()) && !m_apply;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"スクリプトから値を読み込む").c_str());

    // 選択オブジェクト再読込
    ImGui::SameLine();
    const bool update_obj_pressed = imgui_utils::squareIconButton(*m_ctx.svg_icons, IDR_ICON_REFRESH, "##update_obj_info");
    if (update_obj_pressed || m_force_update_obj_info.exchange(false)) {
        if (auto lf = m_script_bridge.getFocusObjectLayerFrame(m_ctx.edit_handle)) {
            m_layer_frame = *lf;
        }
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", cfg.tr(L"選択オブジェクトの再読み込み").c_str());

    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::Text((cfg.tr(L"レイヤー") + "=%d, " + cfg.tr(L"フレーム") + "=[%d - %d]").c_str(),
                m_layer_frame.layer + 1, m_layer_frame.start + 1, m_layer_frame.end + 1);

    // アルファマーカーツールバー
    const auto alpha_actions = renderMarkerToolbar("alpha");

    if (apply_just_enabled || (m_apply && update_obj_pressed)) {
        const auto res = m_script_bridge.ensureEffectOnFocusObject(m_ctx.edit_handle, m_effect_name_index, m_apply);
        if (res.layer_frame) m_layer_frame = *res.layer_frame;
        if (res.effect_added) m_effect_added = true;
    }

    // グラデーションエディターウィジェット本体
    ImGui::Dummy(ImVec2(0.0f, frame_height * Scale::Relative::GRADIENT_MARGIN_Y));

    GradientEditorConfig editor_config{};
    editor_config.max_marker_count = gradient::MAX_MARKER_COUNT;
    editor_config.marker_size      = {frame_height * Scale::Relative::GRADIENT_MARKER_WIDTH, frame_height * Scale::Relative::GRADIENT_MARKER_HEIGHT};
    editor_config.midpoint_size    = {frame_height * Scale::Relative::GRADIENT_MIDPOINT_WIDTH, frame_height * Scale::Relative::GRADIENT_MIDPOINT_WIDTH};

    const auto interaction = m_editor_widget.draw(
        "gradient",
        ImVec2(std::clamp(ImGui::GetContentRegionAvail().x, 1.0f, 4096.0f), frame_height * Scale::Relative::GRADIENT_HEIGHT),
        m_gradient,
        *m_ctx.texture_cache,
        m_redraw,
        GradientEditorFlags_AlphaMarker,
        editor_config);
    m_redraw = false;

    ImGui::Dummy(ImVec2(0.0f, frame_height * Scale::Relative::GRADIENT_MARGIN_Y));

    // カラーピッカー・アルファスライダーポップアップ
    if (interaction.color_marker_double_clicked) {
        openColorPickerPopup();
    }
    if (renderColorPickerPopup(COLOR_PICKER_POPUP_ID, m_popup_current_color, m_popup_previous_color, m_palette_info, cfg)) {
        m_gradient.color_markers.setSelectedMarkerValue(imgui_utils::toColor4(m_popup_current_color));
        m_redraw = true;
    }

    if (interaction.alpha_marker_double_clicked) {
        m_popup_alpha_percent = m_gradient.alpha_markers.getSelectedMarkerValue().a * 100.0f;
        ImGui::OpenPopup("alpha_slider_popup");
    }
    if (ImGui::BeginPopup("alpha_slider_popup")) {
        if (ImGui::DragFloat("##alpha_value", &m_popup_alpha_percent, 1.0f, 0.0f, 100.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
            const float alpha = std::clamp(m_popup_alpha_percent, 0.0f, 100.0f);
            m_gradient.alpha_markers.setSelectedMarkerValue(gradient::Color4{0.0f, 0.0f, 0.0f, alpha / 100.0f});
            m_redraw = true;
        }
        ImGui::EndPopup();
    }

    // カラーマーカーツールバー
    const auto color_actions = renderMarkerToolbar("color");

    std::optional<gradient::MarkerType> switch_tab;
    if (interaction.interacted) {
        switch_tab = interaction.interacted_marker_type;
    }

    // カラーマーカー操作の適用
    if (color_actions.reset) {
        m_history_store.push(m_gradient);
        m_gradient.resetColorToDefault();
        if (auto r = m_history_store.save(); !r && m_ctx.logger) m_ctx.logger->error("{}", r.error());
        m_redraw = true;
    }
    if (color_actions.select_back) {
        m_gradient.color_markers.selectBackMarker();
        switch_tab = gradient::MarkerType::Color;
    }
    if (color_actions.select_next) {
        m_gradient.color_markers.selectNextMarker();
        switch_tab = gradient::MarkerType::Color;
    }
    if (color_actions.distribute) {
        m_gradient.color_markers.distributeMarkersEvenly();
        m_redraw = true;
    }
    if (color_actions.distribute_with_midpoints) {
        m_gradient.color_markers.distributeMarkersAndMidpointsEvenly();
        m_redraw = true;
    }
    if (color_actions.reset_midpoints) {
        m_gradient.color_markers.resetMidpoints();
        m_redraw = true;
    }
    if (color_actions.reverse) {
        m_gradient.color_markers.reverseMarkers();
        m_redraw = true;
    }
    if (color_actions.remove) {
        m_gradient.color_markers.deleteSelectedMarker();
        m_redraw = true;
    }

    // アルファマーカー操作の適用
    if (alpha_actions.reset) {
        m_history_store.push(m_gradient);
        m_gradient.resetAlphaToDefault();
        if (auto r = m_history_store.save(); !r && m_ctx.logger) m_ctx.logger->error("{}", r.error());
        m_redraw = true;
    }
    if (alpha_actions.select_back) {
        m_gradient.alpha_markers.selectBackMarker();
        switch_tab = gradient::MarkerType::Alpha;
    }
    if (alpha_actions.select_next) {
        m_gradient.alpha_markers.selectNextMarker();
        switch_tab = gradient::MarkerType::Alpha;
    }
    if (alpha_actions.distribute) {
        m_gradient.alpha_markers.distributeMarkersEvenly();
        m_redraw = true;
    }
    if (alpha_actions.distribute_with_midpoints) {
        m_gradient.alpha_markers.distributeMarkersAndMidpointsEvenly();
        m_redraw = true;
    }
    if (alpha_actions.reset_midpoints) {
        m_gradient.alpha_markers.resetMidpoints();
        m_redraw = true;
    }
    if (alpha_actions.reverse) {
        m_gradient.alpha_markers.reverseMarkers();
        m_redraw = true;
    }
    if (alpha_actions.remove) {
        m_gradient.alpha_markers.deleteSelectedMarker();
        m_redraw = true;
    }

    // プロパティエディタ（色設定 / アルファ設定）
    const auto prop_res = renderPropertyPanel(m_gradient, cfg, switch_tab);
    if (prop_res.modified) {
        m_redraw = true;
    }
    if (prop_res.open_color_picker) {
        openColorPickerPopup();
    }

    // スクリプトからの読み込み
    if (load_clicked) {
        m_history_store.push(m_gradient);
        if (m_script_bridge.loadFromFocusObject(m_ctx.edit_handle, m_gradient, m_effect_name_index, m_effect_index, m_target_move_index)) {
            m_script_bridge.syncSnapshot(m_gradient);
            m_redraw = true;
        }
    }

    // 変更検知とスクリプトへの反映
    m_script_bridge.updateSnapshot(m_gradient);

    const bool force_apply =
        apply_just_enabled ||
        m_object_created ||
        (m_apply && (applied_from_side_window ||
                     update_obj_pressed ||
                     is_changed_effect_index));

    if (force_apply || (m_apply && m_script_bridge.hasChanged())) {
        m_script_bridge.applyToFocusObject(m_ctx.edit_handle, m_gradient, m_effect_name_index, m_effect_index, m_target_move_index);
    }
    m_object_created = false;
}

void MainView::saveStateOnExit()
{
    m_history_store.push(m_gradient);
    if (auto r = m_history_store.save(); !r && m_ctx.logger) {
        m_ctx.logger->error("{}", r.error());
    }
    m_preset_window.saveSelectedCategory(m_preset_store);
}

void MainView::onChangeFocusObject()
{
    m_force_update_obj_info.store(true);

    if (m_created_focus_object != nullptr) {
        const OBJECT_HANDLE current = m_script_bridge.getFocusObject(m_ctx.edit_handle);
        if (current == m_created_focus_object) {
            return;
        }
        m_created_focus_object = nullptr;
    }

    m_force_apply_state_off.store(imgui_utils::ForceState::ForceOff);
    m_force_reset_effect_index.store(true);
}

}  // namespace ui
