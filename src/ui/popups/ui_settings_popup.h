#pragma once

#include <cstdint>

#include "aviutl2/config_service.h"
#include "imgui.h"

namespace ui {

void renderUISettingsPopup(
    const char* popup_name,
    uint32_t* out_ui_scale,
    const aviutl2::ConfigService& config,
    ImGuiWindowFlags flags = 0);

}  // namespace ui
