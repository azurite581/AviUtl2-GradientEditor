#include "aviutl2/script_bridge.h"

#include <algorithm>
#include <format>

#include "aviutl2/alias_parser.h"
#include "aviutl2/plugin2_utils.h"
#include "gradient/gradient_types.h"

namespace aviutl2 {

std::wstring ScriptBridge::getEffectFullName(uint32_t effect_name_index)
{
    const auto clamped = (effect_name_index < EFFECT_NAMES.size()) ? effect_name_index : 0u;
    return std::wstring(EFFECT_NAMES[clamped]) + EFFECT_GROUP_NAME;
}

ScriptBridge::Snapshot ScriptBridge::makeSnapshot(const gradient::Gradient& grad)
{
    Snapshot snap;
    snap.marker_count            = static_cast<uint32_t>(grad.color_markers.size());
    snap.selected_color          = grad.color_markers.getSelectedMarkerValue();
    snap.selected_marker_pos     = grad.color_markers.getSelectedMarkerPosition();
    snap.selected_midpoint_ratio = grad.color_markers.getSelectedMidpointRatio();
    snap.blur_width              = grad.blur_width;
    snap.alpha_blur_width        = grad.alpha_blur_width;
    snap.color_space_index       = grad.color_space;
    snap.interp_dir_index        = grad.interp_dir;

    snap.alpha_marker_count            = static_cast<uint32_t>(grad.alpha_markers.size());
    snap.selected_alpha_marker_pos     = grad.alpha_markers.getSelectedMarkerPosition();
    snap.selected_alpha_marker_value   = grad.alpha_markers.getSelectedMarkerValue().a;
    snap.selected_alpha_midpoint_ratio = grad.alpha_markers.getSelectedMidpointRatio();
    return snap;
}

void ScriptBridge::updateSnapshot(const gradient::Gradient& grad)
{
    m_curr_snapshot = makeSnapshot(grad);
    if (m_prev_snapshot != m_curr_snapshot) {
        m_prev_snapshot = m_curr_snapshot;
        m_is_changed    = true;
    } else {
        m_is_changed = false;
    }
}

void ScriptBridge::syncSnapshot(const gradient::Gradient& grad)
{
    m_curr_snapshot = makeSnapshot(grad);
    m_prev_snapshot = m_curr_snapshot;
    m_is_changed    = false;
}

void ScriptBridge::addDefaultEffect(EDIT_SECTION* edit, OBJECT_HANDLE obj, uint32_t effect_name_index)
{
    auto effect_handle = edit->create_effect(obj, getEffectFullName(effect_name_index).c_str());
    switch (effect_name_index) {
        case 0:  // 多色グラデーション
            edit->set_effect_item_value(effect_handle, L"角度", "90");
            edit->set_effect_item_value(effect_handle, L"幅の単位", "%");
            break;
        case 1:  // グラデーションマップ
        default:
            break;
    }
}

void ScriptBridge::loadGradientFromScript(EDIT_SECTION* edit,
                                          gradient::Gradient& grad,
                                          const std::wstring& effect_name,
                                          int32_t effect_index,
                                          int32_t target_move_index)
{
    OBJECT_HANDLE object_handle = edit->get_focus_object();
    if (!object_handle) return;

    const std::wstring effect_name_with_idx = std::format(L"{}:{}", effect_name, effect_index);

    // カラーマーカー数
    uint32_t marker_count = plugin_utils::getObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"マーカー数", 2u, target_move_index);
    marker_count          = std::clamp(marker_count, 2u, gradient::MAX_MARKER_COUNT);
    grad.color_markers.changeMarkerCount(marker_count);
    auto markers = grad.color_markers.getMarkers();

