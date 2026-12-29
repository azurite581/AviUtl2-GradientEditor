#include "platform/window_manager.h"

namespace platform {

bool WindowManager::createPluginWindow(const wchar_t* window_name, [[maybe_unused]] const float scale, WNDPROC wnd_proc)
{
    m_wc.cbSize        = sizeof(WNDCLASSEXW);
    m_wc.lpszClassName = window_name;
    m_wc.lpfnWndProc   = wnd_proc;
    m_wc.hInstance     = ::GetModuleHandleW(nullptr);
    m_wc.hbrBackground = ::CreateSolidBrush(RGB(30, 30, 30));
    m_wc.hCursor       = ::LoadCursorW(nullptr, IDC_ARROW);
    if (!::RegisterClassExW(&m_wc)) {
        return false;
    }

    m_hwnd = ::CreateWindowExW(
        0, window_name, window_name,
        WS_POPUP,  // 親設定前なので POPUP で作成
        0, 0,
        CW_USEDEFAULT, CW_USEDEFAULT,
        nullptr, nullptr, ::GetModuleHandleW(nullptr), nullptr);
    return m_hwnd != nullptr;
}

void WindowManager::unregisterClass()
{
    ::UnregisterClassW(m_wc.lpszClassName, m_wc.hInstance);
}

void WindowManager::destroyPluginWindow()
{
    if (m_hwnd) {
        ::DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    ::UnregisterClassW(m_wc.lpszClassName, m_wc.hInstance);
}

}  // namespace platform
