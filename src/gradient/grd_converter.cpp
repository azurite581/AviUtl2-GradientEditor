#include "gradient/grd_converter.h"

#include <format>
#include <numbers>

#include "utils/color_conv.h"

namespace gradient {
namespace {

struct Vec4f {
    float x, y, z, w;
};

}  // namespace

GrdImportResult grdToPresets(const grd::GRD& grd_data, const std::string& category_name)
{
    GrdImportResult result;

    for (const auto& grad : grd_data.gradient_list.gradient_list) {
        GradientPreset preset;
        preset.name     = grad.gradient_name;
        preset.category = category_name;

        preset.alpha_blur_width   = 1.0f;
        preset.color_space        = 0;
        preset.interpolation_path = 0;

        bool conversion_completed = true;
        if (grad.gradient_form == "CstS" && grad.gradient_object.index() == 0) {
            const auto& solid_grad  = std::get<0>(grad.gradient_object);
            preset.color_blur_width = 1.0f;

            std::vector<ColorMarkerEntry> color_markers;
            for (int32_t j = 0; j < solid_grad.color_stops.item_num; ++j) {
                const auto& col = solid_grad.color_stops.color_stop_objects[static_cast<size_t>(j)];

                ColorMarkerEntry color_marker;
                color_marker.position = static_cast<float>(col.location / 4096.0);
                color_marker.midpoint = static_cast<float>(col.midpoint / 100.0);

                // using ColorObjectVariant = std::variant<BookColor, CMYC, Grsc, HSBC, LbCl, RGBC>;
                const int32_t color_type_index = static_cast<int32_t>(col.color_object.color_object_variant.index());
                switch (color_type_index) {
                    case 0:  // BookColor
                        result.messages.push_back("BookColor stop is not supported.\n");
                        conversion_completed = false;
                        break;
                    case 1:  // CMYC
                        result.messages.push_back("CMYK stop is not supported.\n");
                        conversion_completed = false;
                        break;
                    case 2:  // Grsc
                    {
                        const auto& gray    = std::get<2>(col.color_object.color_object_variant);
                        const auto u32_gray = static_cast<uint32_t>((gray.gray / 100.0) * 255.0 + 0.5);
                        const auto u32_rgba = color_conv::vec4Rgba2u32Rgba(Vec4f{static_cast<float>(u32_gray), static_cast<float>(u32_gray), static_cast<float>(u32_gray), 255.0f});
                        color_marker.color  = std::format("0x{:08X}", u32_rgba);
                        break;
                    }
                    case 3:  // HSBC
                    {
                        const auto& hsb = std::get<3>(col.color_object.color_object_variant);
                        auto norm_srgb  = color_conv::hsv2srgb({hsb.hue * std::numbers::pi / 180.0, hsb.saturate / 100.0, hsb.brightness / 100.0});
                        norm_srgb.norm();
                        const auto u32_rgba = color_conv::vec4normRgba2u32Rgba(Vec4f{static_cast<float>(norm_srgb.r), static_cast<float>(norm_srgb.g), static_cast<float>(norm_srgb.b), 1.0f});
                        color_marker.color  = std::format("0x{:08X}", u32_rgba);
                        break;
                    }
                    case 4:  // LbCl
                    {
                        const auto& lab = std::get<4>(col.color_object.color_object_variant);
                        auto norm_srgb  = color_conv::d50lab2srgb({lab.luminance, lab.a, lab.b});
                        norm_srgb.norm();
                        const auto u32_rgba = color_conv::vec4normRgba2u32Rgba(Vec4f{static_cast<float>(norm_srgb.r), static_cast<float>(norm_srgb.g), static_cast<float>(norm_srgb.b), 1.0f});
                        color_marker.color  = std::format("0x{:08X}", u32_rgba);
                        break;
                    }
                    case 5:  // RGBC
                    {
                        const auto& rgb     = std::get<5>(col.color_object.color_object_variant);
                        const auto u32_rgba = color_conv::vec4Rgba2u32Rgba(Vec4f{static_cast<float>(rgb.red), static_cast<float>(rgb.green), static_cast<float>(rgb.blue), 255.0f});
                        color_marker.color  = std::format("0x{:08X}", u32_rgba);
                        break;
                    }
                    default:
                        result.messages.push_back("Unknown color type.\n");
                        conversion_completed = false;
                        break;
                }
                color_markers.push_back(std::move(color_marker));
            }

            if (!conversion_completed) {
                continue;
            }
            preset.color_markers = std::move(color_markers);

            std::vector<AlphaMarkerEntry> alpha_markers;
            for (const auto& transparency : solid_grad.transparency_stops.transparency_stop_objects) {
                AlphaMarkerEntry alpha_marker;
                alpha_marker.alpha    = static_cast<float>(transparency.opacity / 100.0);
                alpha_marker.position = static_cast<float>(transparency.location / 4096.0);
                alpha_marker.midpoint = static_cast<float>(transparency.midpoint / 100.0);
                alpha_markers.push_back(alpha_marker);
            }
            preset.alpha_markers = std::move(alpha_markers);
        } else {
            result.messages.push_back("Noise gradients are not supported.\n");
            continue;
        }

        if (conversion_completed) {
            result.presets.push_back(std::move(preset));
        }
    }

    result.messages.push_back(std::format("Number of gradient presets loaded: {}\n", result.presets.size()));
    return result;
}

std::expected<grd::GRD, std::string> presetsToGrd(const std::vector<GradientPreset>& presets)
{
    grd::GRD grd_out;
    grd_out.header = {
        .signature          = "8BGR",
        .version            = 5,
        .descriptor_version = 16,
    };
    grd_out.descripter_object = {.key_item_num = 1};

    std::vector<grd::Gradient> gradient_list;
    gradient_list.reserve(presets.size());
    for (const auto& g : presets) {
        grd::Gradient grd_gradient;
        grd_gradient.gradient_name = g.name;
        grd_gradient.gradient_form = "CstS";

        grd::CustomStopsGradientObject grd_gradient_object;
        grd_gradient_object.interpolation = 4096.0;

        grd::ColorStops color_stops;
        color_stops.item_num = static_cast<int32_t>(g.color_markers.size());
        color_stops.color_stop_objects.resize(g.color_markers.size());
        for (size_t j = 0; j < g.color_markers.size(); ++j) {
            auto& cso    = color_stops.color_stop_objects[j];
            cso.type     = "UsrS";
            cso.location = static_cast<double>(static_cast<int32_t>(g.color_markers[j].position * 4096.0f));
            cso.midpoint = static_cast<double>(static_cast<int32_t>(g.color_markers[j].midpoint * 100.0f));

            grd::RGBC rgbc;
            uint32_t t = std::stoul(g.color_markers[j].color, nullptr, 16);
            auto rgba  = color_conv::hexRgba2rgba(t);
            rgbc.red   = rgba.r;
            rgbc.green = rgba.g;
            rgbc.blue  = rgba.b;

            cso.color_object.color_type           = "RGBC";
            cso.color_object.color_object_variant = rgbc;
        }
        grd_gradient_object.color_stops = std::move(color_stops);

        grd::TransparencyStops trns_stops;
        for (const auto& alpha : g.alpha_markers) {
            grd::TransparencyStopObject trns_stop_object;
            trns_stop_object.location = static_cast<int32_t>(alpha.position * 4096.0f);
            trns_stop_object.midpoint = static_cast<int32_t>(alpha.midpoint * 100.0f);
            trns_stop_object.opacity  = alpha.alpha * 100.0;
            trns_stops.transparency_stop_objects.push_back(trns_stop_object);
        }
        grd_gradient_object.transparency_stops = std::move(trns_stops);

        grd_gradient.gradient_object = std::move(grd_gradient_object);
        gradient_list.push_back(std::move(grd_gradient));
    }

    grd_out.gradient_list.gradient_list = std::move(gradient_list);
    return grd_out;
}

}  // namespace gradient
