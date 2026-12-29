#pragma once

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <expected>
#include <optional>
#include <ranges>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace aviutl2::alias_parser {

template <typename T>
std::expected<T, std::string> parseValue(std::string_view sv);

template <std::integral T>
inline std::expected<T, std::string> parseValue(std::string_view sv)
{
    int32_t base = 10;
    if (sv.empty()) return std::unexpected("Invalid input");

    if (sv.starts_with("0x") || sv.starts_with("0X")) {
        base = 16;
        sv.remove_prefix(2);
    } else if (sv.starts_with("0b") || sv.starts_with("0B")) {
        base = 2;
        sv.remove_prefix(2);
    }

    T value{};
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value, base);
    if (ec == std::errc()) return value;
    return std::unexpected("Failed to parse value");
}

template <>
inline std::expected<float, std::string> parseValue<float>(std::string_view sv)
{
    try {
        size_t idx = 0;
        float v    = std::stof(std::string(sv), &idx);
        if (idx != sv.size()) return std::unexpected("Invalid value");
        return v;
    } catch (...) {
        return std::unexpected("Failed to parse value");
    }
}

template <>
inline std::expected<double, std::string> parseValue<double>(std::string_view sv)
{
    try {
        size_t idx = 0;
        double v   = std::stod(std::string(sv), &idx);
        if (idx != sv.size()) return std::unexpected("Invalid value");
        return v;
    } catch (...) {
        return std::unexpected("Failed to parse value");
    }
}

template <>
inline std::expected<std::string, std::string> parseValue<std::string>(std::string_view sv)
{
    return std::string(sv);
}

inline std::string_view trim(std::string_view sv)
{
    auto is_space = [](unsigned char c) { return std::isspace(c) != 0; };

    while (!sv.empty() && is_space(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && is_space(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);

    return sv;
}

template <typename T>
inline std::expected<std::vector<T>, std::string> splitStr(std::string_view sv, std::string_view delim)
{
    std::vector<T> result;

    for (auto s : sv | std::views::split(delim)) {
        auto part = trim(std::string_view{s.begin(), s.end()});
        auto v    = parseValue<T>(part);
        if (!v) return std::unexpected(v.error());
        result.push_back(*v);
    }

    return result;
}

inline std::string getNthToken(std::string_view src, const uint32_t index)
{
    uint32_t start   = 0;
    uint32_t current = 0;

    while (true) {
        auto pos = src.find(',', start);
        if (current == index) {
            return std::string(
                pos == std::string_view::npos
                    ? src.substr(start)
                    : src.substr(start, pos - start));
        }
        if (pos == std::string_view::npos) break;
        start = static_cast<uint32_t>(pos) + 1u;
        ++current;
    }

    auto first = src.find(',');
    return std::string(first == std::string_view::npos ? src : src.substr(0, first));
}

inline std::string replaceNthToken(std::string_view src, const uint32_t index, std::string_view replacement)
{
    uint32_t start   = 0;
    uint32_t current = 0;
    std::string result{};

    auto slice = [](const std::string& s, const int32_t first, const int32_t end) {
        return s.substr(first, std::abs(end - first) + 1);
    };

    while (true) {
        auto pos = src.find(',', start);
        if (current == index) {
            if (pos == std::string_view::npos) {
                result += std::string{replacement};
                break;
            }
            result += std::string{replacement} + ",";
            start = static_cast<uint32_t>(pos) + 1;
            ++current;
            continue;
        }

        if (pos == std::string_view::npos) {
            if (index >= current + 1) {
                result = std::string{replacement};
            } else {
                result += slice(std::string{src}, start, static_cast<int32_t>(std::ssize(src)) - 1);
            }
            break;
        }

        result += slice(std::string{src}, start, static_cast<int32_t>(pos));
        start = static_cast<uint32_t>(pos) + 1;
        ++current;
    }

    return result;
}

inline int32_t getFrameCount(std::string_view alias)
{
    int32_t count{2};
    std::regex re(R"(\[Object\][\s\S]*?\r?\n(frame=.*))");
    std::string s{alias};
    std::smatch m;
    if (std::regex_search(s, m, re)) {
        std::string frame_line = m[1].str();
        count                  = static_cast<int32_t>(std::count(frame_line.begin(), frame_line.end(), ',')) + 1;
    }
    return count;
}

}  // namespace aviutl2::alias_parser
