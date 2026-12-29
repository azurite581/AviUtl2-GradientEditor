#include "aviutl2/config_service.h"

#include "utils/str_conv.h"

namespace aviutl2 {

std::string ConfigService::tr(std::wstring_view text) const
{
    if (!m_config_handle) {
        return str_conv::wideCharToMultiByte(text);
    }
    const wchar_t* translated = m_config_handle->translate(m_config_handle, text.data());
    return translated ? str_conv::wideCharToMultiByte(translated) : str_conv::wideCharToMultiByte(text);
}

uint32_t ConfigService::getColorCode(const char* name) const
{
    if (!m_config_handle) return 0;
    return m_config_handle->get_color_code(m_config_handle, name);
}

uint32_t ConfigService::getColorCodeIndex(const char* name, int32_t index) const
{
    if (!m_config_handle) return 0;
    return m_config_handle->get_color_code_index(m_config_handle, name, index);
}

FONT_INFO* ConfigService::getFontInfo(const char* name) const
{
    if (!m_config_handle) return nullptr;
    return m_config_handle->get_font_info(m_config_handle, name);
}

std::filesystem::path ConfigService::getAppDataPath() const
{
    if (!m_config_handle || !m_config_handle->app_data_path) return {};
    return std::filesystem::path{m_config_handle->app_data_path};
}

}  // namespace aviutl2
