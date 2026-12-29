#include "codecs/grd_codec.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <bit>
#include <concepts>
#include <format>
#include <fstream>
#include <string_view>

namespace grd {
namespace {

// ============================================================
// BinaryReader — ストリームからのバイト列読み取り
// ============================================================

class BinaryReader {
public:
    explicit BinaryReader(std::ifstream& file) : file_(file) {}

    template <std::integral T>
    std::expected<T, std::string> readIntBE()
    {
        T n = 0;
        if (!file_.read(reinterpret_cast<char*>(&n), sizeof(n))) {
            return std::unexpected{std::format("Failed to read {}-byte integer from stream", sizeof(T))};
        }
        return std::byteswap(n);
    }

    std::expected<double, std::string> readDoubleBE()
    {
        auto value = readIntBE<int64_t>();
        if (!value) return std::unexpected{value.error()};
        return std::bit_cast<double>(value.value());
    }

    std::expected<bool, std::string> readBoolean()
    {
        uint8_t b = 0;
        if (!file_.read(reinterpret_cast<char*>(&b), 1)) {
            return std::unexpected{"Failed to read 1-byte boolean from stream"};
        }
        return b != 0;
    }

    std::expected<std::string, std::string> readItemType()
    {
        char buf[5] = {0};
        if (!file_.read(buf, 4)) {
            return std::unexpected{"Failed to read 4-byte type tag from stream"};
        }
        return buf;
    }

    std::expected<std::string, std::string> readID()
    {
        auto len = readIntBE<uint32_t>();
        if (!len) return std::unexpected{len.error()};

        uint32_t actual_len = (len.value() == 0) ? 4 : len.value();
        std::string id;
        id.resize(actual_len);
        if (!file_.read(id.data(), actual_len)) {
            return std::unexpected{std::format("Failed to read {}-byte ID from stream", actual_len)};
        }
        return id;
    }

    std::expected<std::string, std::string> readUTF16BE(uint32_t str_len)
    {
        if (str_len == 0) {
            return std::unexpected{"The character count is invalid"};
        }

        uint32_t byte_len = str_len * 2;
        std::vector<uint8_t> buffer(byte_len);
        if (!file_.read(reinterpret_cast<char*>(buffer.data()), byte_len)) {
            return std::unexpected{"Failed to read from file"};
        }

        std::u16string u16str;
        u16str.reserve(str_len);
        for (size_t i = 0; i < byte_len - 1; i += 2) {
            char16_t c = (static_cast<char16_t>(buffer[i]) << 8) | static_cast<char16_t>(buffer[i + 1]);
            if (c == 0) break;
            u16str.push_back(c);
        }

        int32_t size = ::WideCharToMultiByte(CP_UTF8, 0,
                                             reinterpret_cast<LPCWCH>(u16str.data()), static_cast<int>(u16str.size()),
                                             nullptr, 0, nullptr, nullptr);
        std::string u8str(size, 0);
        ::WideCharToMultiByte(CP_UTF8, 0,
                              reinterpret_cast<LPCWCH>(u16str.data()), static_cast<int>(u16str.size()),
                              u8str.data(), size, nullptr, nullptr);

        return u8str;
    }

    std::expected<std::vector<std::byte>, std::string> readRawBytes(uint32_t len)
    {
        std::vector<std::byte> data(len);
        if (!file_.read(reinterpret_cast<char*>(data.data()), len)) {
            return std::unexpected{std::format("Failed to read {}-byte data from stream", len)};
        }
        return data;
    }

private:
    std::ifstream& file_;
};

// ============================================================
// BinaryWriter — ストリームへのバイト列書き込み
// ============================================================

class BinaryWriter {
public:
    explicit BinaryWriter(std::ofstream& file) : file_(file) {}

    template <std::integral T>
    std::expected<void, std::string> writeIntBE(T value)
    {
        T swapped = std::byteswap(value);
        if (!file_.write(reinterpret_cast<const char*>(&swapped), sizeof(T))) {
            return std::unexpected{std::format("Failed to write {}-byte integer to stream", sizeof(T))};
        }
        return {};
    }

    std::expected<void, std::string> writeDoubleBE(double value)
    {
        return writeIntBE(std::bit_cast<int64_t>(value));
    }

    std::expected<void, std::string> writeBoolean(bool value)
    {
        uint8_t b = value ? 1 : 0;
        if (!file_.write(reinterpret_cast<const char*>(&b), 1)) {
            return std::unexpected{"Failed to write 1-byte boolean to stream"};
        }
        return {};
    }

    std::expected<void, std::string> writeItemType(std::string_view tag)
    {
        if (tag.size() != 4) {
            return std::unexpected{std::format("Item type must be 4 bytes, got {}", tag.size())};
        }
        if (!file_.write(tag.data(), 4)) {
            return std::unexpected{"Failed to write 4-byte type tag to stream"};
        }
        return {};
    }

