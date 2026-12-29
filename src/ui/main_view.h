#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>

#include "aviutl2/script_bridge.h"
#include "gradient/gradient.h"
#include "gradient/history_store.h"
#include "gradient/preset_store.h"
#include "ui/history_window.h"
#include "ui/menu_bar.h"
#include "ui/preset_window.h"
#include "ui/ui_context.h"
#include "ui/widgets/gradient_editor_widget.h"
#include "ui/widgets/imgui_utils.h"

namespace ui {

class MainView {
public:
    explicit MainView(UiContext ctx);

    void render();
    void saveStateOnExit();

    void setWindowVisibility(const WindowVisibility& visibility) noexcept { m_visibility = visibility; }
    [[nodiscard]] WindowVisibility getWindowVisibility() const noexcept { return m_visibility; }

    void onChangeFocusObject();

private:
    static constexpr const wchar_t* CONFIG_FOLDER_NAME = L"GradientEditorPreset";
    static constexpr const wchar_t* PRESET_FILE_NAME   = L"gradient_editor_preset.json";
    static constexpr const wchar_t* HISTORY_FILE_NAME  = L"gradient_editor_history.json";
    static constexpr const char* COLOR_PICKER_POPUP_ID = "color_picker_popup";

    struct Scale {
        struct Relative {
            static constexpr float GRADIENT_HEIGHT         = 1.5f;
            static constexpr float GRADIENT_MARGIN_Y       = 0.25f;
            static constexpr float GRADIENT_MARKER_WIDTH   = 0.5f;
            static constexpr float GRADIENT_MARKER_HEIGHT  = 0.5f;
            static constexpr float GRADIENT_MIDPOINT_WIDTH = 0.5f;
            static constexpr float EFFECT_INDEX_SPIN_WIDTH = 4.0f;
        };

        struct Absolute {
            static constexpr float PRESET_WINDOW_RATIO = 0.35f;
        };
    };

    struct MarkerToolbarActions {
        bool reset                     = false;
        bool select_back               = false;
        bool select_next               = false;
        bool distribute                = false;
        bool distribute_with_midpoints = false;
        bool reset_midpoints           = false;
        bool reverse                   = false;
        bool remove                    = false;
    };

    MarkerToolbarActions renderMarkerToolbar(const char* id_prefix) const;
    void openColorPickerPopup();
    void renderGradientEditorSection(bool applied_from_side_window);

    UiContext m_ctx;
    gradient::Gradient m_gradient;
    gradient::PresetStore m_preset_store;
    gradient::HistoryStore m_history_store;
    aviutl2::ScriptBridge m_script_bridge;

    GradientEditorWidget m_editor_widget;
    PresetWindow m_preset_window;
    HistoryWindow m_history_window;
    WindowVisibility m_visibility;

    uint32_t m_effect_name_index     = 0;
    int32_t m_effect_index           = 0;
    int32_t m_target_move_index      = 0;
    OBJECT_LAYER_FRAME m_layer_frame = {0, 0, 0};
    PALETTE_INFO m_palette_info{};

    bool m_apply                         = false;
    bool m_prev_apply                    = false;
    bool m_effect_added                  = false;
    bool m_object_created                = false;
    OBJECT_HANDLE m_created_focus_object = nullptr;
    bool m_is_initialized                = false;
    bool m_redraw                        = false;

    std::atomic<bool> m_force_update_obj_info                    = false;
    std::atomic<bool> m_force_reset_effect_index                 = false;
    std::atomic<imgui_utils::ForceState> m_force_apply_state_off = imgui_utils::ForceState::None;

    ImVec4 m_popup_current_color{1.0f, 1.0f, 1.0f, 1.0f};
    ImVec4 m_popup_previous_color{1.0f, 1.0f, 1.0f, 1.0f};
    float m_popup_alpha_percent = 100.0f;
};

}  // namespace ui
