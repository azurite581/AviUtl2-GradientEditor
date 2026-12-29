#include "rendering/gradient_renderer.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace {
#include "shaders/pixel_shader.h"
#include "shaders/vertex_shader.h"

class D3DStateSaver {
public:
    explicit D3DStateSaver(Microsoft::WRL::ComPtr<ID3D11DeviceContext> context) : m_ctx{std::move(context)}
    {
        m_ctx->OMGetRenderTargets(1, &m_old_rtv, &m_old_dsv);
        m_ctx->RSGetViewports(&m_num_viewports, &m_old_viewport);
        m_ctx->OMGetBlendState(&m_old_blend_state, m_old_blend_factor, &m_old_sample_mask);
    }

    ~D3DStateSaver()
    {
        m_ctx->OMSetRenderTargets(1, &m_old_rtv, m_old_dsv);
        m_ctx->RSSetViewports(1, &m_old_viewport);
        m_ctx->OMSetBlendState(m_old_blend_state, m_old_blend_factor, m_old_sample_mask);
        if (m_old_rtv) m_old_rtv->Release();
        if (m_old_dsv) m_old_dsv->Release();
        if (m_old_blend_state) m_old_blend_state->Release();
    }

private:
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_ctx;
    ID3D11RenderTargetView* m_old_rtv   = nullptr;
    ID3D11DepthStencilView* m_old_dsv   = nullptr;
    ID3D11BlendState* m_old_blend_state = nullptr;
    float m_old_blend_factor[4]{};
    UINT m_old_sample_mask = 0;
    D3D11_VIEWPORT m_old_viewport{};
    UINT m_num_viewports = 1;
};

}  // namespace

namespace rendering {

void GradientRenderer::RenderResources::cleanup()
{
    vertex_shader.Reset();
    vertex_buffer.Reset();
    input_layout.Reset();
    pixel_shader.Reset();
    sampler_state.Reset();
    blend_state.Reset();
}

bool GradientRenderer::init(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
    RenderResources& resources)
{
    if (!d3d_device) {
        ::OutputDebugStringA("Direct3D11 device is null\n");
        return false;
    }
    if (!d3d_device_context) {
        ::OutputDebugStringA("Direct3D11 device context is null\n");
        return false;
    }

    if (!resources.pixel_shader) {
        auto result = createPixelShader(d3d_device, resources.pixel_shader.ReleaseAndGetAddressOf());
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
            return false;
        }
    }

    if (!resources.vertex_shader) {
        auto result = createVertexShader(
            d3d_device,
            resources.vertex_shader.ReleaseAndGetAddressOf(),
            resources.vertex_buffer.ReleaseAndGetAddressOf(),
            resources.input_layout.ReleaseAndGetAddressOf());
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
            return false;
        }
    }

    if (!resources.sampler_state) {
        auto result = createSamplerState(d3d_device, resources.sampler_state.ReleaseAndGetAddressOf());
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
            return false;
        }
    }

    if (!resources.blend_state) {
        auto result = createBlendState(d3d_device, resources.blend_state.ReleaseAndGetAddressOf());
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
            return false;
        }
    }

    return true;
}

GradientRenderer::PixelConstantBuffer GradientRenderer::buildConstantBuffer(
    const gradient::Gradient& gradient,
    int32_t texture_width,
    int32_t texture_height,
    float display_width,
    float display_height)
{
    PixelConstantBuffer buffer_values{};

    const auto& markers = gradient.color_markers.getMarkers();
    const auto color_sec_count =
        (markers.size() >= 2) ? static_cast<int32_t>((std::min)(markers.size() - 1, static_cast<size_t>(MAX_MARKER_COUNT))) : 0;
    for (int32_t i = 0; i < color_sec_count; ++i) {
        const auto idx                        = static_cast<size_t>(i);
        buffer_values.gradient[i].start_pos   = markers[idx].pos;
        buffer_values.gradient[i].stop_pos    = markers[idx + 1].pos;
        buffer_values.gradient[i].start_color = {
            markers[idx].value.r, markers[idx].value.g, markers[idx].value.b, markers[idx].value.a};
        buffer_values.gradient[i].stop_color = {
            markers[idx + 1].value.r, markers[idx + 1].value.g, markers[idx + 1].value.b, markers[idx + 1].value.a};
        buffer_values.gradient[i].ratio = markers[idx].midpoint.ratio;
    }
    buffer_values.gradient_num             = color_sec_count;
    buffer_values.gradient_type            = gradient.color_space;
    buffer_values.interp_dir               = gradient.interp_dir;
    buffer_values.blur_width               = gradient.blur_width;
    buffer_values.texture_size[0]          = static_cast<float>(texture_width);
    buffer_values.texture_size[1]          = static_cast<float>(texture_height);
    buffer_values.gradient_display_size[0] = display_width;
    buffer_values.gradient_display_size[1] = display_height;

    const auto& alpha_markers = gradient.alpha_markers.getMarkers();
    const auto alpha_sec_count =
        (alpha_markers.size() >= 2) ? static_cast<int32_t>((std::min)(alpha_markers.size() - 1, static_cast<size_t>(MAX_MARKER_COUNT))) : 0;
    for (int32_t i = 0; i < alpha_sec_count; ++i) {
        const auto idx                           = static_cast<size_t>(i);
        buffer_values.alpha_stops[i].start_pos   = alpha_markers[idx].pos;
        buffer_values.alpha_stops[i].stop_pos    = alpha_markers[idx + 1].pos;
        buffer_values.alpha_stops[i].start_value = alpha_markers[idx].value.a;
        buffer_values.alpha_stops[i].stop_value  = alpha_markers[idx + 1].value.a;
        buffer_values.alpha_stops[i].mid_ratio   = alpha_markers[idx].midpoint.ratio;
    }
    buffer_values.alpha_sec_num    = alpha_sec_count;
    buffer_values.alpha_blur_width = gradient.alpha_blur_width;

    return buffer_values;
}