    std::expected<void, std::string> writeID(std::string_view id)
    {
        uint32_t len         = static_cast<uint32_t>(id.size());
        uint32_t written_len = (len == 4) ? 0 : len;
        if (auto err = writeIntBE(written_len); !err) return err;
        if (!file_.write(id.data(), len)) {
            return std::unexpected{std::format("Failed to write {}-byte ID to stream", len)};
        }
        return {};
    }

    std::expected<void, std::string> writeUTF16BE(std::string_view utf8str)
    {
        int wlen = ::MultiByteToWideChar(CP_UTF8, 0,
                                         utf8str.data(), static_cast<int>(utf8str.size()), nullptr, 0);
        std::wstring wstr(wlen, 0);
        ::MultiByteToWideChar(CP_UTF8, 0,
                              utf8str.data(), static_cast<int>(utf8str.size()), wstr.data(), wlen);

        uint32_t char_count = static_cast<uint32_t>(wstr.size()) + 1;
        if (auto err = writeIntBE(char_count); !err) return err;

        for (wchar_t wc : wstr) {
            uint16_t be = std::byteswap(static_cast<uint16_t>(wc));
            if (!file_.write(reinterpret_cast<const char*>(&be), 2)) {
                return std::unexpected{"Failed to write UTF-16BE character to stream"};
            }
        }
        uint16_t null_char = 0;
        if (!file_.write(reinterpret_cast<const char*>(&null_char), 2)) {
            return std::unexpected{"Failed to write UTF-16BE null terminator to stream"};
        }
        return {};
    }

    std::expected<void, std::string> writeRawBytes(const std::vector<std::byte>& data)
    {
        if (!file_.write(reinterpret_cast<const char*>(data.data()), data.size())) {
            return std::unexpected{std::format("Failed to write {}-byte data to stream", data.size())};
        }
        return {};
    }

private:
    std::ofstream& file_;
};

// ============================================================
// GrdParser — .GRD ドメイン固有のパース処理
// ============================================================

class GrdParser {
public:
    explicit GrdParser(std::ifstream& file) : reader_(file) {}

    std::expected<void, std::string> expectItemType(std::string_view expected)
    {
        auto tag = reader_.readItemType();
        if (!tag) return std::unexpected{tag.error()};
        if (tag.value() != expected) {
            return std::unexpected{std::format("Expected type tag \"{}\", got \"{}\"", expected, tag.value())};
        }
        return {};
    }

    std::expected<void, std::string> expectID(std::string_view expected)
    {
        auto id = reader_.readID();
        if (!id) return std::unexpected{id.error()};
        if (id.value() != expected) {
            return std::unexpected{std::format("Expected ID \"{}\", got \"{}\"", expected, id.value())};
        }
        return {};
    }

    std::expected<int32_t, std::string> parseInt32()
    {
        if (auto err = expectItemType("long"); !err) return std::unexpected{err.error()};
        return reader_.readIntBE<int32_t>();
    }

    std::expected<int32_t, std::string> parseInt32WithID(std::string_view expected_id)
    {
        if (auto err = expectID(expected_id); !err) return std::unexpected{err.error()};
        return parseInt32();
    }

    std::expected<bool, std::string> parseBool()
    {
        if (auto err = expectItemType("bool"); !err) return std::unexpected{err.error()};
        return reader_.readBoolean();
    }

    std::expected<double, std::string> parseDouble()
    {
        if (auto err = expectItemType("doub"); !err) return std::unexpected{err.error()};
        return reader_.readDoubleBE();
    }

    std::expected<double, std::string> parseDoubleWithID(std::string_view expected_id)
    {
        if (auto err = expectID(expected_id); !err) return std::unexpected{err.error()};
        return parseDouble();
    }

    std::expected<double, std::string> parseUnitDouble(std::string_view expected_unit_id)
    {
        if (auto err = expectItemType("UntF"); !err) return std::unexpected{err.error()};
        if (auto err = expectItemType(expected_unit_id); !err) return std::unexpected{err.error()};
        return reader_.readDoubleBE();
    }

    std::expected<double, std::string> parseUnitDoubleWithID(std::string_view expected_unit_id, std::string_view expected_id)
    {
        if (auto err = expectID(expected_id); !err) return std::unexpected{err.error()};
        return parseUnitDouble(expected_unit_id);
    }

    std::expected<std::vector<std::byte>, std::string> parseRawData()
    {
        if (auto err = expectItemType("tdta"); !err) return std::unexpected{err.error()};
        auto len = reader_.readIntBE<uint32_t>();
        if (!len) return std::unexpected{len.error()};
        return reader_.readRawBytes(len.value());
    }

    std::expected<std::string, std::string> parseUnicodeString()
    {
        if (auto err = expectItemType("TEXT"); !err) return std::unexpected{err.error()};
        auto text_len = reader_.readIntBE<uint32_t>();
        if (!text_len) return std::unexpected{text_len.error()};
        return reader_.readUTF16BE(text_len.value());
    }

