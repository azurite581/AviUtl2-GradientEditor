#pragma once

#include <charconv>
#include <concepts>
#include <cstdint>
#include <string>
#include <type_traits>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "aviutl2/alias_parser.h"
#include "aviutl2_sdk/plugin2.h"
#include "utils/str_conv.h"

namespace aviutl2::plugin_utils {

template <typename T>
void setObjectItemValue(const EDIT_SECTION* edit, const OBJECT_HANDLE object, const wchar_t* effect_name, const uint32_t effect_index, const wchar_t* item_name, const T& value, T default_value, const uint32_t section_index = 0, const int32_t base = 10, const std::chars_format fmt = std::chars_format::general)
{
    if (edit->count_object_effect(object, effect_name) <= 0) return;

    std::wstring effect_with_index = std::wstring{effect_name} + L":" + str_conv::intToWchars(effect_index, "0");
    auto ret_ptr                   = edit->get_object_item_value(object, effect_with_index.c_str(), item_name);
    if (!ret_ptr) {
        return;
    }
    std::string ret_str = ret_ptr;

    std::string set_value_str{};
    if constexpr (std::integral<T>) {
        set_value_str = str_conv::intToChars(value, str_conv::intToChars(default_value, "0", base), base);
    } else if constexpr (std::floating_point<T>) {
        set_value_str = str_conv::floatingPointToChars(value, str_conv::floatingPointToChars(default_value, "0", fmt), fmt);
    } else if constexpr (std::constructible_from<T, const char*>) {
        set_value_str = std::string{value};
    } else {
        set_value_str = default_value;
    }

    std::string replaced_str = alias_parser::replaceNthToken(ret_str, section_index, set_value_str);
    edit->set_object_item_value(object, effect_with_index.c_str(), item_name, replaced_str.c_str());
}

template <typename T>
T getObjectItemValue(const EDIT_SECTION* edit, const OBJECT_HANDLE object, const wchar_t* effect_name, const uint32_t effect_index, const wchar_t* item_name, const T default_value, const uint32_t section_index = 0, const int32_t base = 10, const std::chars_format fmt = std::chars_format::general)
{
    if (edit->count_object_effect(object, effect_name) <= 0) return default_value;

    std::wstring effect_with_index = std::wstring{effect_name} + L":" + str_conv::intToWchars(effect_index, "0");
    auto ret_ptr                   = edit->get_object_item_value(object, effect_with_index.c_str(), item_name);
    if (!ret_ptr) {
        return default_value;
    }

    std::string ret_str = alias_parser::getNthToken(ret_ptr, section_index);

    if constexpr (std::integral<T>) {
        return str_conv::charsToInt(ret_str, default_value, base);
    } else if constexpr (std::floating_point<T>) {
        return str_conv::charsToFloatingPoint(ret_str, default_value, fmt);
    } else if constexpr (std::constructible_from<T, const char*>) {
        return std::string{ret_str};
    }
}

template <typename F>
bool callSection(bool (*api_func)(void*, void (*)(void*, EDIT_SECTION*)), F&& lambda)
{
    auto callback_shim = [](void* param, EDIT_SECTION* edit) {
        auto* func = static_cast<std::remove_reference_t<F>*>(param);
        (*func)(edit);
    };
    return api_func(static_cast<void*>(&lambda), callback_shim);
}

}  // namespace aviutl2::plugin_utils