    // 位置
    if (auto* raw = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"位置")) {
        auto pos_result = alias_parser::splitStr<float>(raw, ",");
        if (!pos_result) {
            if (m_logger) m_logger->error("Failed to parse 位置: {}", pos_result.error());
        } else {
            for (uint32_t i = 0; i < marker_count && i < pos_result->size(); ++i) {
                grad.color_markers.setMarkerPosition(markers[i].id, (*pos_result)[i]);
            }
        }
    }

    // 中間点
    if (auto* raw = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"中間点")) {
        auto mid_result = alias_parser::splitStr<float>(raw, ",");
        if (!mid_result) {
            if (m_logger) m_logger->error("Failed to parse 中間点: {}", mid_result.error());
        } else {
            for (uint32_t i = 0; i + 1 < marker_count && i < mid_result->size(); ++i) {
                grad.color_markers.setMidpointRatio(markers[i].id, (*mid_result)[i]);
            }
        }
    }

    // 色と透明度
    auto* raw_color = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"色");
    auto* raw_alpha = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"色の透明度");
    if (raw_color && raw_alpha) {
        auto color_result = alias_parser::splitStr<uint32_t>(raw_color, ",");
        auto alpha_result = alias_parser::splitStr<float>(raw_alpha, ",");
        if (!color_result) {
            if (m_logger) m_logger->error("Failed to parse 色: {}", color_result.error());
        } else if (!alpha_result) {
            if (m_logger) m_logger->error("Failed to parse 色の透明度: {}", alpha_result.error());
        } else {
            for (uint32_t i = 0; i < marker_count && i < color_result->size() && i < alpha_result->size(); ++i) {
                uint32_t hex_rgb = (*color_result)[i];
                float alpha      = (*alpha_result)[i];

                gradient::Color4 marker_color{
                    ((hex_rgb >> 16) & 0xFF) / 255.0f,
                    ((hex_rgb >> 8) & 0xFF) / 255.0f,
                    ((hex_rgb >> 0) & 0xFF) / 255.0f,
                    1.0f - alpha,
                };
                grad.color_markers.setMarkerValue(markers[i].id, marker_color);
            }
        }
    }

    grad.color_markers.sortMarkersByPos();
    grad.color_markers.updateMidpointsPos();

    // ぼかし幅
    float blur_width = plugin_utils::getObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"ぼかし幅", 100.0f);
    grad.blur_width  = blur_width / 100.0f;

    // 色空間
    std::string color_space_str = plugin_utils::getObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"色空間", std::string{gradient::COLOR_SPACE_NAMES[0]});
    for (size_t i = 0; i < gradient::COLOR_SPACE_NAMES.size(); ++i) {
        if (color_space_str == gradient::COLOR_SPACE_NAMES[i]) {
            grad.color_space = static_cast<int32_t>(i);
            break;
        }
    }

    // 補間経路
    std::string interp_dir_str = plugin_utils::getObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"補間経路", std::string{gradient::INTERP_DIR_NAMES[0]});
    for (size_t i = 0; i < gradient::INTERP_DIR_NAMES.size(); ++i) {
        if (interp_dir_str == gradient::INTERP_DIR_NAMES[i]) {
            grad.interp_dir = static_cast<int32_t>(i);
            break;
        }
    }

    // アルファマーカー数
    uint32_t alpha_marker_count = plugin_utils::getObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"アルファマーカー数", 2u, target_move_index);
    alpha_marker_count          = std::clamp(alpha_marker_count, 2u, gradient::MAX_MARKER_COUNT);
    grad.alpha_markers.changeMarkerCount(alpha_marker_count);
    auto alpha_markers = grad.alpha_markers.getMarkers();

    // アルファ位置
    if (auto* raw = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファ位置")) {
        auto alpha_pos_result = alias_parser::splitStr<float>(raw, ",");
        if (!alpha_pos_result) {
            if (m_logger) m_logger->error("Failed to parse アルファ位置: {}", alpha_pos_result.error());
        } else {
            for (uint32_t i = 0; i < alpha_marker_count && i < alpha_pos_result->size(); ++i) {
                grad.alpha_markers.setMarkerPosition(alpha_markers[i].id, (*alpha_pos_result)[i]);
            }
        }
    }

    // アルファ値
    if (auto* raw = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファ値")) {
        auto alpha_value_result = alias_parser::splitStr<float>(raw, ",");
        if (!alpha_value_result) {
            if (m_logger) m_logger->error("Failed to parse アルファ値: {}", alpha_value_result.error());
        } else {
            for (uint32_t i = 0; i < alpha_marker_count && i < alpha_value_result->size(); ++i) {
                grad.alpha_markers.setMarkerValue(alpha_markers[i].id, gradient::Color4{0.0f, 0.0f, 0.0f, (*alpha_value_result)[i]});
            }
        }
    }

    // アルファ中間点
    if (auto* raw = edit->get_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファ中間点")) {
        auto alpha_mid_result = alias_parser::splitStr<float>(raw, ",");
        if (!alpha_mid_result) {
            if (m_logger) m_logger->error("Failed to parse アルファ中間点: {}", alpha_mid_result.error());
        } else {
            for (uint32_t i = 0; i + 1 < alpha_marker_count && i < alpha_mid_result->size(); ++i) {
                grad.alpha_markers.setMidpointRatio(alpha_markers[i].id, (*alpha_mid_result)[i]);
            }
        }
    }

    grad.alpha_markers.sortMarkersByPos();
    grad.alpha_markers.updateMidpointsPos();

    // アルファぼかし幅
    float alpha_blur_width = plugin_utils::getObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"アルファぼかし幅", 100.0f);
    grad.alpha_blur_width  = alpha_blur_width / 100.0f;

    m_curr_snapshot = makeSnapshot(grad);
}

