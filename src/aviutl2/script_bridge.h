#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "aviutl2/logger.h"
#include "aviutl2_sdk/plugin2.h"
#include "gradient/gradient.h"

namespace aviutl2 {

class ScriptBridge {
public:
    static constexpr const wchar_t* EFFECT_GROUP_NAME           = L"@GradientEditor";
    static constexpr std::array<const wchar_t*, 2> EFFECT_NAMES = {L"MultiGradient", L"GradientMap"};
    static constexpr int32_t NEW_OBJECT_LENGTH                  = 81;

    explicit ScriptBridge(Logger* logger = nullptr) noexcept : m_logger{logger} {}

    void setLogger(Logger* logger) noexcept { m_logger = logger; }

    [[nodiscard]] static std::wstring getEffectFullName(uint32_t effect_name_index);

    // スクリプト ⇔ Gradient モデル変換
    void loadGradientFromScript(EDIT_SECTION* edit,
                                gradient::Gradient& gradient,
                                const std::wstring& effect_name,
                                int32_t effect_index,
                                int32_t target_move_index);

    void applyGradientToScript(EDIT_SECTION* edit,
                               const gradient::Gradient& gradient,
                               const std::wstring& effect_name,
                               int32_t effect_index,
                               int32_t target_move_index);

    // EDIT_HANDLE を通じた高レベル操作
    bool loadFromFocusObject(EDIT_HANDLE* edit_handle,
                             gradient::Gradient& gradient,
                             uint32_t effect_name_index,
                             int32_t effect_index,
                             int32_t target_move_index);

    void applyToFocusObject(EDIT_HANDLE* edit_handle,
                            const gradient::Gradient& gradient,
                            uint32_t effect_name_index,
                            int32_t effect_index,
                            int32_t target_move_index);

    OBJECT_HANDLE createGradientObject(EDIT_HANDLE* edit_handle, uint32_t effect_name_index);

    struct EnsureEffectResult {
        std::optional<OBJECT_LAYER_FRAME> layer_frame;
        bool effect_added = false;
    };
    EnsureEffectResult ensureEffectOnFocusObject(EDIT_HANDLE* edit_handle,
                                                 uint32_t effect_name_index,
                                                 bool should_add_if_missing);

    OBJECT_HANDLE getFocusObject(EDIT_HANDLE* edit_handle);
    int32_t countFocusObjectEffect(EDIT_HANDLE* edit_handle, uint32_t effect_name_index);
    std::optional<OBJECT_LAYER_FRAME> getFocusObjectLayerFrame(EDIT_HANDLE* edit_handle);
    bool fetchPaletteInfo(EDIT_HANDLE* edit_handle, PALETTE_INFO& out_palette_info);

    // 変更検知
    void updateSnapshot(const gradient::Gradient& gradient);
    void syncSnapshot(const gradient::Gradient& gradient);
    [[nodiscard]] bool hasChanged() const noexcept { return m_is_changed; }

private:
    static void addDefaultEffect(EDIT_SECTION* edit, OBJECT_HANDLE obj, uint32_t effect_name_index);

    Logger* m_logger = nullptr;
    gradient::Gradient m_prev_gradient{};
    bool m_is_changed = false;
};

}  // namespace aviutl2
