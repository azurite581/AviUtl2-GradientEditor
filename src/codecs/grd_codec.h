#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <variant>
#include <vector>

namespace grd {

struct Class {
    std::string name;
    std::string id;
};

struct Object {
    Class class_;
    uint32_t key_item_num{};
};

struct Enumerated {
    std::string type_id;
    std::string value_id;
};

struct BookColor {
    std::string book_name{};
    std::string color_name{};
    int32_t book_id{};
    std::vector<std::byte> book_key{};
};

struct HSBC {
    double hue{};
    double saturate{};
    double brightness{};
};

struct RGBC {
    double red{};
    double green{};
    double blue{};
};

struct CMYC {
    double cyan{};
    double magenta{};
    double yellow{};
    double black{};
};

struct Grsc {
    double gray{};
};

struct LbCl {
    double luminance{};
    double a{};
    double b{};
};

using ColorObjectVariant = std::variant<BookColor, CMYC, Grsc, HSBC, LbCl, RGBC>;

struct ColorObject {
    std::string color_type;
    ColorObjectVariant color_object_variant;
};

struct ColorStopObject {
    double location{};
    double midpoint{};
    std::string type;
    ColorObject color_object;
};

struct TransparencyStopObject {
    int32_t location{};
    int32_t midpoint{};
    double opacity{};
};

struct ColorStops {
    int32_t item_num{};
    std::vector<ColorStopObject> color_stop_objects{};
};

struct TransparencyStops {
    std::vector<TransparencyStopObject> transparency_stop_objects;
};

struct CustomStopsGradientObject {
    double interpolation{};
    ColorStops color_stops{};
    TransparencyStops transparency_stops{};
};

struct ColorNoiseGradientObject {
    bool show_transparency{};
    bool vector_color{};
    std::string color_space;
    int32_t random_seed{};
    int32_t smoothness{};
    std::array<double, 4> minimum_values{};
    std::array<double, 4> maximum_values{};
};

using GradientObject = std::variant<CustomStopsGradientObject, ColorNoiseGradientObject>;

struct Gradient {
    std::string gradient_name;
    std::string gradient_form;
    GradientObject gradient_object;
};

struct GradientList {
    std::vector<Gradient> gradient_list;
};

struct Header {
    std::string signature{};
    uint16_t version{};
    uint32_t descriptor_version{};
};

struct DescripterObject {
    int32_t key_item_num{};
};

struct GRD {
    Header header;
    DescripterObject descripter_object;
    GradientList gradient_list;
};

std::expected<GRD, std::string> parseGRD(const std::filesystem::path& file_path);
std::expected<void, std::string> writeGRD(const GRD& grd, const std::filesystem::path& file_path);

}  // namespace grd