    std::expected<int32_t, std::string> parseListItemNum()
    {
        if (auto err = expectItemType("VlLs"); !err) return std::unexpected{err.error()};
        return reader_.readIntBE<int32_t>();
    }

    std::expected<Enumerated, std::string> parseEnumerated()
    {
        if (auto err = expectItemType("enum"); !err) return std::unexpected{err.error()};
        auto type_id = reader_.readID();
        if (!type_id) return std::unexpected{type_id.error()};
        auto value_id = reader_.readID();
        if (!value_id) return std::unexpected{value_id.error()};
        return Enumerated{type_id.value(), value_id.value()};
    }

    std::expected<std::string, std::string> parseEnumeratedWithTypeID(std::string_view expected_type_id)
    {
        if (auto err = expectItemType("enum"); !err) return std::unexpected{err.error()};
        auto type_id = reader_.readID();
        if (!type_id) return std::unexpected{type_id.error()};
        if (type_id.value() != expected_type_id) {
            return std::unexpected{std::format("Expected enum type \"{}\", got \"{}\"", expected_type_id, type_id.value())};
        }
        auto value_id = reader_.readID();
        if (!value_id) return std::unexpected{value_id.error()};
        return value_id.value();
    }

    std::expected<Object, std::string> parseObject()
    {
        if (auto err = expectItemType("Objc"); !err) return std::unexpected{err.error()};
        auto class_name_len = reader_.readIntBE<uint32_t>();
        if (!class_name_len) return std::unexpected{class_name_len.error()};
        auto class_name = reader_.readUTF16BE(class_name_len.value());
        if (!class_name) return std::unexpected{class_name.error()};
        auto class_id = reader_.readID();
        if (!class_id) return std::unexpected{class_id.error()};
        auto key_item_num = reader_.readIntBE<uint32_t>();
        if (!key_item_num) return std::unexpected{key_item_num.error()};
        return Object{Class{class_name.value(), class_id.value()}, key_item_num.value()};
    }

    std::expected<std::string, std::string> parseName()
    {
        if (auto err = expectID("Nm  "); !err) return std::unexpected{err.error()};
        return parseUnicodeString();
    }

    std::expected<Enumerated, std::string> parseGradientForm()
    {
        if (auto err = expectID("GrdF"); !err) return std::unexpected{err.error()};
        return parseEnumerated();
    }

    std::expected<double, std::string> parseInterpolation()
    {
        if (auto err = expectID("Intr"); !err) return std::unexpected{err.error()};
        return parseDouble();
    }

    std::expected<Header, std::string> parseHeader()
    {
        auto tag = reader_.readItemType();
        if (!tag) return std::unexpected{tag.error()};
        auto version = reader_.readIntBE<uint16_t>();
        if (!version) return std::unexpected{version.error()};
        auto descriptor_version = reader_.readIntBE<uint32_t>();
        if (!descriptor_version) return std::unexpected{descriptor_version.error()};
        return Header{tag.value(), version.value(), descriptor_version.value()};
    }

    std::expected<DescripterObject, std::string> parseDescripterObject()
    {
        auto class_name_len = reader_.readIntBE<uint32_t>();
        if (!class_name_len) return std::unexpected{class_name_len.error()};
        auto class_name = reader_.readUTF16BE(class_name_len.value());
        if (!class_name) return std::unexpected{class_name.error()};
        if (auto err = expectID("null"); !err) return std::unexpected{err.error()};
        auto key_item_num = reader_.readIntBE<int32_t>();
        if (!key_item_num) return std::unexpected{key_item_num.error()};
        return DescripterObject{key_item_num.value()};
    }

    std::expected<RGBC, std::string> parseRGBC()
    {
        auto red = parseDoubleWithID("Rd  ");
        if (!red) return std::unexpected{red.error()};
        auto green = parseDoubleWithID("Grn ");
        if (!green) return std::unexpected{green.error()};
        auto blue = parseDoubleWithID("Bl  ");
        if (!blue) return std::unexpected{blue.error()};
        return RGBC{red.value(), green.value(), blue.value()};
    }

    std::expected<CMYC, std::string> parseCMYC()
    {
        auto cyan = parseDoubleWithID("Cyn ");
        if (!cyan) return std::unexpected{cyan.error()};
        auto magenta = parseDoubleWithID("Mgnt");
        if (!magenta) return std::unexpected{magenta.error()};
        auto yellow = parseDoubleWithID("Ylw ");
        if (!yellow) return std::unexpected{yellow.error()};
        auto black = parseDoubleWithID("Blck");
        if (!black) return std::unexpected{black.error()};
        return CMYC{cyan.value(), magenta.value(), yellow.value(), black.value()};
    }

    std::expected<Grsc, std::string> parseGrsc()
    {
        auto gray = parseDoubleWithID("Gry ");
        if (!gray) return std::unexpected{gray.error()};
        return Grsc{gray.value()};
    }

