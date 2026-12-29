#pragma once

#include "aviutl2/config_service.h"
#include "imgui.h"
#include "ui/ui_context.h"

namespace ui {

void renderAboutPopup(
    const char* popup_name,
    const PluginMetaInfo& plugin_info,
    const aviutl2::ConfigService& config,
    ImGuiWindowFlags flags = 0);

}  // namespace ui
