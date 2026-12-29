#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "gradient/gradient.h"

namespace gradient {

struct ColorMarkerEntry {
    std::string color = "0x000000ff";
    float position    = 0.0f;
    float midpoint    = 0.5f;
};

struct AlphaMarkerEntry {
    float alpha    = 0.0f;
    float position = 0.0f;
    float midpoint = 0.5f;
};

struct GradientPreset {
    std::string category = "Uncategorized";
    std::string name     = "default";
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

struct PresetCollection {
    std::string version       = "0.5.0";
    int32_t selected_category = 0;
    std::vector<std::string> categories{"Uncategorized"};
    std::vector<GradientPreset> presets{GradientPreset{}};
};

class PresetStore {
public:
    static constexpr const char* DEFAULT_CATEGORY = "Uncategorized";

    void setFilePath(const std::filesystem::path& path) { m_file_path = path; }
    [[nodiscard]] const std::filesystem::path& getFilePath() const noexcept { return m_file_path; }

    /// @brief ファイルが存在しない場合はデフォルトプリセットを書き出して初期化し、読み込む
    std::expected<void, std::string> initializeAndLoad(const std::filesystem::path& path);
    std::expected<void, std::string> load();
    std::expected<void, std::string> save() const;

    [[nodiscard]] PresetCollection& data() noexcept { return m_data; }
    [[nodiscard]] const PresetCollection& data() const noexcept { return m_data; }

    // 変換ヘルパー
    static Gradient presetToGradient(const GradientPreset& preset);
    static GradientPreset gradientToPreset(const Gradient& gradient);

    // プリセット操作
    std::expected<void, std::string> addPreset(GradientPreset preset, std::string_view name, std::string_view category);
    std::expected<void, std::string> deletePreset(uint32_t index);
    std::expected<void, std::string> overwritePreset(GradientPreset preset, uint32_t index, std::string_view name, std::string_view category);
    std::expected<void, std::string> renamePreset(uint32_t index, std::string_view new_name);
    std::expected<void, std::string> swapPreset(uint32_t a, uint32_t b);
    [[nodiscard]] bool containsPresetName(std::string_view name) const;
    [[nodiscard]] std::vector<GradientPreset> getPresetsInCategory(std::string_view category) const;

    // カテゴリー操作
    [[nodiscard]] std::vector<std::string> getUniqueCategories() const;
    [[nodiscard]] bool containsCategory(std::string_view target) const;
    std::expected<void, std::string> addCategory(std::string_view name);
    std::expected<void, std::string> changePresetCategory(uint32_t preset_index, std::string_view category);
    std::expected<void, std::string> replaceCategoryNameInPresets(std::string_view from, std::string_view to);
    std::expected<void, std::string> setCategories(const std::vector<std::string>& new_categories);
    std::expected<void, std::string> swapCategory(uint32_t a, uint32_t b);
    std::expected<void, std::string> deleteOnlyCategory(std::string_view target);
    std::expected<void, std::string> deleteCategoryAndPresets(std::string_view target);

private:
    std::filesystem::path m_file_path;
    PresetCollection m_data;
};

}  // namespace gradient