    std::expected<HSBC, std::string> parseHSBC()
    {
        auto hue = parseUnitDoubleWithID("#Ang", "H   ");
        if (!hue) return std::unexpected{hue.error()};
        auto saturate = parseDoubleWithID("Strt");
        if (!saturate) return std::unexpected{saturate.error()};
        auto brightness = parseDoubleWithID("Brgh");
        if (!brightness) return std::unexpected{brightness.error()};
        return HSBC{hue.value(), saturate.value(), brightness.value()};
    }

    std::expected<LbCl, std::string> parseLbCl()
    {
        auto luminance = parseDoubleWithID("Lmnc");
        if (!luminance) return std::unexpected{luminance.error()};
        auto a = parseDoubleWithID("A   ");
        if (!a) return std::unexpected{a.error()};
        auto b = parseDoubleWithID("B   ");
        if (!b) return std::unexpected{b.error()};
        return LbCl{luminance.value(), a.value(), b.value()};
    }

    std::expected<BookColor, std::string> parseBkCl()
    {
        if (auto err = expectID("Bk  "); !err) return std::unexpected{err.error()};
        auto book_name = parseUnicodeString();
        if (!book_name) return std::unexpected{book_name.error()};
        auto color_name = parseName();
        if (!color_name) return std::unexpected{color_name.error()};
        if (auto err = expectID("bookID"); !err) return std::unexpected{err.error()};
        auto book_id = parseInt32();
        if (!book_id) return std::unexpected{book_id.error()};
        if (auto err = expectID("bookKey"); !err) return std::unexpected{err.error()};
        auto book_key = parseRawData();
        if (!book_key) return std::unexpected{book_key.error()};
        return BookColor{book_name.value(), color_name.value(), book_id.value(), book_key.value()};
    }

    std::expected<ColorObjectVariant, std::string> parseColorObjectVariant(std::string_view color_type)
    {
        if (color_type == "BkCl") return parseBkCl();
        if (color_type == "CMYC") return parseCMYC();
        if (color_type == "Grsc") return parseGrsc();
        if (color_type == "HSBC") return parseHSBC();
        if (color_type == "LbCl") return parseLbCl();
        if (color_type == "RGBC") return parseRGBC();
        return std::unexpected{std::format("Unknown color type \"{}\"", color_type)};
    }

    std::expected<ColorObject, std::string> parseColorObject()
    {
        auto objc = parseObject();
        if (!objc) return std::unexpected{objc.error()};
        const std::string& color_type = objc.value().class_.id;
        auto variant                  = parseColorObjectVariant(color_type);
        if (!variant) return std::unexpected{variant.error()};
        return ColorObject{color_type, variant.value()};
    }

    std::expected<ColorStopObject, std::string> parseColorStopObject()
    {
        auto objc = parseObject();
        if (!objc) return std::unexpected{objc.error()};
        if (objc.value().class_.id != "Clrt") return std::unexpected{"Failed to parse \"Clrt\""};
        if (auto err = expectID("Clr "); !err) return std::unexpected{err.error()};
        auto color_object = parseColorObject();
        if (!color_object) return std::unexpected{color_object.error()};
        if (auto err = expectID("Type"); !err) return std::unexpected{err.error()};
        auto color_stop_type = parseEnumerated();
        if (!color_stop_type) return std::unexpected{color_stop_type.error()};
        if (color_stop_type.value().type_id != "Clry") return std::unexpected{"Failed to parse \"Clry\""};
        auto location = parseInt32WithID("Lctn");
        if (!location) return std::unexpected{"Failed to parse \"Lctn\""};
        auto midpoint = parseInt32WithID("Mdpn");
        if (!midpoint) return std::unexpected{"Failed to parse \"Mdpn\""};
        return ColorStopObject{
            static_cast<double>(location.value()),
            static_cast<double>(midpoint.value()),
            color_stop_type.value().value_id,
            color_object.value()};
    }

    std::expected<ColorStops, std::string> parseColorStops()
    {
        if (auto err = expectID("Clrs"); !err) return std::unexpected{err.error()};
        auto list_item_num = parseListItemNum();
        if (!list_item_num) return std::unexpected{list_item_num.error()};
        ColorStops color_stops;
        color_stops.item_num = list_item_num.value();
        color_stops.color_stop_objects.resize(color_stops.item_num);
        for (auto& object : color_stops.color_stop_objects) {
            auto stop = parseColorStopObject();
            if (!stop) return std::unexpected{stop.error()};
            object = std::move(stop.value());
        }
        return color_stops;
    }

    std::expected<TransparencyStopObject, std::string> parseTransparencyStopObject()
    {
        auto objc = parseObject();
        if (!objc) return std::unexpected{objc.error()};
        if (objc.value().class_.id != "TrnS") return std::unexpected{"Failed to parse \"TrnS\""};
        auto opacity = parseUnitDoubleWithID("#Prc", "Opct");
        if (!opacity) return std::unexpected{opacity.error()};
        auto location = parseInt32WithID("Lctn");
        if (!location) return std::unexpected{location.error()};
        auto midpoint = parseInt32WithID("Mdpn");
        if (!midpoint) return std::unexpected{midpoint.error()};
        return TransparencyStopObject{location.value(), midpoint.value(), opacity.value()};
    }

