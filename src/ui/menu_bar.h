#pragma once

#include <functional>

#include "gradient/gradient.h"
#include "gradient/preset_store.h"
#include "ui/ui_context.h"

namespace ui {

struct WindowVisibility {
    bool preset_window  = false;
    bool history_window = false;
};

struct MenuBarActions {
    bool open_ui_settings = false;
    bool open_about       = false;
    bool categories_added = false;
};

MenuBarActions renderMainMenuBar(
    const UiContext& ctx,
    gradient::PresetStore& preset_store,
    const gradient::Gradient& current_gradient,
    WindowVisibility& visibility);

}  // namespace ui
