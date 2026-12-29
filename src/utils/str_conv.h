#pragma once

#include <charconv>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace str_conv {

/// @brief マルチバイト文字(UTF-8等)をワイド文字(UTF-16)に変換する
inline std::wstring multiByteToWideChar(std::string_view str, const uint32_t code_page = CP_UTF8)
{
    if (str.empty()) return {};

    int32_t size_needed = ::MultiByteToWideChar(
        code_page,
        0,
        str.data(),
        static_cast<int32_t>(str.size()),
        nullptr,
        0);

    if (size_needed <= 0) return {};
    std::wstring result(size_needed, L'\0');

    ::MultiByteToWideChar(
        code_page,
        0,
        str.data(),
        static_cast<int32_t>(str.size()),
        result.data(),
        size_needed);

    return result;
}

/// @brief ワイド文字をマルチバイト文字に変換する
inline std::string wideCharToMultiByte(std::wstring_view str, const uint32_t code_page = CP_UTF8)
{
    if (str.empty()) return {};

    DWORD flags     = 0;
    int size_needed = ::WideCharToMultiByte(
        code_page,
        flags,
        str.data(),
        static_cast<int>(str.size()),
        nullptr,
        0,
        nullptr,
        nullptr);

    if (size_needed <= 0) return {};
    std::string result(size_needed, '\0');

    ::WideCharToMultiByte(
        code_page,
        flags,
        str.data(),
        static_cast<int>(str.size()),
        result.data(),
        size_needed,
        nullptr,
        nullptr);

    return result;
}

/// @brief 文字列を整数型に変換する
template <std::integral T>
inline T charsToInt(std::string_view s, T def, int base = 10)
{
    if (s.empty() || base < 2 || base > 36) {
        return def;
    }

    T value{};
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value, base);

    if (ec == std::errc()) {
        return value;
    }

    return def;
}

/// @brief ワイド文字列を整数型に変換する
template <std::integral T>
inline T wCharsToInt(std::wstring_view ws, T def, int base = 10)
{
    std::string s = wideCharToMultiByte(ws);
    return charsToInt<T>(s, def, base);
}

/// @brief 文字列を浮動小数点型に変換する
template <std::floating_point T>
inline T charsToFloatingPoint(std::string_view s, T def, std::chars_format fmt = std::chars_format::general)
{
    if (s.empty()) return def;

    T value{};
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value, fmt);

    if (ec == std::errc()) {
        return value;
    }

    return def;
}

/// @brief 整数を文字列に変換する
template <std::integral T>
inline std::string intToChars(T x, std::string_view def, int base = 10)
{
    if (base < 2 || base > 36) return std::string(def);

    constexpr size_t buffer_size = std::numeric_limits<T>::digits + std::numeric_limits<T>::is_signed + 1;
    char out[buffer_size];

    auto [ptr, ec] = std::to_chars(out, out + buffer_size, x, base);

    if (ec == std::errc()) {
        return std::string(out, ptr - out);
    }

    return std::string(def);
}

/// @brief 整数をワイド文字列に変換する
template <std::integral T>
inline std::wstring intToWchars(T x, std::string_view def, int base = 10)
{
    std::string res = intToChars(x, def, base);
    return multiByteToWideChar(res);
}

/// @brief 浮動小数点数を文字列に変換する
template <std::floating_point T>
inline std::string floatingPointToChars(T x, std::string_view def, std::chars_format fmt = std::chars_format::general, int precision = -1)
{
    char out[256];

    std::to_chars_result res;
    if (precision < 0) {
        res = std::to_chars(std::begin(out), std::end(out), x, fmt);
    } else {
        res = std::to_chars(std::begin(out), std::end(out), x, fmt, precision);
    }

    if (res.ec == std::errc()) {
        return std::string(out, res.ptr - out);
    }

    return std::string(def);
}

/// @brief 浮動小数点数をワイド文字列に変換する
template <std::floating_point T>
inline std::wstring floatingPointToWchars(T x, std::string_view def, std::chars_format fmt = std::chars_format::general, int precision = -1)
{
    std::string res = floatingPointToChars(x, def, fmt, precision);
    return multiByteToWideChar(res);
}

}  // namespace str_conv
