#pragma once

#include "aviutl2/config_service.h"
#include "aviutl2_sdk/plugin2.h"
#include "imgui.h"

namespace ui {

bool renderColorPickerPopup(
    const char* popup_id,
    ImVec4& current_color,
    const ImVec4& previous_color,
    const PALETTE_INFO& palette_info,
    const aviutl2::ConfigService& config);

}  // namespace ui
