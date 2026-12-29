#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "aviutl2_sdk/config2.h"

namespace aviutl2 {

class ConfigService {
public:
    explicit ConfigService(CONFIG_HANDLE* config_handle = nullptr) noexcept : m_config_handle{config_handle} {}

    void setHandle(CONFIG_HANDLE* config_handle) noexcept { m_config_handle = config_handle; }
    [[nodiscard]] CONFIG_HANDLE* handle() const noexcept { return m_config_handle; }

    [[nodiscard]] std::string tr(std::wstring_view text) const;
    [[nodiscard]] uint32_t getColorCode(const char* name) const;
    [[nodiscard]] uint32_t getColorCodeIndex(const char* name, int32_t index) const;
    [[nodiscard]] FONT_INFO* getFontInfo(const char* name) const;
    [[nodiscard]] std::filesystem::path getAppDataPath() const;

private:
    CONFIG_HANDLE* m_config_handle = nullptr;
};

}  // namespace aviutl2
