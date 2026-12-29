#pragma once

#include <format>
#include <string>
#include <string_view>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "aviutl2_sdk/logger2.h"
#include "utils/str_conv.h"

namespace aviutl2 {

class Logger {
public:
    explicit Logger(LOG_HANDLE* log_handle = nullptr) noexcept : m_log_handle{log_handle} {}

    void setHandle(LOG_HANDLE* log_handle) noexcept { m_log_handle = log_handle; }

    template <typename... Args>
    void log(std::string_view fmt, Args&&... args) const
    {
        logImpl(str_conv::multiByteToWideChar(std::vformat(fmt, std::make_format_args(args...)), CP_ACP));
    }
    template <typename... Args>
    void log(std::wstring_view fmt, Args&&... args) const
    {
        logImpl(std::vformat(fmt, std::make_wformat_args(args...)));
    }

    template <typename... Args>
    void info(std::string_view fmt, Args&&... args) const
    {
        infoImpl(str_conv::multiByteToWideChar(std::vformat(fmt, std::make_format_args(args...)), CP_ACP));
    }
    template <typename... Args>
    void info(std::wstring_view fmt, Args&&... args) const
    {
        infoImpl(std::vformat(fmt, std::make_wformat_args(args...)));
    }

    template <typename... Args>
    void warn(std::string_view fmt, Args&&... args) const
    {
        warnImpl(str_conv::multiByteToWideChar(std::vformat(fmt, std::make_format_args(args...)), CP_ACP));
    }
    template <typename... Args>
    void warn(std::wstring_view fmt, Args&&... args) const
    {
        warnImpl(std::vformat(fmt, std::make_wformat_args(args...)));
    }

    template <typename... Args>
    void error(std::string_view fmt, Args&&... args) const
    {
        errorImpl(str_conv::multiByteToWideChar(std::vformat(fmt, std::make_format_args(args...)), CP_ACP));
    }
    template <typename... Args>
    void error(std::wstring_view fmt, Args&&... args) const
    {
        errorImpl(std::vformat(fmt, std::make_wformat_args(args...)));
    }

    template <typename... Args>
    void verbose(std::string_view fmt, Args&&... args) const
    {
        verboseImpl(str_conv::multiByteToWideChar(std::vformat(fmt, std::make_format_args(args...)), CP_ACP));
    }
    template <typename... Args>
    void verbose(std::wstring_view fmt, Args&&... args) const
    {
        verboseImpl(std::vformat(fmt, std::make_wformat_args(args...)));
    }

private:
    void logImpl(const std::wstring& msg) const;
    void infoImpl(const std::wstring& msg) const;
    void warnImpl(const std::wstring& msg) const;
    void errorImpl(const std::wstring& msg) const;
    void verboseImpl(const std::wstring& msg) const;

    LOG_HANDLE* m_log_handle = nullptr;
};

}  // namespace aviutl2
