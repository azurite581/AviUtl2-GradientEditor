#include "platform/window_manager.h"

namespace platform {

bool WindowManager::createPluginWindow(const wchar_t* window_name, [[maybe_unused]] const float scale, WNDPROC wnd_proc)
{
    m_wc               = {};
    m_wc.cbSize        = sizeof(WNDCLASSEXW);
    m_wc.lpszClassName = window_name;
    m_wc.lpfnWndProc   = wnd_proc;
    m_wc.hInstance     = ::GetModuleHandleW(nullptr);
    m_wc.hbrBackground = ::CreateSolidBrush(RGB(30, 30, 30));
    m_wc.hCursor       = ::LoadCursorW(nullptr, IDC_ARROW);
    if (!::RegisterClassExW(&m_wc)) {
        if (m_wc.hbrBackground) {
            ::DeleteObject(m_wc.hbrBackground);
            m_wc.hbrBackground = nullptr;
        }
        return false;
    }
    m_class_registered = true;

    HWND hwnd = ::CreateWindowExW(
        0, window_name, window_name,
        WS_POPUP,  // 親設定前なので POPUP で作成
        0, 0,
        CW_USEDEFAULT, CW_USEDEFAULT,
        nullptr, nullptr, m_wc.hInstance, nullptr);
    if (!hwnd) {
        unregisterClass();
        return false;
    }

    m_hwnd.store(hwnd, std::memory_order_release);
    return true;
}

void WindowManager::unregisterClass()
{
    if (!m_class_registered) {
        return;
    }
    if (::UnregisterClassW(m_wc.lpszClassName, m_wc.hInstance)) {
        // クラス登録解除に成功すると hbrBackground はシステム側で解放される
        m_wc.hbrBackground = nullptr;
        m_class_registered = false;
    }
}

void WindowManager::destroyPluginWindow()
{
    if (HWND hwnd = m_hwnd.exchange(nullptr, std::memory_order_acq_rel)) {
        if (::IsWindow(hwnd)) {
            ::DestroyWindow(hwnd);
        }
    }
    unregisterClass();
}

}  // namespace platform
