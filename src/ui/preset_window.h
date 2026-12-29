#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "gradient/gradient.h"
#include "gradient/preset_store.h"
#include "ui/ui_context.h"

namespace ui {

class PresetWindow {
public:
    void init(const UiContext& ctx, const gradient::PresetStore& store);
    std::optional<gradient::Gradient> render(gradient::PresetStore& store, const gradient::Gradient& active_gradient);

    void reloadCategories(const gradient::PresetStore& store);
    void selectLastCategory();
    void saveSelectedCategory(gradient::PresetStore& store);

private:
    static constexpr float MODAL_WINDOW_WIDTH     = 120.0f;
    static constexpr float PRESET_GRADIENT_HEIGHT = 1.25f;
    static constexpr float ITEM_SPACING_SCALE_Y   = 0.25f;

    bool renderCategorySelector();
    void renderCategoryEditorPopup(gradient::PresetStore& store);
    void renderPresetToolbar(gradient::PresetStore& store, const gradient::Gradient& active_gradient);
    void renderRenamePresetModal(gradient::PresetStore& store);
    void renderOverwritePresetModal(gradient::PresetStore& store, const gradient::Gradient& active_gradient);
    void renderSaveAsPresetModal(gradient::PresetStore& store, const gradient::Gradient& active_gradient);
    std::optional<gradient::Gradient> renderPresetList(gradient::PresetStore& store);
    void renderMovePresetCategoryPopup(gradient::PresetStore& store, uint32_t preset_index);
    void renderDeletePresetModal(gradient::PresetStore& store);

    void exportPresetsToGrd(const std::vector<gradient::GradientPreset>& presets) const;

    UiContext m_ctx{};
    std::vector<std::string> m_categories;
    int32_t m_selected_category_index = 0;
    std::string m_selected_category_name;
    std::string m_old_category_name;

    std::string m_preset_name;
    int32_t m_selected_preset_index = -1;
    uint32_t m_delete_index         = 0;
};

}  // namespace ui
