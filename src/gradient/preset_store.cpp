#include "gradient/preset_store.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <ranges>
#include <unordered_set>

#include "json.hpp"
#include "utils/str_conv.h"

namespace gradient {
namespace {

constexpr const char* DEFAULT_PRESET_FILE_JSON = R"(
{
    "version": "0.5.0",
    "selected_category": 0,
    "categories": [
        "Basic"
    ],
    "presets": [
        {
            "category": "Basic",
            "name": "Basic01",
            "color_markers": [
                {
                    "color": "0x000000ff",
                    "position": 0.0,
                    "midpoint": 0.5
                },
                {
                    "color": "0xffffffff",
                    "position": 1.0,
                    "midpoint": 0.5
                }
            ],
            "color_blur_width": 1.0,
            "color_space": 0,
            "interpolation_path": 0,
            "alpha_markers": [
                {
                    "alpha": 1.0,
                    "position": 0.0,
                    "midpoint": 0.5
                },
                {
                    "alpha": 1.0,
                    "position": 1.0,
                    "midpoint": 0.5
                }
            ],
            "alpha_blur_width": 1.0
        }
    ]
}
)";

// 旧形式（v0.4.2 まで）のマイグレーション用構造体
struct OldGradientPreset {
    std::string category = "Uncategorized";
    std::string name     = "default";
    std::vector<std::string> colors{"0x000000ff", "0xffffffff"};
    std::vector<float> positions{0.0f, 1.0f};
    std::vector<float> midpoints{0.5f};
    float blur_width           = 1.0f;
    int32_t color_space        = 0;
    int32_t interpolation_path = 0;
};

void from_json(const nlohmann::ordered_json& j, OldGradientPreset& preset)
{
    preset.category           = j.value("category", preset.category);
    preset.name               = j.value("name", preset.name);
    preset.colors             = j.value("colors", preset.colors);
    preset.positions          = j.value("positions", preset.positions);
    preset.midpoints          = j.value("midpoints", preset.midpoints);
    preset.blur_width         = j.value("blur_width", preset.blur_width);
    preset.color_space        = j.value("color_space", preset.color_space);
    preset.interpolation_path = j.value("interpolation_path", preset.interpolation_path);
}

}  // namespace

void to_json(nlohmann::ordered_json& j, const ColorMarkerEntry& c)
{
    j = nlohmann::ordered_json{
        {"color", c.color},
        {"position", c.position},
        {"midpoint", c.midpoint},
    };
}

void from_json(const nlohmann::ordered_json& j, ColorMarkerEntry& c)
{
    c.color    = j.value("color", c.color);
    c.position = j.value("position", c.position);
    c.midpoint = j.value("midpoint", c.midpoint);
}

void to_json(nlohmann::ordered_json& j, const AlphaMarkerEntry& c)
{
    j = nlohmann::ordered_json{
        {"alpha", c.alpha},
        {"position", c.position},
        {"midpoint", c.midpoint},
    };
}

void from_json(const nlohmann::ordered_json& j, AlphaMarkerEntry& c)
{
    c.alpha    = j.value("alpha", c.alpha);
    c.position = j.value("position", c.position);
    c.midpoint = j.value("midpoint", c.midpoint);
}

void to_json(nlohmann::ordered_json& j, const GradientPreset& c)
{
    j = nlohmann::ordered_json{
        {"category", c.category},
        {"name", c.name},
        {"color_markers", c.color_markers},
        {"color_blur_width", c.color_blur_width},
        {"color_space", c.color_space},
        {"interpolation_path", c.interpolation_path},
        {"alpha_markers", c.alpha_markers},
        {"alpha_blur_width", c.alpha_blur_width},
    };
}

void from_json(const nlohmann::ordered_json& j, GradientPreset& c)
{
    c.category           = j.value("category", c.category);
    c.name               = j.value("name", c.name);
    c.color_markers      = j.value("color_markers", c.color_markers);
    c.color_blur_width   = j.value("color_blur_width", c.color_blur_width);
    c.color_space        = j.value("color_space", c.color_space);
    c.interpolation_path = j.value("interpolation_path", c.interpolation_path);
    c.alpha_markers      = j.value("alpha_markers", c.alpha_markers);
    c.alpha_blur_width   = j.value("alpha_blur_width", c.alpha_blur_width);
}

void to_json(nlohmann::ordered_json& j, const PresetCollection& c)
{
    j = nlohmann::ordered_json{
        {"version", c.version},
        {"selected_category", c.selected_category},
        {"categories", c.categories},
        {"presets", c.presets},
    };
}

