#pragma once

#include <cstdint>

namespace fonts {

struct CompressedFontData {
    const void* data;
    uint32_t size;
};

CompressedFontData getMaterialSymbolsFont();

}  // namespace fonts
