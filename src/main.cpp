#include "app/app.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <future>

#include "aviutl2_sdk/config2.h"
#include "aviutl2_sdk/logger2.h"
#include "aviutl2_sdk/plugin2.h"
#include "imgui.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

//---------------------------------------------------------------------
// ウィンドウプロシージャ
//---------------------------------------------------------------------
LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    if (ImGui::GetCurrentContext() != nullptr && ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam)) {
        return true;
    }
    switch (msg) {
        case WM_MOUSEACTIVATE:
            ::SetFocus(app::g_app.windowManager().getWindowHandle());
            return MA_ACTIVATE;
        case WM_CONTEXTMENU:
            return 0;
        case WM_SIZE:
            if (wparam == SIZE_MINIMIZED) return 0;
            app::g_app.d3dManager().setResizeWidth(static_cast<UINT>(LOWORD(lparam)));
            app::g_app.d3dManager().setResizeHeight(static_cast<UINT>(HIWORD(lparam)));
            if (!app::g_app.windowManager().isResizing() && app::g_app.hasRenderer()) {
                app::g_app.invokeRender();
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wparam & 0xfff0) == SC_KEYMENU) return 0;
            break;
        case WM_DESTROY:
            ::PostQuitMessage(0);
            return 0;
        case WM_ENTERSIZEMOVE:
            app::g_app.windowManager().setResizing(true);
            return 0;
        case WM_EXITSIZEMOVE:
            app::g_app.windowManager().setResizing(false);
            return 0;
    }
    return ::DefWindowProcW(hwnd, msg, wparam, lparam);
}

//---------------------------------------------------------------------
// AviUtl2 Plugin エクスポート関数
//---------------------------------------------------------------------
constexpr DWORD REQUIRED_AVIUTL2_VERSION = 2005000;

COMMON_PLUGIN_TABLE common_plugin_table = {
    .name        = app::App::PLUGIN_NAME,
    .information = app::App::PLUGIN_INFO,
};

EXTERN_C __declspec(dllexport) DWORD RequiredVersion()
{
    return REQUIRED_AVIUTL2_VERSION;
}

EXTERN_C __declspec(dllexport) void InitializeLogger(LOG_HANDLE* handle)
{
    app::g_app.setLoggerHandle(handle);
}

EXTERN_C __declspec(dllexport) void InitializeConfig(CONFIG_HANDLE* handle)
{
    app::g_app.setConfigHandle(handle);
}

EXTERN_C __declspec(dllexport) bool InitializePlugin(DWORD version)
{
    app::g_app.setVersion(version);
    return version >= REQUIRED_AVIUTL2_VERSION;
}

EXTERN_C __declspec(dllexport) void UninitializePlugin()
{
    app::g_app.cleanup();
}

EXTERN_C __declspec(dllexport) COMMON_PLUGIN_TABLE* GetCommonPluginTable(void)
{
    return &common_plugin_table;
}

EXTERN_C __declspec(dllexport) void RegisterPlugin(HOST_APP_TABLE* host)
{
    app::g_app.setEditHandle(host->create_edit_handle());

    std::promise<HWND> p;
    auto f = p.get_future();
    app::g_app.startGuiThread(std::move(p));
    HWND hwnd = f.get();

    auto* cfg_handle = app::g_app.configService().handle();
    host->register_window_client(cfg_handle->translate(cfg_handle, app::App::WINDOW_NAME), hwnd);
    host->register_project_load_handler([](PROJECT_FILE*) {
        app::g_app.onProjectLoaded();
    });
    host->register_event_listener(EVENT_TYPE::CHANGE_FOCUS_OBJECT, &app::g_app, [](void* param) {
        reinterpret_cast<app::App*>(param)->onChangeFocusObject();
    });

    app::g_app.notifyHostRegistered();
}
