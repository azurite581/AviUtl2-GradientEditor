#pragma once

#include <cstdint>
#include <deque>
#include <expected>
#include <filesystem>
#include <string>

#include "gradient/gradient.h"

namespace gradient {

struct HistoryEntry {
    std::string name;
    Gradient gradient;
};

class HistoryStore {
public:
    static constexpr int32_t MAX_HISTORY_COUNT = 50;

    std::expected<void, std::string> initializeAndLoad(const std::filesystem::path& path);
    std::expected<void, std::string> load();
    std::expected<void, std::string> save() const;

    void push(const Gradient& gradient);
    std::expected<void, std::string> clear();

    [[nodiscard]] const std::deque<HistoryEntry>& entries() const noexcept { return m_entries; }
    [[nodiscard]] bool empty() const noexcept { return m_entries.empty(); }
    [[nodiscard]] const HistoryEntry& latest() const { return m_entries.back(); }

private:
    std::filesystem::path m_file_path;
    std::string m_version = "0.5.0";
    std::deque<HistoryEntry> m_entries;
};

}  // namespace gradient
