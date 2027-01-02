#include "app/app.h"

#include <fstream>
#include <stdexcept>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "imgui_internal.h"
#include "platform/font_loader.h"
#include "ui/theme/aviutl2_theme.h"
#include "utils/color_conv.h"
#include "utils/str_conv.h"

extern LRESULT CALLBACK wnd_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

namespace app {

App g_app;

double App::clockSeconds()
{
    static const LARGE_INTEGER freq = [] {
        LARGE_INTEGER f{};
        ::QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER now{};
    ::QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) / static_cast<double>(freq.QuadPart);
}

void App::idleBySleeping(FpsIdling& idling)
{
    idling.is_idling = false;
    if (!idling.enable_idling || idling.fps_idle <= 0.0f) return;

    if (idling.boost_frames > 0) {
        idling.boost_frames--;
        return;
    }

    const double expected = 1.0 / idling.fps_idle;
    const double t0       = clockSeconds();
    ::MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(expected * 1000.0), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    idling.is_idling = (clockSeconds() - t0) > expected * 0.9;
}

void App::setLoggerHandle(LOG_HANDLE* handle)
{
    m_logger.setHandle(handle);
}

void App::setConfigHandle(CONFIG_HANDLE* handle)
{
    m_config_service.setHandle(handle);

    std::filesystem::path settings_path = m_config_service.getAppDataPath() / L"Plugin" / PLUGIN_FILE_NAME;
    settings_path.replace_extension("ini");
    m_settings_file_path = settings_path;

    if (!std::filesystem::exists(m_settings_file_path)) {
        std::ofstream ofs(m_settings_file_path);
    }
}

void App::setEditHandle(EDIT_HANDLE* handle)
{
    m_edit_handle = handle;
    if (m_edit_handle) {
        m_host_app_hwnd = m_edit_handle->get_host_app_window();
    }
}

void App::notifyHostRegistered()
{
    m_host_registered.store(true, std::memory_order_release);
    if (HWND hwnd = m_window_manager.getWindowHandle()) {
        ::PostMessageW(hwnd, WM_APP_INIT_GUI, 0, 0);
    }
}

void App::onChangeFocusObject()
{
    m_pending_focus_change.store(true, std::memory_order_release);
}

void App::onProjectLoaded()
{
    m_project_loaded.store(true, std::memory_order_release);
}

void App::startGuiThread(std::promise<HWND>&& hwnd_promise)
{
    m_gui_thread = std::thread([this](std::promise<HWND> p) {
        run(std::move(p));
    },
                               std::move(hwnd_promise));
}

void App::setupFonts()
{
    ImGuiIO& io = ImGui::GetIO();

    // style.conf で指定されたフォントを同サイズで読み込んでも見かけ上のサイズが一致しないため Yu Gothic Medium 固定
    // 関連: https://github.com/ocornut/imgui/issues/8822
    io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\YuGothM.ttc", Scale::Absolute::DEFAULT_FONT_SIZE);
}

bool App::initializeGui(HWND hwnd)
{
    ImGui_ImplWin32_EnableDpiAwareness();
    const float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));

    if (!m_d3d_manager.initialize(hwnd)) {
        m_d3d_manager.cleanup();
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);
    style.FontScaleDpi         = main_scale;
    io.ConfigDpiScaleFonts     = true;
    io.ConfigDpiScaleViewports = true;

    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding              = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    io.IniFilename = nullptr;
    readSettings();
    style.FontScaleMain = m_settings.ui_scale / 100.0f;

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(m_d3d_manager.getDevice().Get(), m_d3d_manager.getDeviceContext().Get());

    setupFonts();
    ui::applyAviutl2Theme(m_config_service);

    style.FrameRounding        = Scale::Absolute::FRAME_ROUNDING;
    style.GrabMinSize          = Scale::Absolute::GRAB_MIN_SIZE;
    style.FrameBorderSize      = Scale::Absolute::FRAME_BORDER_SIZE;
    style.TabRounding          = Scale::Absolute::TAB_ROUNDING;
    style.DockingSeparatorSize = Scale::Absolute::DOCKING_SEPARATOR_SIZE;
    style.ScrollbarRounding    = Scale::Absolute::SCROLLBAR_ROUNDING;

    m_texture_cache.initialize(m_d3d_manager.getDevice(), m_d3d_manager.getDeviceContext());
    m_svg_icon_cache.initialize(m_d3d_manager.getDevice());

    ui::UiContext ui_ctx{
        .edit_handle    = m_edit_handle,
        .host_hwnd      = m_host_app_hwnd,
        .logger         = &m_logger,
        .config         = &m_config_service,
        .texture_cache  = &m_texture_cache,
        .svg_icons      = &m_svg_icon_cache,
        .project_loaded = &m_project_loaded,
        .ui_scale       = &m_settings.ui_scale,
        .plugin_info    = {str_conv::wideCharToMultiByte(PLUGIN_NAME), PLUGIN_VERSION, "azurite"},
    };
    m_main_view = std::make_unique<ui::MainView>(std::move(ui_ctx));
    m_main_view->setWindowVisibility({
        static_cast<bool>(m_settings.preset_tab),
        static_cast<bool>(m_settings.history_tab),
    });

    m_render = [this]() {
        renderFrame();
    };

    ::InvalidateRect(hwnd, nullptr, FALSE);
    return true;
}