std::expected<std::monostate, std::string> GradientRenderer::createSolidColorTexture(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    uint64_t width,
    uint64_t height,
    const uint32_t color[4],
    ID3D11RenderTargetView** out_rtv,
    ID3D11ShaderResourceView** out_srv)
{
    if (width == 0 || height == 0 || width > 16384 || height > 16384) {
        return std::unexpected{"Invalid texture size"};
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width            = static_cast<UINT>(width);
    desc.Height           = static_cast<UINT>(height);
    desc.MipLevels        = 1;
    desc.ArraySize        = 1;
    desc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage            = D3D11_USAGE_DEFAULT;
    desc.BindFlags        = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags   = 0;

    std::vector<BYTE> pixels(static_cast<size_t>(width * height * 4));
    for (UINT y = 0; y < height; ++y) {
        for (UINT x = 0; x < width; ++x) {
            size_t index      = static_cast<size_t>((y * width + x) * 4);
            pixels[index + 0] = static_cast<BYTE>(color[0]);
            pixels[index + 1] = static_cast<BYTE>(color[1]);
            pixels[index + 2] = static_cast<BYTE>(color[2]);
            pixels[index + 3] = static_cast<BYTE>(color[3]);
        }
    }

    D3D11_SUBRESOURCE_DATA sub_resource{};
    sub_resource.pSysMem          = pixels.data();
    sub_resource.SysMemPitch      = static_cast<UINT>(width * 4);
    sub_resource.SysMemSlicePitch = 0;

    ID3D11Texture2D* p_texture = nullptr;
    HRESULT hr                 = d3d_device->CreateTexture2D(&desc, &sub_resource, &p_texture);
    if (FAILED(hr)) {
        return std::unexpected{"Failed create texture."};
    }

    if (out_rtv) {
        hr = d3d_device->CreateRenderTargetView(p_texture, nullptr, out_rtv);
        if (FAILED(hr)) {
            p_texture->Release();
            return std::unexpected{"Failed create render target view."};
        }
    }

    if (out_srv) {
        D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc{};
        srv_desc.Format                    = DXGI_FORMAT_R8G8B8A8_UNORM;
        srv_desc.ViewDimension             = D3D11_SRV_DIMENSION_TEXTURE2D;
        srv_desc.Texture2D.MipLevels       = desc.MipLevels;
        srv_desc.Texture2D.MostDetailedMip = 0;
        hr                                 = d3d_device->CreateShaderResourceView(p_texture, &srv_desc, out_srv);
        if (FAILED(hr)) {
            p_texture->Release();
            return std::unexpected{"Failed create shader resource view."};
        }
    }

    p_texture->Release();
    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::createPixelShader(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    ID3D11PixelShader** out_pixel_shader)
{
    HRESULT hr = d3d_device->CreatePixelShader(&g_psmain, sizeof(g_psmain), nullptr, out_pixel_shader);
    if (FAILED(hr)) {
        return std::unexpected{"Failed to create pixel shader."};
    }
    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::initPixelConstantBuffer(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    Microsoft::WRL::ComPtr<ID3D11Buffer>& pixel_constant_buffer)
{
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth      = sizeof(PixelConstantBuffer);
    desc.Usage          = D3D11_USAGE_DYNAMIC;
    desc.BindFlags      = D3D11_BIND_CONSTANT_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    HRESULT hr = d3d_device->CreateBuffer(&desc, nullptr, pixel_constant_buffer.ReleaseAndGetAddressOf());
    if (FAILED(hr) || !pixel_constant_buffer) {
        return std::unexpected{"Failed to create pixel constant buffer."};
    }
    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::updatePixelConstantBuffer(
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
    ID3D11Buffer* pixel_constant_buffer,
    const PixelConstantBuffer* buffer_values)
{
    if (!pixel_constant_buffer) {
        return std::unexpected{"pixelConstantBuffer is null."};
    }
    if (!buffer_values) {
        return std::unexpected{"bufferValues is null."};
    }

    D3D11_MAPPED_SUBRESOURCE mapped_resource{};
    HRESULT hr = d3d_device_context->Map(pixel_constant_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped_resource);
    if (FAILED(hr)) {
        return std::unexpected{"Failed to map pixel constant buffer."};
    }

    std::memcpy(mapped_resource.pData, buffer_values, sizeof(PixelConstantBuffer));

    d3d_device_context->Unmap(pixel_constant_buffer, 0);
    d3d_device_context->PSSetConstantBuffers(0, 1, &pixel_constant_buffer);
    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::initVertexBuffer(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    ID3D11Buffer** out_vertex_buffer,
    ID3D11InputLayout** out_input_layout)
{
    const Vertex vertices[6] = {
        {-1.0f, 1.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 0.0f, 1.0f, 0.0f},
        {-1.0f, -1.0f, 0.0f, 0.0f, 1.0f},
        {-1.0f, -1.0f, 0.0f, 0.0f, 1.0f},
        {1.0f, 1.0f, 0.0f, 1.0f, 0.0f},
        {1.0f, -1.0f, 0.0f, 1.0f, 1.0f},
    };

    D3D11_BUFFER_DESC bd{};
    bd.Usage     = D3D11_USAGE_DEFAULT;
    bd.ByteWidth = static_cast<UINT>(sizeof(Vertex) * std::size(vertices));
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA init_data{};
    init_data.pSysMem = vertices;

    HRESULT hr = d3d_device->CreateBuffer(&bd, &init_data, out_vertex_buffer);
    if (FAILED(hr)) {
        return std::unexpected{"Failed to create vertex buffer."};
    }

    D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };

    hr = d3d_device->CreateInputLayout(layout, 2, &g_vsmain, sizeof(g_vsmain), out_input_layout);
    if (FAILED(hr)) {
        return std::unexpected{"Failed to create input layout."};
    }

    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::createVertexShader(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    ID3D11VertexShader** out_vertex_shader,
    ID3D11Buffer** out_vertex_buffer,
    ID3D11InputLayout** out_input_layout)
{
    HRESULT hr = d3d_device->CreateVertexShader(&g_vsmain, sizeof(g_vsmain), nullptr, out_vertex_shader);
    if (FAILED(hr)) {
        return std::unexpected{"Failed to create vertex shader."};
    }

    auto result = initVertexBuffer(d3d_device, out_vertex_buffer, out_input_layout);
    if (!result) {
        return std::unexpected{"Failed to init vertex buffer."};
    }
    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::createBlendState(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    ID3D11BlendState** out_blend_state)
{
    D3D11_BLEND_DESC desc{};
    desc.RenderTarget[0].BlendEnable           = TRUE;
    desc.RenderTarget[0].SrcBlend              = D3D11_BLEND_SRC_ALPHA;
    desc.RenderTarget[0].DestBlend             = D3D11_BLEND_INV_SRC_ALPHA;
    desc.RenderTarget[0].BlendOp               = D3D11_BLEND_OP_ADD;
    desc.RenderTarget[0].SrcBlendAlpha         = D3D11_BLEND_ONE;
    desc.RenderTarget[0].DestBlendAlpha        = D3D11_BLEND_ZERO;
    desc.RenderTarget[0].BlendOpAlpha          = D3D11_BLEND_OP_ADD;
    desc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    HRESULT hr = d3d_device->CreateBlendState(&desc, out_blend_state);
    if (FAILED(hr)) {
        return std::unexpected{"create blend state error"};
    }
    return std::monostate{};
}

std::expected<std::monostate, std::string> GradientRenderer::createSamplerState(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    ID3D11SamplerState** out_sampler_state)
{
    D3D11_SAMPLER_DESC desc{};
    desc.Filter         = D3D11_FILTER_MIN_MAG_MIP_POINT;
    desc.AddressU       = D3D11_TEXTURE_ADDRESS_WRAP;
    desc.AddressV       = D3D11_TEXTURE_ADDRESS_WRAP;
    desc.AddressW       = D3D11_TEXTURE_ADDRESS_WRAP;
    desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    desc.MinLOD         = 0;
    desc.MaxLOD         = D3D11_FLOAT32_MAX;

    HRESULT hr = d3d_device->CreateSamplerState(&desc, out_sampler_state);
    if (FAILED(hr)) {
        return std::unexpected{"create sampler state error"};
    }
    return std::monostate{};
}

void GradientRenderer::runOffscreenRendering(
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
    const RenderResources& resources,
    ID3D11Buffer* pixel_constant_buffer,
    const PixelConstantBuffer* buffer_values,
    uint32_t width,
    uint32_t height,
    ID3D11RenderTargetView* rtv,
    ID3D11ShaderResourceView* srv)
{
    if (!rtv) return;

    D3DStateSaver saver(d3d_device_context);

    float clear_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    d3d_device_context->ClearRenderTargetView(rtv, clear_color);
    d3d_device_context->OMSetRenderTargets(1, &rtv, nullptr);

    D3D11_VIEWPORT vp{};
    vp.Width    = static_cast<float>(width);
    vp.Height   = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    d3d_device_context->RSSetViewports(1, &vp);

    if (buffer_values) {
        auto result = updatePixelConstantBuffer(d3d_device_context, pixel_constant_buffer, buffer_values);
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
        }
    }

    d3d_device_context->VSSetShader(resources.vertex_shader.Get(), nullptr, 0);
    d3d_device_context->PSSetShader(resources.pixel_shader.Get(), nullptr, 0);

    ID3D11ShaderResourceView* srvs[] = {srv};
    d3d_device_context->PSSetShaderResources(0, 1, srvs);
    d3d_device_context->PSSetSamplers(0, 1, resources.sampler_state.GetAddressOf());

    if (resources.blend_state) {
        d3d_device_context->OMSetBlendState(resources.blend_state.Get(), nullptr, 0xFFFFFFFF);
    }

    d3d_device_context->IASetInputLayout(resources.input_layout.Get());
    UINT stride = sizeof(Vertex);
    UINT offset = 0;

    d3d_device_context->IASetVertexBuffers(0, 1, resources.vertex_buffer.GetAddressOf(), &stride, &offset);
    d3d_device_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d3d_device_context->Draw(6, 0);

    ID3D11ShaderResourceView* null_srv[1] = {nullptr};
    d3d_device_context->PSSetShaderResources(0, 1, null_srv);
}

std::expected<gradient::Color4, std::string> GradientRenderer::readPixelColorFromTexture2D(
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_device,
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_device_context,
    ID3D11Texture2D* source_texture,
    int32_t x,
    int32_t y)
{
    D3D11_TEXTURE2D_DESC desc{};
    source_texture->GetDesc(&desc);

    const int32_t clamped_x = std::clamp(x, 0, static_cast<int32_t>(desc.Width) - 1);
    const int32_t clamped_y = std::clamp(y, 0, static_cast<int32_t>(desc.Height) - 1);

    desc.Width          = 1;
    desc.Height         = 1;
    desc.MipLevels      = 1;
    desc.ArraySize      = 1;
    desc.Usage          = D3D11_USAGE_STAGING;
    desc.BindFlags      = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags      = 0;

    ID3D11Texture2D* staging_texture = nullptr;
    if (FAILED(d3d_device->CreateTexture2D(&desc, nullptr, &staging_texture))) {
        return std::unexpected{"create texture2d error"};
    }

    D3D11_BOX source_region{};
    source_region.left   = static_cast<UINT>(clamped_x);
    source_region.right  = static_cast<UINT>(clamped_x + 1);
    source_region.top    = static_cast<UINT>(clamped_y);
    source_region.bottom = static_cast<UINT>(clamped_y + 1);
    source_region.front  = 0;
    source_region.back   = 1;

    d3d_device_context->CopySubresourceRegion(staging_texture, 0, 0, 0, 0, source_texture, 0, &source_region);

    gradient::Color4 color{0.0f, 0.0f, 0.0f, 0.0f};
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(d3d_device_context->Map(staging_texture, 0, D3D11_MAP_READ, 0, &mapped))) {
        const auto* data = static_cast<const unsigned char*>(mapped.pData);
        color.r          = data[0] / 255.0f;
        color.g          = data[1] / 255.0f;
        color.b          = data[2] / 255.0f;
        color.a          = data[3] / 255.0f;
        d3d_device_context->Unmap(staging_texture, 0);
    }
    staging_texture->Release();

    return color;
}

}  // namespace rendering
