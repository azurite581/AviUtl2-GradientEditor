#include "aviutl2/logger.h"

namespace aviutl2 {

void Logger::logImpl(const std::wstring& msg) const
{
    if (m_log_handle) m_log_handle->log(m_log_handle, msg.c_str());
}

void Logger::infoImpl(const std::wstring& msg) const
{
    if (m_log_handle) m_log_handle->info(m_log_handle, msg.c_str());
}

void Logger::warnImpl(const std::wstring& msg) const
{
    if (m_log_handle) m_log_handle->warn(m_log_handle, msg.c_str());
}

void Logger::errorImpl(const std::wstring& msg) const
{
    if (m_log_handle) m_log_handle->error(m_log_handle, msg.c_str());
}

void Logger::verboseImpl(const std::wstring& msg) const
{
    if (m_log_handle) m_log_handle->verbose(m_log_handle, msg.c_str());
}

}  // namespace aviutl2
