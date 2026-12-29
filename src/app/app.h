#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <thread>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "app/app_settings.h"
#include "aviutl2/config_service.h"
#include "aviutl2/logger.h"
#include "aviutl2_sdk/config2.h"
#include "aviutl2_sdk/logger2.h"
#include "aviutl2_sdk/plugin2.h"
#include "platform/d3d_manager.h"
#include "platform/window_manager.h"
#include "rendering/gradient_texture_cache.h"
#include "rendering/svg_icon_cache.h"
#include "ui/main_view.h"

#define WIDEN2(x) L##x
#define WIDEN(x) WIDEN2(x)
#ifndef PLUGIN_VERSION
#define PLUGIN_VERSION "0.7.2"
#endif

namespace app {

/// @brief アプリケーション全体のライフサイクルと各サービスの組み立てを管理するクラス
class App {
public:
    static constexpr const wchar_t* WINDOW_NAME      = L"Gradient Editor";
    static constexpr const wchar_t* PLUGIN_NAME      = L"Gradient Editor";
    static constexpr const wchar_t* PLUGIN_INFO      = L"Gradient Editor v" WIDEN(PLUGIN_VERSION) L" azurite";
    static constexpr const wchar_t* PLUGIN_FILE_NAME = L"GradientEditor";
    static constexpr UINT WM_APP_INIT_GUI            = WM_APP + 1;

    struct Scale {
        struct Relative {
            static constexpr float ITEM_SPACING_X       = 0.3f;
            static constexpr float ITEM_SPACING_Y       = 0.12f;
            static constexpr float ITEM_INNER_SPACING_X = 0.06f;
        };

        struct Absolute {
            static constexpr float DEFAULT_FONT_SIZE      = 13.0f;
            static constexpr float FRAME_ROUNDING         = 0.0f;
            static constexpr float GRAB_MIN_SIZE          = 2.0f;
            static constexpr float FRAME_BORDER_SIZE      = 1.0f;
            static constexpr float TAB_ROUNDING           = 0.0f;
            static constexpr float DOCKING_SEPARATOR_SIZE = 1.0f;
            static constexpr float SCROLLBAR_ROUNDING     = 0.0f;
        };
    };

    void run(std::promise<HWND>&& hwnd_promise);
    void cleanup();
    void renderFrame();

    void notifyHostRegistered();
    void onChangeFocusObject();
    void onProjectLoaded();

    // AviUtl2 ホストハンドル設定
    void setLoggerHandle(LOG_HANDLE* handle);
    void setConfigHandle(CONFIG_HANDLE* handle);
    void setEditHandle(EDIT_HANDLE* handle);
    void setVersion(DWORD version) noexcept { m_version = version; }

    [[nodiscard]] aviutl2::ConfigService& configService() noexcept { return m_config_service; }
    [[nodiscard]] platform::D3DManager& d3dManager() noexcept { return m_d3d_manager; }
    [[nodiscard]] platform::WindowManager& windowManager() noexcept { return m_window_manager; }
    [[nodiscard]] bool hasRenderer() const noexcept { return static_cast<bool>(m_render); }
    void invokeRender()
    {
        if (m_render) m_render();
    }

    void startGuiThread(std::promise<HWND>&& hwnd_promise);

private:
    struct FpsIdling {
        float fps_idle     = 9.0f;
        bool enable_idling = true;
        bool is_idling     = false;
        int boost_frames   = 0;
    };

    static double clockSeconds();
    static void idleBySleeping(FpsIdling& idling);

    bool initializeGui(HWND hwnd);
    void shutdownGui();
    void setupFonts();
    void readSettings();
    void writeSettings();

    EDIT_HANDLE* m_edit_handle = nullptr;
    HWND m_host_app_hwnd       = nullptr;
    DWORD m_version            = 0;

    aviutl2::Logger m_logger;
    aviutl2::ConfigService m_config_service;

    platform::D3DManager m_d3d_manager;
    platform::WindowManager m_window_manager;
    rendering::GradientTextureCache m_texture_cache;
    rendering::SvgIconCache m_svg_icon_cache;
    std::unique_ptr<ui::MainView> m_main_view;

    std::thread m_gui_thread;
    std::move_only_function<void()> m_render;

    std::filesystem::path m_settings_file_path;
    AppSettings m_settings{};
    std::atomic<bool> m_project_loaded       = false;
    std::atomic<bool> m_host_registered      = false;
    std::atomic<bool> m_pending_focus_change = false;
    bool m_gui_initialized                   = false;
    bool m_is_window_visible                 = false;
    FpsIdling m_idling{};
};

extern App g_app;

}  // namespace app