    std::expected<TransparencyStops, std::string> parseTransparencyStops()
    {
        if (auto err = expectID("Trns"); !err) return std::unexpected{err.error()};
        auto list_item_num = parseListItemNum();
        if (!list_item_num) return std::unexpected{list_item_num.error()};
        TransparencyStops transparency_stops;
        transparency_stops.transparency_stop_objects.resize(list_item_num.value());
        for (auto& e : transparency_stops.transparency_stop_objects) {
            auto stop = parseTransparencyStopObject();
            if (!stop) return std::unexpected{stop.error()};
            e = std::move(stop.value());
        }
        return transparency_stops;
    }

    std::expected<CustomStopsGradientObject, std::string> parseCustomStopsGradientObject()
    {
        auto interpolation = parseInterpolation();
        if (!interpolation) return std::unexpected{interpolation.error()};
        auto color_stops = parseColorStops();
        if (!color_stops) return std::unexpected{color_stops.error()};
        auto transparency_stops = parseTransparencyStops();
        if (!transparency_stops) return std::unexpected{transparency_stops.error()};
        return CustomStopsGradientObject{
            interpolation.value(),
            std::move(color_stops.value()),
            std::move(transparency_stops.value())};
    }

    std::expected<ColorNoiseGradientObject, std::string> parseColorNoiseGradientObject()
    {
        ColorNoiseGradientObject obj;
        if (auto err = expectID("ShTr"); !err) return std::unexpected{err.error()};
        auto show_transparency = parseBool();
        if (!show_transparency) return std::unexpected{show_transparency.error()};
        obj.show_transparency = show_transparency.value();
        if (auto err = expectID("VctC"); !err) return std::unexpected{err.error()};
        auto vector_color = parseBool();
        if (!vector_color) return std::unexpected{vector_color.error()};
        obj.vector_color = vector_color.value();
        if (auto err = expectID("ClrS"); !err) return std::unexpected{err.error()};
        auto color_space = parseEnumeratedWithTypeID("ClrS");
        if (!color_space) return std::unexpected{color_space.error()};
        obj.color_space  = color_space.value();
        auto random_seed = parseInt32WithID("RndS");
        if (!random_seed) return std::unexpected{random_seed.error()};
        obj.random_seed = random_seed.value();
        auto smoothness = parseInt32WithID("Smth");
        if (!smoothness) return std::unexpected{smoothness.error()};
        obj.smoothness = smoothness.value();
        if (auto err = expectID("Mnm "); !err) return std::unexpected{err.error()};
        [[maybe_unused]] auto min_list_num = parseListItemNum();
        for (auto& e : obj.minimum_values) {
            auto value = parseDouble();
            if (!value) return std::unexpected{value.error()};
            e = value.value();
        }
        if (auto err = expectID("Mxm "); !err) return std::unexpected{err.error()};
        [[maybe_unused]] auto max_list_num = parseListItemNum();
        for (auto& e : obj.maximum_values) {
            auto value = parseDouble();
            if (!value) return std::unexpected{value.error()};
            e = value.value();
        }
        return obj;
    }

    std::expected<Gradient, std::string> parseGradient()
    {
        if (auto objc = parseObject(); !objc) return std::unexpected{objc.error()};
        if (auto err = expectID("Grad"); !err) return std::unexpected{err.error()};
        if (auto objc = parseObject(); !objc) return std::unexpected{objc.error()};
        auto gradient_name = parseName();
        if (!gradient_name) return std::unexpected{gradient_name.error()};
        auto gradient_form = parseGradientForm();
        if (!gradient_form) return std::unexpected{gradient_form.error()};
        Gradient gradient;
        gradient.gradient_name = gradient_name.value();
        gradient.gradient_form = gradient_form.value().value_id;
        if (gradient_form.value().value_id == "CstS") {
            auto obj = parseCustomStopsGradientObject();
            if (!obj) return std::unexpected{obj.error()};
            gradient.gradient_object = std::move(obj.value());
        } else if (gradient_form.value().value_id == "ClNs") {
            auto obj = parseColorNoiseGradientObject();
            if (!obj) return std::unexpected{obj.error()};
            gradient.gradient_object = std::move(obj.value());
        } else {
            return std::unexpected{std::format("Unknown gradient form \"{}\"", gradient_form.value().value_id)};
        }
        return gradient;
    }