void ScriptBridge::applyGradientToScript(EDIT_SECTION* edit,
                                         const gradient::Gradient& grad,
                                         const std::wstring& effect_name,
                                         int32_t effect_index,
                                         int32_t target_move_index)
{
    OBJECT_HANDLE object_handle = edit->get_focus_object();
    if (!object_handle) return;

    const std::wstring effect_name_with_idx = std::format(L"{}:{}", effect_name, effect_index);

    // カラーマーカー数
    const auto& markers   = grad.color_markers.getMarkers();
    uint32_t marker_count = static_cast<uint32_t>(markers.size());
    plugin_utils::setObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"マーカー数", marker_count, 2u, target_move_index);

    // 色、透明度、位置、中間点
    std::string col_array_str, alpha_array_str, pos_array_str, mid_array_str;
    for (uint32_t i = 0; i < marker_count; ++i) {
        uint32_t r          = static_cast<uint32_t>(markers[i].value.r * 255.0f + 0.5f);
        uint32_t g          = static_cast<uint32_t>(markers[i].value.g * 255.0f + 0.5f);
        uint32_t b          = static_cast<uint32_t>(markers[i].value.b * 255.0f + 0.5f);
        uint32_t marker_rgb = (r << 16) | (g << 8) | b;

        col_array_str += std::format("0x{:06x}", marker_rgb);
        alpha_array_str += std::format("{:.2f}", 1.0f - markers[i].value.a);
        pos_array_str += std::format("{:.2f}", markers[i].pos);

        if (i != marker_count - 1) {
            mid_array_str += std::format("{:.2f}", markers[i].midpoint.ratio);
            col_array_str += ",";
            alpha_array_str += ",";
            pos_array_str += ",";
            if (i != marker_count - 2) {
                mid_array_str += ",";
            }
        }
    }
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"色", col_array_str.c_str());
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"色の透明度", alpha_array_str.c_str());
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"位置", pos_array_str.c_str());
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"中間点", mid_array_str.c_str());

    // ぼかし幅
    plugin_utils::setObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"ぼかし幅", grad.blur_width * 100.0f, 100.0f);

    // 色空間
    if (grad.color_space >= 0 && static_cast<size_t>(grad.color_space) < gradient::COLOR_SPACE_NAMES.size()) {
        plugin_utils::setObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"色空間",
                                         std::string{gradient::COLOR_SPACE_NAMES[static_cast<size_t>(grad.color_space)]},
                                         std::string{gradient::COLOR_SPACE_NAMES[0]});
    }

    // 補間経路
    if (grad.interp_dir >= 0 && static_cast<size_t>(grad.interp_dir) < gradient::INTERP_DIR_NAMES.size()) {
        plugin_utils::setObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"補間経路",
                                         std::string{gradient::INTERP_DIR_NAMES[static_cast<size_t>(grad.interp_dir)]},
                                         std::string{gradient::INTERP_DIR_NAMES[0]});
    }

    // アルファマーカー数
    const auto& alpha_markers   = grad.alpha_markers.getMarkers();
    uint32_t alpha_marker_count = static_cast<uint32_t>(alpha_markers.size());
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファマーカー数", std::to_string(alpha_marker_count).c_str());

    // アルファ、位置、中間点
    std::string alpha_pos_array_str, alpha_value_array_str, alpha_mid_array_str;
    for (uint32_t i = 0; i < alpha_marker_count; ++i) {
        alpha_value_array_str += std::format("{:.2f}", alpha_markers[i].value.a);
        alpha_pos_array_str += std::format("{:.2f}", alpha_markers[i].pos);
        if (i != alpha_marker_count - 1) {
            alpha_mid_array_str += std::format("{:.2f}", alpha_markers[i].midpoint.ratio);
            alpha_value_array_str += ",";
            alpha_pos_array_str += ",";
            if (i != alpha_marker_count - 2) {
                alpha_mid_array_str += ",";
            }
        }
    }
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファ位置", alpha_pos_array_str.c_str());
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファ値", alpha_value_array_str.c_str());
    edit->set_object_item_value(object_handle, effect_name_with_idx.c_str(), L"アルファ中間点", alpha_mid_array_str.c_str());

    // アルファぼかし幅
    plugin_utils::setObjectItemValue(edit, object_handle, effect_name.c_str(), effect_index, L"アルファぼかし幅", grad.alpha_blur_width * 100.0f, 100.0f);
}

