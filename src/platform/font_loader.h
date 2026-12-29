#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace platform {

struct FontData {
    std::vector<unsigned char> bytes;
    uint32_t face_index;  // TTC 内のインデックス
};

std::expected<FontData, std::wstring> getFontDataByName(const std::wstring& font_name);

}  // namespace platform