    std::expected<GradientList, std::string> parseGradientList()
    {
        if (auto err = expectID("GrdL"); !err) return std::unexpected{err.error()};
        auto list_item_num = parseListItemNum();
        if (!list_item_num) return std::unexpected{list_item_num.error()};
        GradientList gradient_list;
        gradient_list.gradient_list.resize(list_item_num.value());
        for (auto& e : gradient_list.gradient_list) {
            auto gradient = parseGradient();
            if (!gradient) return std::unexpected{gradient.error()};
            e = std::move(gradient.value());
        }
        return gradient_list;
    }

    std::expected<GRD, std::string> parseGRD()
    {
        auto header = parseHeader();
        if (!header) return std::unexpected{header.error()};
        if (header.value().signature != "8BGR") return std::unexpected{"Unsupported file format"};
        if (header.value().version != 5) return std::unexpected{"Unsupported version"};
        auto descripter_object = parseDescripterObject();
        if (!descripter_object) return std::unexpected{descripter_object.error()};
        auto gradient_list = parseGradientList();
        if (!gradient_list) return std::unexpected{gradient_list.error()};
        return GRD{header.value(), descripter_object.value(), std::move(gradient_list.value())};
    }

private:
    BinaryReader reader_;
};

// ============================================================
// GrdWriter — GRD オブジェクトを .grd ファイルとして書き込む
// ============================================================

class GrdWriter {
public:
    explicit GrdWriter(std::ofstream& file) : writer_(file) {}

#define GRD_TRY(expr)                                     \
    if (auto _err = (expr); !_err) return std::unexpected \
        {                                                 \
            _err.error()                                  \
        }

    std::expected<void, std::string> writeInt32(int32_t value)
    {
        GRD_TRY(writer_.writeItemType("long"));
        GRD_TRY(writer_.writeIntBE(value));
        return {};
    }

    std::expected<void, std::string> writeInt32WithID(std::string_view id, int32_t value)
    {
        GRD_TRY(writer_.writeID(id));
        GRD_TRY(writeInt32(value));
        return {};
    }

    std::expected<void, std::string> writeBool(bool value)
    {
        GRD_TRY(writer_.writeItemType("bool"));
        GRD_TRY(writer_.writeBoolean(value));
        return {};
    }

    std::expected<void, std::string> writeDouble(double value)
    {
        GRD_TRY(writer_.writeItemType("doub"));
        GRD_TRY(writer_.writeDoubleBE(value));
        return {};
    }

    std::expected<void, std::string> writeDoubleWithID(std::string_view id, double value)
    {
        GRD_TRY(writer_.writeID(id));
        GRD_TRY(writeDouble(value));
        return {};
    }

    std::expected<void, std::string> writeUnitDouble(std::string_view unit_id, double value)
    {
        GRD_TRY(writer_.writeItemType("UntF"));
        GRD_TRY(writer_.writeItemType(unit_id));
        GRD_TRY(writer_.writeDoubleBE(value));
        return {};
    }

    std::expected<void, std::string> writeUnitDoubleWithID(std::string_view id, std::string_view unit_id, double value)
    {
        GRD_TRY(writer_.writeID(id));
        GRD_TRY(writeUnitDouble(unit_id, value));
        return {};
    }

    std::expected<void, std::string> writeRawData(const std::vector<std::byte>& data)
    {
        GRD_TRY(writer_.writeItemType("tdta"));
        GRD_TRY(writer_.writeIntBE(static_cast<uint32_t>(data.size())));
        GRD_TRY(writer_.writeRawBytes(data));
        return {};
    }

    std::expected<void, std::string> writeUnicodeString(std::string_view text)
    {
        GRD_TRY(writer_.writeItemType("TEXT"));
        GRD_TRY(writer_.writeUTF16BE(text));
        return {};
    }

    std::expected<void, std::string> writeListHeader(std::string_view id, int32_t item_num)
    {
        GRD_TRY(writer_.writeID(id));
        GRD_TRY(writer_.writeItemType("VlLs"));
        GRD_TRY(writer_.writeIntBE(item_num));
        return {};
    }

    std::expected<void, std::string> writeEnumerated(std::string_view type_id, std::string_view value_id)
    {
        GRD_TRY(writer_.writeItemType("enum"));
        GRD_TRY(writer_.writeID(type_id));
        GRD_TRY(writer_.writeID(value_id));
        return {};
    }

    std::expected<void, std::string> writeObjectHeader(std::string_view class_name, std::string_view class_id, uint32_t key_item_num)
    {
        GRD_TRY(writer_.writeItemType("Objc"));
        GRD_TRY(writer_.writeUTF16BE(class_name));
        GRD_TRY(writer_.writeID(class_id));
        GRD_TRY(writer_.writeIntBE(key_item_num));
        return {};
    }

    std::expected<void, std::string> writeName(std::string_view name)
    {
        GRD_TRY(writer_.writeID("Nm  "));
        GRD_TRY(writeUnicodeString(name));
        return {};
    }

    std::expected<void, std::string> writeHeader(const Header& header)
    {
        GRD_TRY(writer_.writeItemType(header.signature));
        GRD_TRY(writer_.writeIntBE(header.version));
        GRD_TRY(writer_.writeIntBE(header.descriptor_version));
        return {};
    }