void from_json(const nlohmann::ordered_json& j, PresetCollection& c)
{
    c.version           = j.value("version", std::string{"0.0.0"});
    c.selected_category = j.value("selected_category", c.selected_category);
    c.categories        = j.value("categories", c.categories);

    if (c.version == "0.0.0") {
        std::vector<OldGradientPreset> default_old{OldGradientPreset{}};
        auto old_presets = j.value("presets", default_old);
        std::vector<GradientPreset> new_presets;
        new_presets.reserve(old_presets.size());

        for (const auto& op : old_presets) {
            GradientPreset np;
            np.category           = op.category;
            np.name               = op.name;
            np.color_space        = op.color_space;
            np.color_blur_width   = op.blur_width;
            np.alpha_blur_width   = 1.0f;
            np.interpolation_path = op.interpolation_path;

            const auto count = static_cast<int32_t>(op.colors.size());
            np.color_markers.resize(static_cast<size_t>(count));
            for (int32_t i = 0; i < count; ++i) {
                np.color_markers[static_cast<size_t>(i)] = ColorMarkerEntry{
                    op.colors[static_cast<size_t>(i)],
                    op.positions[static_cast<size_t>(i)],
                    (i < count - 1) ? op.midpoints[static_cast<size_t>(i)] : 0.5f,
                };
            }

            np.alpha_markers = {
                {1.0f, 0.0f, 0.5f},
                {1.0f, 1.0f, 0.5f},
            };
            new_presets.push_back(std::move(np));
        }

        c.presets = std::move(new_presets);
        c.version = "0.5.0";
    } else if (c.version == "0.5.0") {
        c.presets = j.value("presets", c.presets);
    }
}

std::expected<void, std::string> PresetStore::initializeAndLoad(const std::filesystem::path& path)
{
    m_file_path = path;

    if (!std::filesystem::exists(m_file_path)) {
        std::ofstream ofs(m_file_path, std::ios::binary);
        if (!ofs.is_open()) {
            return std::unexpected{"Failed to create preset file at: " + m_file_path.string()};
        }
        ofs << DEFAULT_PRESET_FILE_JSON;
    }

    return load();
}

std::expected<void, std::string> PresetStore::load()
{
    std::ifstream ifs(m_file_path);
    if (!ifs) {
        m_data = PresetCollection{};
        return std::unexpected{"Config file open failed: " + m_file_path.string()};
    }

    try {
        nlohmann::ordered_json j = nlohmann::ordered_json::parse(ifs);
        m_data                   = j.get<PresetCollection>();
    } catch (const nlohmann::json::exception& e) {
        m_data = PresetCollection{};
        return std::unexpected{e.what()};
    } catch (const std::exception& e) {
        m_data = PresetCollection{};
        return std::unexpected{e.what()};
    } catch (...) {
        m_data = PresetCollection{};
        return std::unexpected{"Unknown error"};
    }

    return {};
}