bool ScriptBridge::loadFromFocusObject(EDIT_HANDLE* edit_handle,
                                       gradient::Gradient& grad,
                                       uint32_t effect_name_index,
                                       int32_t effect_index,
                                       int32_t target_move_index)
{
    if (!edit_handle) return false;
    bool loaded          = false;
    const auto full_name = getEffectFullName(effect_name_index);
    plugin_utils::callSection(edit_handle->call_edit_section_param, [&](EDIT_SECTION* edit) {
        OBJECT_HANDLE object_handle = edit->get_focus_object();
        if (!object_handle) return;

        int32_t effect_count = edit->count_object_effect(object_handle, full_name.c_str());
        if (effect_count <= 0 || effect_index >= effect_count) {
            return;
        }

        loadGradientFromScript(edit, grad, full_name, effect_index, target_move_index);
        loaded = true;
    });
    return loaded;
}

void ScriptBridge::applyToFocusObject(EDIT_HANDLE* edit_handle,
                                      const gradient::Gradient& grad,
                                      uint32_t effect_name_index,
                                      int32_t effect_index,
                                      int32_t target_move_index)
{
    if (!edit_handle) return;
    const auto full_name = getEffectFullName(effect_name_index);
    plugin_utils::callSection(edit_handle->call_edit_section_param, [&](EDIT_SECTION* edit) {
        applyGradientToScript(edit, grad, full_name, effect_index, target_move_index);
    });
}

bool ScriptBridge::createGradientObject(EDIT_HANDLE* edit_handle, uint32_t effect_name_index)
{
    if (!edit_handle) return false;

    static constexpr const char* SHAPE_ALIAS = R"(
[Object]
[Object.0]
effect.name=図形
図形の種類=背景
サイズ=100
縦横比=0.00
ライン幅=4000
色=ffffff
角を丸くする=0
)";
    static constexpr const char* IMAGE_ALIAS = R"(
[Object]
[Object.0]
effect.name=画像ファイル
ファイル=
表示番号=0,0,再生範囲,0
再生速度=100.00
ループ再生=0
連番ファイル=0
)";

    bool created = false;
    plugin_utils::callSection(edit_handle->call_edit_section_param, [&](EDIT_SECTION* edit) {
        const char* alias = (effect_name_index == 0) ? SHAPE_ALIAS : IMAGE_ALIAS;
        auto obj          = edit->create_object_from_alias(alias, edit->info->layer, edit->info->frame, NEW_OBJECT_LENGTH);
        if (!obj) {
            return;
        }

        addDefaultEffect(edit, obj, effect_name_index);
        edit->set_focus_object(obj);
        created = true;
    });
    return created;
}

ScriptBridge::EnsureEffectResult ScriptBridge::ensureEffectOnFocusObject(EDIT_HANDLE* edit_handle,
                                                                         uint32_t effect_name_index,
                                                                         bool should_add_if_missing)
{
    EnsureEffectResult res;
    if (!edit_handle) return res;

    const auto full_name = getEffectFullName(effect_name_index);
    plugin_utils::callSection(edit_handle->call_edit_section_param, [&](EDIT_SECTION* edit) {
        auto focus_obj = edit->get_focus_object();
        if (!focus_obj) return;

        res.layer_frame   = edit->get_object_layer_frame(focus_obj);
        auto effect_count = edit->count_object_effect(focus_obj, full_name.c_str());
        if (effect_count == 0 && should_add_if_missing) {
            addDefaultEffect(edit, focus_obj, effect_name_index);
            res.effect_added = true;
        }
    });
    return res;
}

int32_t ScriptBridge::countFocusObjectEffect(EDIT_HANDLE* edit_handle, uint32_t effect_name_index)
{
    if (!edit_handle) return 0;
    int32_t count        = 0;
    const auto full_name = getEffectFullName(effect_name_index);
    plugin_utils::callSection(edit_handle->call_edit_section_param, [&](EDIT_SECTION* edit) {
        if (auto obj = edit->get_focus_object()) {
            count = edit->count_object_effect(obj, full_name.c_str());
        }
    });
    return count;
}

std::optional<OBJECT_LAYER_FRAME> ScriptBridge::getFocusObjectLayerFrame(EDIT_HANDLE* edit_handle)
{
    if (!edit_handle) return std::nullopt;
    std::optional<OBJECT_LAYER_FRAME> res;
    plugin_utils::callSection(edit_handle->call_edit_section_param, [&](EDIT_SECTION* edit) {
        if (auto obj = edit->get_focus_object()) {
            res = edit->get_object_layer_frame(obj);
        }
    });
    return res;
}

bool ScriptBridge::fetchPaletteInfo(EDIT_HANDLE* edit_handle, PALETTE_INFO& out_palette_info)
{
    if (!edit_handle) return false;
    bool ok = false;
    plugin_utils::callSection(edit_handle->call_read_section_param, [&](EDIT_SECTION* edit) {
        auto palette_name = edit->get_palette_name();
        edit->get_palette_info(palette_name, &out_palette_info, sizeof(PALETTE_INFO));
        ok = true;
    });
    return ok;
}

}  // namespace aviutl2