    std::expected<void, std::string> writeDescripterObject(const DescripterObject& obj)
    {
        GRD_TRY(writer_.writeUTF16BE(""));
        GRD_TRY(writer_.writeID("null"));
        GRD_TRY(writer_.writeIntBE(obj.key_item_num));
        return {};
    }

    std::expected<void, std::string> writeRGBC(const RGBC& color)
    {
        GRD_TRY(writeDoubleWithID("Rd  ", color.red));
        GRD_TRY(writeDoubleWithID("Grn ", color.green));
        GRD_TRY(writeDoubleWithID("Bl  ", color.blue));
        return {};
    }

    std::expected<void, std::string> writeCMYC(const CMYC& color)
    {
        GRD_TRY(writeDoubleWithID("Cyn ", color.cyan));
        GRD_TRY(writeDoubleWithID("Mgnt", color.magenta));
        GRD_TRY(writeDoubleWithID("Ylw ", color.yellow));
        GRD_TRY(writeDoubleWithID("Blck", color.black));
        return {};
    }

    std::expected<void, std::string> writeGrsc(const Grsc& color)
    {
        GRD_TRY(writeDoubleWithID("Gry ", color.gray));
        return {};
    }

    std::expected<void, std::string> writeHSBC(const HSBC& color)
    {
        GRD_TRY(writeUnitDoubleWithID("H   ", "#Ang", color.hue));
        GRD_TRY(writeDoubleWithID("Strt", color.saturate));
        GRD_TRY(writeDoubleWithID("Brgh", color.brightness));
        return {};
    }

    std::expected<void, std::string> writeLbCl(const LbCl& color)
    {
        GRD_TRY(writeDoubleWithID("Lmnc", color.luminance));
        GRD_TRY(writeDoubleWithID("A   ", color.a));
        GRD_TRY(writeDoubleWithID("B   ", color.b));
        return {};
    }

    std::expected<void, std::string> writeBkCl(const BookColor& color)
    {
        GRD_TRY(writer_.writeID("Bk  "));
        GRD_TRY(writeUnicodeString(color.book_name));
        GRD_TRY(writeName(color.color_name));
        GRD_TRY(writer_.writeID("bookID"));
        GRD_TRY(writeInt32(color.book_id));
        GRD_TRY(writer_.writeID("bookKey"));
        GRD_TRY(writeRawData(color.book_key));
        return {};
    }

    static uint32_t colorKeyItemNum(std::string_view color_type)
    {
        if (color_type == "BkCl") return 4;
        if (color_type == "CMYC") return 4;
        if (color_type == "Grsc") return 1;
        if (color_type == "HSBC") return 3;
        if (color_type == "LbCl") return 3;
        if (color_type == "RGBC") return 3;
        return 0;
    }

    struct WriteColorObjectVariant {
        GrdWriter& w;
        std::expected<void, std::string> operator()(const BookColor& c) { return w.writeBkCl(c); }
        std::expected<void, std::string> operator()(const CMYC& c) { return w.writeCMYC(c); }
        std::expected<void, std::string> operator()(const Grsc& c) { return w.writeGrsc(c); }
        std::expected<void, std::string> operator()(const HSBC& c) { return w.writeHSBC(c); }
        std::expected<void, std::string> operator()(const LbCl& c) { return w.writeLbCl(c); }
        std::expected<void, std::string> operator()(const RGBC& c) { return w.writeRGBC(c); }
    };

    std::expected<void, std::string> writeColorObject(const ColorObject& color_object)
    {
        GRD_TRY(writeObjectHeader("", color_object.color_type, colorKeyItemNum(color_object.color_type)));
        GRD_TRY(std::visit(WriteColorObjectVariant{*this}, color_object.color_object_variant));
        return {};
    }

    std::expected<void, std::string> writeColorStopObject(const ColorStopObject& stop)
    {
        GRD_TRY(writeObjectHeader("", "Clrt", 4));
        GRD_TRY(writer_.writeID("Clr "));
        GRD_TRY(writeColorObject(stop.color_object));
        GRD_TRY(writer_.writeID("Type"));
        GRD_TRY(writeEnumerated("Clry", stop.type));
        GRD_TRY(writeInt32WithID("Lctn", static_cast<int32_t>(stop.location)));
        GRD_TRY(writeInt32WithID("Mdpn", static_cast<int32_t>(stop.midpoint)));
        return {};
    }

    std::expected<void, std::string> writeColorStops(const ColorStops& color_stops)
    {
        GRD_TRY(writeListHeader("Clrs", color_stops.item_num));
        for (const auto& stop : color_stops.color_stop_objects) {
            GRD_TRY(writeColorStopObject(stop));
        }
        return {};
    }

