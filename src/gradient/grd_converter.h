#pragma once

#include <expected>
#include <string>
#include <utility>
#include <vector>

#include "codecs/grd_codec.h"
#include "gradient/preset_store.h"

namespace gradient {

struct GrdImportResult {
    std::vector<GradientPreset> presets;
    std::vector<std::string> messages;
};

GrdImportResult grdToPresets(const grd::GRD& grd_data, const std::string& category_name = PresetStore::DEFAULT_CATEGORY);
std::expected<grd::GRD, std::string> presetsToGrd(const std::vector<GradientPreset>& presets);

}  // namespace gradient
