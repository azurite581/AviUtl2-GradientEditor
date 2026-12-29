#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <expected>
#include <string>
#include <variant>
#include <vector>

#include "gradient/gradient.h"
#include "gradient/gradient_types.h"

namespace rendering {

class GradientRenderer {
public:
    static constexpr uint32_t MAX_MARKER_COUNT = gradient::MAX_MARKER_COUNT;

    struct PixelConstantBuffer {
        struct GradientInfo {
            struct Color {
                float r{}, g{}, b{}, a{};
            };
            Color start_color{};
            Color stop_color{};
            float start_pos{};
            float stop_pos{};
            float ratio{};
            float pad{};
        } gradient[MAX_MARKER_COUNT];
        int32_t gradient_num{};
        int32_t gradient_type{};
        int32_t interp_dir{};
        float blur_width{};
        float texture_size[2]{};
        float gradient_display_size[2]{};
        struct AlphaMarkerInfo {
            float start_pos{};
            float stop_pos{};
            float start_value{};
            float stop_value{};
            float mid_ratio{};
            float pad[3] = {0.0f, 0.0f, 0.0f};
        } alpha_stops[MAX_MARKER_COUNT];
        int32_t alpha_sec_num{};
        float alpha_blur_width{};
        float pad[2]{};
    };

    struct RenderResources {
        Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex_shader = nullptr;
        Microsoft::WRL::ComPtr<ID3D11Buffer> vertex_buffer       = nullptr;
        Microsoft::WRL::ComPtr<ID3D11InputLayout> input_layout   = nullptr;
        Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel_shader   = nullptr;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler_state = nullptr;
        Microsoft::WRL::ComPtr<ID3D11BlendState> blend_state     = nullptr;

        void cleanup();
    };

    static bool init(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
        RenderResources& resources);

    static PixelConstantBuffer buildConstantBuffer(
        const gradient::Gradient& gradient,
        int32_t texture_width,
        int32_t texture_height,
        float display_width,
        float display_height);

    static std::expected<std::monostate, std::string> createSolidColorTexture(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        uint64_t width,
        uint64_t height,
        const uint32_t color[4],
        ID3D11RenderTargetView** out_rtv,
        ID3D11ShaderResourceView** out_srv);

    static std::expected<std::monostate, std::string> initPixelConstantBuffer(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        Microsoft::WRL::ComPtr<ID3D11Buffer>& pixel_constant_buffer);

    static std::expected<std::monostate, std::string> updatePixelConstantBuffer(
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
        ID3D11Buffer* pixel_constant_buffer,
        const PixelConstantBuffer* buffer_values);

    static void runOffscreenRendering(
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
        const RenderResources& resources,
        ID3D11Buffer* pixel_constant_buffer,
        const PixelConstantBuffer* buffer_values,
        uint32_t width,
        uint32_t height,
        ID3D11RenderTargetView* rtv,
        ID3D11ShaderResourceView* srv);

    static std::expected<gradient::Color4, std::string> readPixelColorFromTexture2D(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
        ID3D11Texture2D* source_texture,
        int32_t x,
        int32_t y);

private:
    struct Vertex {
        float pos[3];
        float uv[2];
    };

    static std::expected<std::monostate, std::string> createPixelShader(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        ID3D11PixelShader** out_pixel_shader);

    static std::expected<std::monostate, std::string> initVertexBuffer(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        ID3D11Buffer** out_vertex_buffer,
        ID3D11InputLayout** out_input_layout);

    static std::expected<std::monostate, std::string> createVertexShader(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        ID3D11VertexShader** out_vertex_shader,
        ID3D11Buffer** out_vertex_buffer,
        ID3D11InputLayout** out_input_layout);

    static std::expected<std::monostate, std::string> createBlendState(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        ID3D11BlendState** out_blend_state);

    static std::expected<std::monostate, std::string> createSamplerState(
        Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
        ID3D11SamplerState** out_sampler_state);
};

}  // namespace rendering