std::expected<void, std::string> PresetStore::save() const
{
    std::ofstream ofs(m_file_path);
    if (!ofs) {
        return std::unexpected{"Failed to open config file: " + m_file_path.string()};
    }

    try {
        nlohmann::ordered_json j = m_data;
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

Gradient PresetStore::presetToGradient(const GradientPreset& preset)
{
    Gradient gradient{};

    std::vector<Marker> color_markers;
    color_markers.reserve(preset.color_markers.size());
    for (size_t i = 0; i < preset.color_markers.size(); ++i) {
        uint32_t rgba = 0xffffffff;
        if (preset.color_markers[i].color.size() >= 10) {
            rgba = str_conv::charsToInt<uint32_t>(preset.color_markers[i].color.substr(2, 8), 0xffffffff, 16);
        }
        Color4 value = u32RgbaToColor4(rgba);
        color_markers.emplace_back(static_cast<int64_t>(i), preset.color_markers[i].position, value, preset.color_markers[i].midpoint);
    }

    std::vector<Marker> alpha_markers;
    alpha_markers.reserve(preset.alpha_markers.size());
    for (size_t i = 0; i < preset.alpha_markers.size(); ++i) {
        Color4 value{0.0f, 0.0f, 0.0f, preset.alpha_markers[i].alpha};
        alpha_markers.emplace_back(static_cast<int64_t>(i), preset.alpha_markers[i].position, value, preset.alpha_markers[i].midpoint);
    }

    gradient.color_markers.resetMarkers(color_markers);
    gradient.blur_width  = std::clamp(preset.color_blur_width, 0.0f, 1.0f);
    gradient.color_space = std::clamp(preset.color_space, 0, static_cast<int32_t>(COLOR_SPACE_NAMES.size()) - 1);
    gradient.interp_dir  = std::clamp(preset.interpolation_path, 0, static_cast<int32_t>(INTERP_DIR_NAMES.size()) - 1);

    gradient.alpha_markers.resetMarkers(alpha_markers);
    gradient.alpha_blur_width = std::clamp(preset.alpha_blur_width, 0.0f, 1.0f);

    return gradient;
}

GradientPreset PresetStore::gradientToPreset(const Gradient& gradient)
{
    GradientPreset preset;

    const auto& src_color = gradient.color_markers.getMarkers();
    preset.color_markers.resize(src_color.size());
    for (size_t i = 0; i < src_color.size(); ++i) {
        uint32_t rgba           = color4ToU32Rgba(src_color[i].value);
        preset.color_markers[i] = ColorMarkerEntry{
            std::format("0x{:08X}", rgba),
            src_color[i].pos,
            (i + 1 < src_color.size()) ? src_color[i].midpoint.ratio : 0.5f,
        };
    }

    const auto& src_alpha = gradient.alpha_markers.getMarkers();
    preset.alpha_markers.resize(src_alpha.size());
    for (size_t i = 0; i < src_alpha.size(); ++i) {
        preset.alpha_markers[i] = AlphaMarkerEntry{
            src_alpha[i].value.a,
            src_alpha[i].pos,
            (i + 1 < src_alpha.size()) ? src_alpha[i].midpoint.ratio : 0.5f,
        };
    }

    preset.color_blur_width   = gradient.blur_width;
    preset.color_space        = gradient.color_space;
    preset.interpolation_path = gradient.interp_dir;
    preset.alpha_blur_width   = gradient.alpha_blur_width;

    return preset;
}

std::expected<void, std::string> PresetStore::addPreset(GradientPreset preset, std::string_view name, std::string_view category)
{
    std::string candidate{name};
    while (containsPresetName(candidate)) {
        candidate += "_copy";
    }
    preset.name     = std::move(candidate);
    preset.category = std::string{category};
    m_data.presets.push_back(std::move(preset));
    return save();
}

std::expected<void, std::string> PresetStore::deletePreset(uint32_t index)
{
    if (index >= m_data.presets.size()) {
        return std::unexpected{"The specified preset index is invalid."};
    }
    m_data.presets.erase(m_data.presets.begin() + index);
    return save();
}

std::expected<void, std::string> PresetStore::overwritePreset(GradientPreset preset, uint32_t index, std::string_view name, std::string_view category)
{
    if (index >= m_data.presets.size()) {
        return std::unexpected{"The specified preset index is invalid."};
    }
    preset.name           = std::string{name};
    preset.category       = std::string{category};
    m_data.presets[index] = std::move(preset);
    return save();
}

std::expected<void, std::string> PresetStore::renamePreset(uint32_t index, std::string_view new_name)
{
    if (index >= m_data.presets.size()) {
        return std::unexpected{"The specified preset index is invalid."};
    }
    m_data.presets[index].name = std::string{new_name};
    return save();
}

std::expected<void, std::string> PresetStore::swapPreset(uint32_t a, uint32_t b)
{
    if (a >= m_data.presets.size() || b >= m_data.presets.size()) {
        return std::unexpected{"The specified preset index is invalid."};
    }
    std::swap(m_data.presets[a], m_data.presets[b]);
    return save();
}

bool PresetStore::containsPresetName(std::string_view name) const
{
    return std::ranges::any_of(m_data.presets, [name](const GradientPreset& p) { return p.name == name; });
}

std::vector<GradientPreset> PresetStore::getPresetsInCategory(std::string_view category) const
{
    std::vector<GradientPreset> result;
    for (const auto& preset : m_data.presets) {
        if (preset.category == category) {
            result.push_back(preset);
        }
    }
    return result;
}

std::vector<std::string> PresetStore::getUniqueCategories() const
{
    std::vector<std::string> categories;
    std::unordered_set<std::string> seen;

    if (!m_data.categories.empty()) {
        for (const auto& category : m_data.categories) {
            if (seen.insert(category).second) {
                categories.push_back(category);
            }
        }
    } else {
        categories.push_back(DEFAULT_CATEGORY);
    }

    return categories;
}

bool PresetStore::containsCategory(std::string_view target) const
{
    return std::ranges::contains(m_data.categories, target);
}

std::expected<void, std::string> PresetStore::addCategory(std::string_view name)
{
    if (containsCategory(name)) {
        return {};
    }
    m_data.categories.emplace_back(name);
    return save();
}

std::expected<void, std::string> PresetStore::changePresetCategory(uint32_t preset_index, std::string_view category)
{
    if (preset_index >= m_data.presets.size()) {
        return std::unexpected{"The specified preset index is invalid."};
    }
    m_data.presets[preset_index].category = std::string{category};
    return save();
}

std::expected<void, std::string> PresetStore::replaceCategoryNameInPresets(std::string_view from, std::string_view to)
{
    for (auto& p : m_data.presets) {
        if (p.category == from) {
            p.category = std::string{to};
        }
    }
    return save();
}

std::expected<void, std::string> PresetStore::setCategories(const std::vector<std::string>& new_categories)
{
    m_data.categories = new_categories;
    return save();
}

std::expected<void, std::string> PresetStore::swapCategory(uint32_t a, uint32_t b)
{
    if (a >= m_data.categories.size() || b >= m_data.categories.size()) {
        return std::unexpected{"The specified category index is invalid."};
    }
    std::swap(m_data.categories[a], m_data.categories[b]);
    return save();
}

std::expected<void, std::string> PresetStore::deleteOnlyCategory(std::string_view target)
{
    std::erase(m_data.categories, std::string{target});
    return save();
}

std::expected<void, std::string> PresetStore::deleteCategoryAndPresets(std::string_view target)
{
    std::erase(m_data.categories, std::string{target});
    std::erase_if(m_data.presets, [target](const GradientPreset& p) { return p.category == target; });
    return save();
}

}  // namespace gradient
