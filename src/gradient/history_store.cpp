#include "gradient/history_store.h"

#include <chrono>
#include <format>
#include <fstream>
#include <vector>

#include "gradient/preset_store.h"
#include "json.hpp"
#include "utils/str_conv.h"

namespace gradient {
namespace {

struct OldGradientHistory {
    std::string name = "default";
    std::vector<std::string> colors{"0x000000ff", "0xffffffff"};
    std::vector<float> positions{0.0f, 1.0f};
    std::vector<float> midpoints{0.5f};
    float blur_width           = 1.0f;
    int32_t color_space        = 0;
    int32_t interpolation_path = 0;
};

void from_json(const nlohmann::ordered_json& j, OldGradientHistory& h)
{
    h.name               = j.value("name", h.name);
    h.colors             = j.value("colors", h.colors);
    h.positions          = j.value("positions", h.positions);
    h.midpoints          = j.value("midpoints", h.midpoints);
    h.blur_width         = j.value("blur_width", h.blur_width);
    h.color_space        = j.value("color_space", h.color_space);
    h.interpolation_path = j.value("interpolation_path", h.interpolation_path);
}

struct SerializedHistoryEntry {
    std::string name = "default";
    std::vector<ColorMarkerEntry> color_markers{
        {"0x000000ff", 0.0f, 0.5f},
        {"0xffffffff", 1.0f, 0.5f},
    };
    float color_blur_width     = 1.0f;
    int32_t color_space        = 0;
    int32_t interpolation_path = 0;
    std::vector<AlphaMarkerEntry> alpha_markers{
        {1.0f, 0.0f, 0.5f},
        {1.0f, 1.0f, 0.5f},
    };
    float alpha_blur_width = 1.0f;
};

void to_json(nlohmann::ordered_json& j, const SerializedHistoryEntry& c)
{
    nlohmann::ordered_json cm = nlohmann::ordered_json::array();
    for (const auto& m : c.color_markers) {
        cm.push_back({{"color", m.color}, {"position", m.position}, {"midpoint", m.midpoint}});
    }
    nlohmann::ordered_json am = nlohmann::ordered_json::array();
    for (const auto& m : c.alpha_markers) {
        am.push_back({{"alpha", m.alpha}, {"position", m.position}, {"midpoint", m.midpoint}});
    }
    j = nlohmann::ordered_json{
        {"name", c.name},
        {"color_markers", cm},
        {"color_blur_width", c.color_blur_width},
        {"color_space", c.color_space},
        {"interpolation_path", c.interpolation_path},
        {"alpha_markers", am},
        {"alpha_blur_width", c.alpha_blur_width},
    };
}

void from_json(const nlohmann::ordered_json& j, SerializedHistoryEntry& c)
{
    c.name = j.value("name", c.name);
    if (j.contains("color_markers") && j["color_markers"].is_array()) {
        c.color_markers.clear();
        for (const auto& m : j["color_markers"]) {
            c.color_markers.push_back(ColorMarkerEntry{
                m.value("color", std::string{"0x000000ff"}),
                m.value("position", 0.0f),
                m.value("midpoint", 0.5f),
            });
        }
    }
    c.color_blur_width   = j.value("color_blur_width", c.color_blur_width);
    c.color_space        = j.value("color_space", c.color_space);
    c.interpolation_path = j.value("interpolation_path", c.interpolation_path);
    if (j.contains("alpha_markers") && j["alpha_markers"].is_array()) {
        c.alpha_markers.clear();
        for (const auto& m : j["alpha_markers"]) {
            c.alpha_markers.push_back(AlphaMarkerEntry{
                m.value("alpha", 1.0f),
                m.value("position", 0.0f),
                m.value("midpoint", 0.5f),
            });
        }
    }
    c.alpha_blur_width = j.value("alpha_blur_width", c.alpha_blur_width);
}

Gradient serializedToGradient(const SerializedHistoryEntry& h)
{
    GradientPreset tmp;
    tmp.name               = h.name;
    tmp.color_markers      = h.color_markers;
    tmp.color_blur_width   = h.color_blur_width;
    tmp.color_space        = h.color_space;
    tmp.interpolation_path = h.interpolation_path;
    tmp.alpha_markers      = h.alpha_markers;
    tmp.alpha_blur_width   = h.alpha_blur_width;
    return PresetStore::presetToGradient(tmp);
}

SerializedHistoryEntry gradientToSerialized(const HistoryEntry& entry)
{
    auto preset = PresetStore::gradientToPreset(entry.gradient);
    return SerializedHistoryEntry{
        entry.name,
        std::move(preset.color_markers),
        preset.color_blur_width,
        preset.color_space,
        preset.interpolation_path,
        std::move(preset.alpha_markers),
        preset.alpha_blur_width,
    };
}

}  // namespace

std::expected<void, std::string> HistoryStore::initializeAndLoad(const std::filesystem::path& path)
{
    m_file_path = path;

    if (!std::filesystem::exists(m_file_path)) {
        std::ofstream ofs(m_file_path);
        if (!ofs) {
            return std::unexpected{"Failed to create history file."};
        }
        ofs << R"({"version": "0.5.0", "histories": []})";
    }

    return load();
}

std::expected<void, std::string> HistoryStore::load()
{
    m_entries.clear();

    std::ifstream ifs(m_file_path);
    if (!ifs) {
        return std::unexpected{"Config file open failed: " + m_file_path.string()};
    }

    // 空ファイルの場合は空の履歴として正常扱い
    if (ifs.peek() == std::ifstream::traits_type::eof()) {
        m_version = "0.5.0";
        return {};
    }

    try {
        nlohmann::ordered_json j = nlohmann::ordered_json::parse(ifs);
        std::string version      = j.value("version", std::string{"0.0.0"});

        std::vector<SerializedHistoryEntry> loaded;
        if (version == "0.0.0") {
            std::vector<OldGradientHistory> old_histories = j.value("histories", std::vector<OldGradientHistory>{});
            for (const auto& oh : old_histories) {
                SerializedHistoryEntry nh;
                nh.name               = oh.name;
                nh.color_space        = oh.color_space;
                nh.color_blur_width   = oh.blur_width;
                nh.alpha_blur_width   = 1.0f;
                nh.interpolation_path = oh.interpolation_path;

                const auto count = static_cast<int32_t>(oh.colors.size());
                nh.color_markers.resize(static_cast<size_t>(count));
                for (int32_t i = 0; i < count; ++i) {
                    nh.color_markers[static_cast<size_t>(i)] = ColorMarkerEntry{
                        oh.colors[static_cast<size_t>(i)],
                        oh.positions[static_cast<size_t>(i)],
                        (i < count - 1) ? oh.midpoints[static_cast<size_t>(i)] : 0.5f,
                    };
                }
                nh.alpha_markers = {
                    {1.0f, 0.0f, 0.5f},
                    {1.0f, 1.0f, 0.5f},
                };
                loaded.push_back(std::move(nh));
            }
            m_version = "0.5.0";
        } else if (version == "0.5.0") {
            loaded    = j.value("histories", std::vector<SerializedHistoryEntry>{});
            m_version = "0.5.0";
        } else {
            m_version = "0.5.0";
        }

        for (const auto& item : loaded) {
            m_entries.push_back(HistoryEntry{item.name, serializedToGradient(item)});
            if (static_cast<int32_t>(m_entries.size()) > MAX_HISTORY_COUNT) {
                m_entries.pop_front();
            }
        }
    } catch (const nlohmann::json::exception& e) {
        return std::unexpected{e.what()};
    } catch (const std::exception& e) {
        return std::unexpected{e.what()};
    } catch (...) {
        return std::unexpected{"Unknown error"};
    }

    return {};
}

std::expected<void, std::string> HistoryStore::save() const
{
    std::ofstream ofs(m_file_path);
    if (!ofs) {
        return std::unexpected{"Failed to open config file: " + m_file_path.string()};
    }

    try {
        std::vector<SerializedHistoryEntry> serialized;
        serialized.reserve(m_entries.size());
        for (const auto& entry : m_entries) {
            serialized.push_back(gradientToSerialized(entry));
        }

        nlohmann::ordered_json j{
            {"version", m_version},
            {"histories", serialized},
        };
        ofs << j.dump(4);
    } catch (const nlohmann::json::exception& e) {
        return std::unexpected{e.what()};
    } catch (const std::exception& e) {
        return std::unexpected{e.what()};
    } catch (...) {
        return std::unexpected{"Unknown error"};
    }

    return {};
}

void HistoryStore::push(const Gradient& gradient)
{
    auto now       = std::chrono::system_clock::now();
    std::string tz = std::format("{}", std::chrono::zoned_time{std::chrono::current_zone(), now});

    if (!m_entries.empty()) {
        if (m_entries.back().gradient != gradient) {
            m_entries.push_back(HistoryEntry{std::move(tz), gradient});
            if (static_cast<int32_t>(m_entries.size()) > MAX_HISTORY_COUNT) {
                m_entries.pop_front();
            }
        }
    } else {
        m_entries.push_back(HistoryEntry{std::move(tz), gradient});
    }
}

std::expected<void, std::string> HistoryStore::clear()
{
    m_entries.clear();
    return save();
}

}  // namespace gradient
