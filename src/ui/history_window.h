#pragma once

#include <optional>

#include "gradient/gradient.h"
#include "gradient/history_store.h"
#include "ui/ui_context.h"

namespace ui {

class HistoryWindow {
public:
    void init(const UiContext& ctx) { m_ctx = ctx; }
    std::optional<gradient::Gradient> render(gradient::HistoryStore& store);

private:
    static constexpr float PRESET_GRADIENT_HEIGHT = 1.25f;
    static constexpr float ITEM_SPACING_SCALE_Y   = 0.25f;

    UiContext m_ctx{};
};

}  // namespace ui
