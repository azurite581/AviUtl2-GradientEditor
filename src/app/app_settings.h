#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace app {

struct AppSettings {
    uint32_t ui_scale    = 100;
    uint32_t preset_tab  = 0;
    uint32_t history_tab = 0;
};

struct LoadedSettings {
    AppSettings settings;
    std::string imgui_ini;
};

LoadedSettings loadSettingsFromFile(const std::filesystem::path& file_path);
void saveSettingsToFile(const std::filesystem::path& file_path,
                        const AppSettings& settings,
                        const std::string& imgui_ini);

}  // namespace app