void App::shutdownGui()
{
    if (!m_gui_initialized) {
        return;
    }

    if (m_main_view) {
        const auto visible     = m_main_view->getWindowVisibility();
        m_settings.preset_tab  = static_cast<uint32_t>(visible.preset_window);
        m_settings.history_tab = static_cast<uint32_t>(visible.history_window);

        writeSettings();
        m_main_view->saveStateOnExit();
    }

    m_render = nullptr;
    m_main_view.reset();
    m_svg_icon_cache.cleanup();
    m_texture_cache.cleanup();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    m_d3d_manager.cleanup();
    m_gui_initialized = false;
}

void App::run(std::promise<HWND>&& hwnd_promise)
{
    // register_window_client() による同期メッセージを即座に処理できるよう、
    // ウィンドウ作成直後に HWND を返してメッセージループへ入る
    if (!m_window_manager.createPluginWindow(WINDOW_NAME, 1.0f, wnd_proc)) {
        hwnd_promise.set_exception(std::make_exception_ptr(std::runtime_error("Failed to create window")));
        return;
    }

    HWND hwnd = m_window_manager.getWindowHandle();
    hwnd_promise.set_value(hwnd);

    bool done = false;
    while (!done) {
        if (m_gui_initialized) {
            idleBySleeping(m_idling);
        } else if (!m_host_registered.load(std::memory_order_acquire)) {
            ::MsgWaitForMultipleObjectsEx(0, nullptr, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        }

        bool had_message = false;
        MSG msg{};
        while (::PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            had_message = true;
            if (msg.message == WM_QUIT) {
                done = true;
                break;
            }
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }
        if (done) break;

        if (!m_gui_initialized) {
            if (m_host_registered.load(std::memory_order_acquire)) {
                if (!initializeGui(hwnd)) {
                    break;
                }
                m_gui_initialized     = true;
                m_idling.boost_frames = 3;
            } else {
                continue;
            }
        }

        if (had_message) m_idling.boost_frames = 3;

        if (m_pending_focus_change.exchange(false, std::memory_order_acq_rel) && m_main_view) {
            m_main_view->onChangeFocusObject();
        }

        m_is_window_visible = (::IsWindowVisible(hwnd) != 0);
        renderFrame();
    }

    shutdownGui();
    m_window_manager.destroyPluginWindow();
}

void App::renderFrame()
{
    static bool was_visible = true;
    const bool is_visible   = m_is_window_visible;
    const bool just_hidden  = (was_visible && !is_visible);
    was_visible             = is_visible;

    if (!just_hidden && m_d3d_manager.isSwapChainOccluded() &&
        m_d3d_manager.getSwapChain()->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
        ::Sleep(10);
        return;
    }

    m_d3d_manager.setSwapChainOccluded(false);
    m_d3d_manager.handleWindowResize();

    static thread_local bool s_in_render = false;
    if (s_in_render) return;
    s_in_render = true;

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    if (just_hidden) {
        ImGui::ClosePopupsOverWindow(nullptr, false);
    }

    static bool last_mouse_pressed = false;
    const bool any_mouse_pressed =
        (::GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 ||
        (::GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0 ||
        (::GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0 ||
        (::GetAsyncKeyState(VK_XBUTTON1) & 0x8000) != 0 ||
        (::GetAsyncKeyState(VK_XBUTTON2) & 0x8000) != 0;

    const bool mouse_clicked_this_frame = any_mouse_pressed && !last_mouse_pressed;
    last_mouse_pressed                  = any_mouse_pressed;

    if (ImGuiContext& g = *GImGui; mouse_clicked_this_frame && !g.HoveredWindow && g.MovingWindow == nullptr) {
        ImGui::ClearActiveID();
        ImGui::ClosePopupsOverWindow(nullptr, false);
    }

    ImGuiStyle& style      = ImGui::GetStyle();
    style.ItemSpacing      = ImVec2(ImGui::GetFrameHeight() * Scale::Relative::ITEM_SPACING_X, ImGui::GetFrameHeight() * Scale::Relative::ITEM_SPACING_Y);
    style.ItemInnerSpacing = ImVec2(ImGui::GetFrameHeight() * Scale::Relative::ITEM_INNER_SPACING_X, style.ItemInnerSpacing.y);

    m_main_view->render();

    ImGui::Render();

    const ImVec4 clear_color              = color_conv::u32Rgb2Vec4Rgba<ImVec4>(m_config_service.getColorCode("Background"));
    const float clear_color_with_alpha[4] = {clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w};

    auto rtv = m_d3d_manager.getRenderTargetView();
    if (rtv) {
        m_d3d_manager.getDeviceContext()->OMSetRenderTargets(1, rtv.GetAddressOf(), nullptr);
        m_d3d_manager.getDeviceContext()->ClearRenderTargetView(rtv.Get(), clear_color_with_alpha);
    }

    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }

    HRESULT hr = m_d3d_manager.getSwapChain()->Present(1, 0);
    m_d3d_manager.setSwapChainOccluded(hr == DXGI_STATUS_OCCLUDED);
    m_texture_cache.endFrame();
    m_svg_icon_cache.endFrame();

    s_in_render = false;
}

void App::cleanup()
{
    bool quit_posted = false;
    if (HWND hwnd = m_window_manager.getWindowHandle()) {
        quit_posted = (::PostMessageW(hwnd, WM_QUIT, 0, 0) != 0);
    }

    if (m_gui_thread.joinable()) {
        HANDLE thread_handle = m_gui_thread.native_handle();
        if (!quit_posted) {
            if (DWORD tid = ::GetThreadId(thread_handle); tid != 0) {
                ::PostThreadMessageW(tid, WM_QUIT, 0, 0);
            }
        }

        // 統合状態のプラグインはホストメインの子ウィンドウとなるため、
        // GUI スレッド側の DestroyWindow() がホストスレッドへ同期送信するメッセージを処理しながら終了を待つ
        while (true) {
            const DWORD wait = ::MsgWaitForMultipleObjectsEx(1, &thread_handle, INFINITE, QS_SENDMESSAGE, MWMO_INPUTAVAILABLE);
            if (wait == WAIT_OBJECT_0 + 1) {
                MSG msg{};
                ::PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
                continue;
            }
            break;
        }
        m_gui_thread.join();
    }
}

void App::readSettings()
{
    const auto loaded = loadSettingsFromFile(m_settings_file_path);
    m_settings        = loaded.settings;
    if (!loaded.imgui_ini.empty()) {
        ImGui::LoadIniSettingsFromMemory(loaded.imgui_ini.c_str(), loaded.imgui_ini.size());
    }
}

void App::writeSettings()
{
    size_t imgui_size      = 0;
    const char* imgui_data = ImGui::SaveIniSettingsToMemory(&imgui_size);
    saveSettingsToFile(m_settings_file_path, m_settings, std::string(imgui_data, imgui_size));
}

}  // namespace app
