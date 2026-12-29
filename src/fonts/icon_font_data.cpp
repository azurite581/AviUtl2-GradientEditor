#include "fonts/icon_font_data.h"

namespace {
#include "fonts/material_symbols.cpp"
}  // namespace

namespace fonts {

CompressedFontData getMaterialSymbolsFont()
{
    return {material_symbols_compressed_data, material_symbols_compressed_size};
}

}  // namespace fonts
