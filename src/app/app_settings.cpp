#include "app/app_settings.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace app {
namespace {

uint32_t getConfigInt(const std::filesystem::path& file_path, const wchar_t* section_name, const wchar_t* key_name, uint32_t def)
{
    if (file_path.empty()) return def;
    return ::GetPrivateProfileIntW(section_name, key_name, static_cast<INT>(def), file_path.c_str());
}

}  // namespace

LoadedSettings loadSettingsFromFile(const std::filesystem::path& file_path)
{
    LoadedSettings loaded{};

    loaded.settings.ui_scale    = std::clamp(getConfigInt(file_path, L"settings", L"ui_scale", 100), 50u, 400u);
    loaded.settings.preset_tab  = std::clamp(getConfigInt(file_path, L"settings", L"preset_tab", 0), 0u, 1u);
    loaded.settings.history_tab = std::clamp(getConfigInt(file_path, L"settings", L"history_tab", 0), 0u, 1u);

    std::ifstream ifs(file_path);
    if (!ifs) return loaded;

    std::string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    size_t imgui_start = content.find("[imgui]");
    if (imgui_start == std::string::npos) return loaded;

    imgui_start = content.find('\n', imgui_start);
    if (imgui_start == std::string::npos) return loaded;

    loaded.imgui_ini = content.substr(imgui_start);
    return loaded;
}

void saveSettingsToFile(const std::filesystem::path& file_path,
                        const AppSettings& settings,
                        const std::string& imgui_ini)
{
    std::string out;
    out += "[settings]\n";
    out += std::format("ui_scale={}\n", settings.ui_scale);
    out += std::format("preset_tab={}\n", settings.preset_tab);
    out += std::format("history_tab={}\n", settings.history_tab);
    out += "\n";
    out += "[imgui]\n";
    out += imgui_ini;

    std::ofstream ofs(file_path, std::ios::trunc);
    ofs << out;
}

}  // namespace app