    std::expected<void, std::string> writeTransparencyStopObject(const TransparencyStopObject& stop)
    {
        GRD_TRY(writeObjectHeader("", "TrnS", 3));
        GRD_TRY(writeUnitDoubleWithID("Opct", "#Prc", stop.opacity));
        GRD_TRY(writeInt32WithID("Lctn", stop.location));
        GRD_TRY(writeInt32WithID("Mdpn", stop.midpoint));
        return {};
    }

    std::expected<void, std::string> writeTransparencyStops(const TransparencyStops& transparency_stops)
    {
        const int32_t item_num = static_cast<int32_t>(transparency_stops.transparency_stop_objects.size());
        GRD_TRY(writeListHeader("Trns", item_num));
        for (const auto& stop : transparency_stops.transparency_stop_objects) {
            GRD_TRY(writeTransparencyStopObject(stop));
        }
        return {};
    }

    std::expected<void, std::string> writeCustomStopsGradientObject(const CustomStopsGradientObject& obj)
    {
        GRD_TRY(writer_.writeID("Intr"));
        GRD_TRY(writeDouble(obj.interpolation));
        GRD_TRY(writeColorStops(obj.color_stops));
        GRD_TRY(writeTransparencyStops(obj.transparency_stops));
        return {};
    }

    std::expected<void, std::string> writeColorNoiseGradientObject(const ColorNoiseGradientObject& obj)
    {
        GRD_TRY(writer_.writeID("ShTr"));
        GRD_TRY(writeBool(obj.show_transparency));
        GRD_TRY(writer_.writeID("VctC"));
        GRD_TRY(writeBool(obj.vector_color));
        GRD_TRY(writer_.writeID("ClrS"));
        GRD_TRY(writeEnumerated("ClrS", obj.color_space));
        GRD_TRY(writeInt32WithID("RndS", obj.random_seed));
        GRD_TRY(writeInt32WithID("Smth", obj.smoothness));
        GRD_TRY(writeListHeader("Mnm ", static_cast<int32_t>(obj.minimum_values.size())));
        for (double v : obj.minimum_values) {
            GRD_TRY(writeDouble(v));
        }
        GRD_TRY(writeListHeader("Mxm ", static_cast<int32_t>(obj.maximum_values.size())));
        for (double v : obj.maximum_values) {
            GRD_TRY(writeDouble(v));
        }
        return {};
    }

    static uint32_t gradientObjectKeyItemNum(std::string_view gradient_form)
    {
        if (gradient_form == "CstS") return 3;
        if (gradient_form == "ClNs") return 7;
        return 0;
    }

    struct WriteGradientObject {
        GrdWriter& w;
        std::expected<void, std::string> operator()(const CustomStopsGradientObject& g) { return w.writeCustomStopsGradientObject(g); }
        std::expected<void, std::string> operator()(const ColorNoiseGradientObject& g) { return w.writeColorNoiseGradientObject(g); }
    };

    std::expected<void, std::string> writeGradient(const Gradient& gradient)
    {
        const char* class_name = "Gradient";
        GRD_TRY(writeObjectHeader(class_name, "Grdn", 1));
        GRD_TRY(writer_.writeID("Grad"));
        const uint32_t inner_key_num = 2 + gradientObjectKeyItemNum(gradient.gradient_form);
        GRD_TRY(writeObjectHeader(class_name, "Grdn", inner_key_num));
        GRD_TRY(writeName(gradient.gradient_name));
        GRD_TRY(writer_.writeID("GrdF"));
        GRD_TRY(writeEnumerated("GrdF", gradient.gradient_form));
        GRD_TRY(std::visit(WriteGradientObject{*this}, gradient.gradient_object));
        return {};
    }

    std::expected<void, std::string> writeGradientList(const GradientList& gradient_list)
    {
        const int32_t item_num = static_cast<int32_t>(gradient_list.gradient_list.size());
        GRD_TRY(writeListHeader("GrdL", item_num));
        for (const auto& gradient : gradient_list.gradient_list) {
            GRD_TRY(writeGradient(gradient));
        }
        return {};
    }

    std::expected<void, std::string> writeGRD(const GRD& grd)
    {
        GRD_TRY(writeHeader(grd.header));
        GRD_TRY(writeDescripterObject(grd.descripter_object));
        GRD_TRY(writeGradientList(grd.gradient_list));
        return {};
    }

#undef GRD_TRY

private:
    BinaryWriter writer_;
};

}  // namespace

std::expected<GRD, std::string> parseGRD(const std::filesystem::path& file_path)
{
    std::ifstream file(file_path, std::ios::binary);
    if (!file) return std::unexpected{"Failed to load the file"};
    GrdParser parser(file);
    return parser.parseGRD();
}

std::expected<void, std::string> writeGRD(const GRD& grd, const std::filesystem::path& file_path)
{
    std::ofstream file(file_path, std::ios::binary);
    if (!file) return std::unexpected{"Failed to open the file for writing"};
    GrdWriter writer(file);
    return writer.writeGRD(grd);
}

}  // namespace grd
