#pragma once

#include <atomic>
#include <cstdint>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "aviutl2/config_service.h"
#include "aviutl2/logger.h"
#include "aviutl2_sdk/plugin2.h"
#include "rendering/gradient_texture_cache.h"
#include "rendering/svg_icon_cache.h"

namespace ui {

struct PluginMetaInfo {
    std::string name;
    std::string version;
    std::string author;
};

/// @brief UI から参照する AviUtl2 のハンドル・設定・テクスチャキャッシュ
struct UiContext {
    EDIT_HANDLE* edit_handle                       = nullptr;
    HWND host_hwnd                                 = nullptr;
    aviutl2::Logger* logger                        = nullptr;
    aviutl2::ConfigService* config                 = nullptr;
    rendering::GradientTextureCache* texture_cache = nullptr;
    rendering::SvgIconCache* svg_icons             = nullptr;
    std::atomic<bool>* project_loaded              = nullptr;
    uint32_t* ui_scale                             = nullptr;
    PluginMetaInfo plugin_info{};
};

}  // namespace ui
