#pragma once

#include <atomic>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace platform {

class WindowManager {
public:
    WindowManager() = default;

    WindowManager(const WindowManager&)            = delete;
    WindowManager& operator=(const WindowManager&) = delete;
    WindowManager(WindowManager&&)                 = delete;
    WindowManager& operator=(WindowManager&&)      = delete;

    bool createPluginWindow(const wchar_t* window_name, [[maybe_unused]] const float scale, WNDPROC wnd_proc);
    void unregisterClass();
    void destroyPluginWindow();
    [[nodiscard]] HWND getWindowHandle() const noexcept { return m_hwnd.load(std::memory_order_acquire); }

    void setResizing(const bool state) noexcept { m_is_resizing = state; }
    [[nodiscard]] bool isResizing() const noexcept { return m_is_resizing; }

private:
    std::atomic<HWND> m_hwnd{nullptr};
    WNDCLASSEXW m_wc        = {};
    bool m_class_registered = false;
    bool m_is_resizing      = false;
};

}  // namespace platform
