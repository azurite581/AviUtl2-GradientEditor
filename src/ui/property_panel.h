#pragma once

#include <optional>

#include "aviutl2/config_service.h"
#include "gradient/gradient.h"
#include "gradient/gradient_types.h"

namespace ui {

struct PropertyPanelResult {
    bool modified          = false;
    bool open_color_picker = false;
};

PropertyPanelResult renderPropertyPanel(
    gradient::Gradient& gradient,
    const aviutl2::ConfigService& config,
    std::optional<gradient::MarkerType> force_select_tab = std::nullopt);

}  // namespace ui
