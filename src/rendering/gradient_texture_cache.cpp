#include "rendering/gradient_texture_cache.h"

#include <algorithm>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace rendering {

bool GradientTexture::ensureSize(Microsoft::WRL::ComPtr<ID3D11Device> device, int32_t width, int32_t height)
{
    int32_t new_width  = (width > 0) ? width : 1;
    int32_t new_height = (height > 0) ? height : 1;

    if (m_texture_width != new_width || m_texture_height != new_height) {
        m_srv.Reset();
        m_output_srv.Reset();
        m_rtv.Reset();
        m_texture_width  = new_width;
        m_texture_height = new_height;
        m_has_rendered   = false;
    }

    if (!m_pixel_constant_buffer) {
        if (!GradientRenderer::initPixelConstantBuffer(device, m_pixel_constant_buffer)) {
            ::OutputDebugStringA("Failed to initialize constant buffer\n");
            return false;
        }
    }

    const uint32_t white_color[4] = {255, 255, 255, 255};
    if (!m_srv) {
        auto result = GradientRenderer::createSolidColorTexture(
            device, m_texture_width, m_texture_height, white_color, nullptr, m_srv.ReleaseAndGetAddressOf());
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
            return false;
        }
    }

    if (!m_rtv) {
        auto result = GradientRenderer::createSolidColorTexture(
            device, m_texture_width, m_texture_height, white_color, m_rtv.ReleaseAndGetAddressOf(), m_output_srv.ReleaseAndGetAddressOf());
        if (!result) {
            ::OutputDebugStringA(result.error().c_str());
            return false;
        }
    }

    return true;
}

bool GradientTexture::needsRedraw(const gradient::Gradient& gradient, int32_t width, int32_t height) const noexcept
{
    if (!m_has_rendered) return true;
    if (m_texture_width != width || m_texture_height != height) return true;
    return m_last_gradient != gradient;
}

void GradientTexture::render(
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context,
    const GradientRenderer::RenderResources& resources,
    const gradient::Gradient& gradient,
    float display_width,
    float display_height)
{
    auto buffer_values = GradientRenderer::buildConstantBuffer(
        gradient, m_texture_width, m_texture_height, display_width, display_height);

    GradientRenderer::runOffscreenRendering(
        context,
        resources,
        m_pixel_constant_buffer.Get(),
        &buffer_values,
        static_cast<uint32_t>(m_texture_width),
        static_cast<uint32_t>(m_texture_height),
        m_rtv.Get(),
        m_srv.Get());

    m_last_gradient = gradient;
    m_has_rendered  = true;
}

gradient::Color4 GradientTexture::samplePixel(
    Microsoft::WRL::ComPtr<ID3D11Device> device,
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context,
    int32_t x,
    int32_t y) const
{
    if (!m_rtv) return {0.0f, 0.0f, 0.0f, 0.0f};

    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    m_rtv->GetResource(&resource);
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(resource.As(&texture)) || !texture) {
        return {0.0f, 0.0f, 0.0f, 0.0f};
    }

    auto result = GradientRenderer::readPixelColorFromTexture2D(device, context, texture.Get(), x, y);
    return result ? result.value() : gradient::Color4{0.0f, 0.0f, 0.0f, 0.0f};
}

void GradientTexture::cleanup()
{
    m_rtv.Reset();
    m_srv.Reset();
    m_pixel_constant_buffer.Reset();
    m_output_srv.Reset();
    m_texture_width  = 0;
    m_texture_height = 0;
    m_has_rendered   = false;
}

bool GradientTextureCache::initialize(Microsoft::WRL::ComPtr<ID3D11Device> device,
                                      Microsoft::WRL::ComPtr<ID3D11DeviceContext> context)
{
    m_device  = std::move(device);
    m_context = std::move(context);
    return GradientRenderer::init(m_device, m_context, m_resources);
}

void GradientTextureCache::cleanup()
{
    m_textures.clear();
    m_resources.cleanup();
    m_device.Reset();
    m_context.Reset();
}

ID3D11ShaderResourceView* GradientTextureCache::getOrRender(
    const std::string& key,
    const gradient::Gradient& gradient,
    float display_width,
    float display_height,
    bool force_redraw)
{
    if (!isInitialized()) return nullptr;

    const float clamped_w = (std::max)(1.0f, display_width);
    const float clamped_h = (std::max)(1.0f, display_height);
    const int32_t tex_w   = static_cast<int32_t>(clamped_w);
    const int32_t tex_h   = static_cast<int32_t>(clamped_h);

    auto& entry = m_textures[key];
    if (!entry) {
        entry = std::make_unique<GradientTexture>();
    }

    if (!entry->ensureSize(m_device, tex_w, tex_h)) {
        return nullptr;
    }

    if (force_redraw || entry->needsRedraw(gradient, tex_w, tex_h)) {
        entry->render(m_context, m_resources, gradient, clamped_w, clamped_h);
    }

    return entry->getOutputSrv();
}

gradient::Color4 GradientTextureCache::samplePixel(const std::string& key, int32_t x, int32_t y) const
{
    const auto* tex = find(key);
    if (!tex || !isInitialized()) return {0.0f, 0.0f, 0.0f, 0.0f};
    return tex->samplePixel(m_device, m_context, x, y);
}

const GradientTexture* GradientTextureCache::find(const std::string& key) const
{
    auto it = m_textures.find(key);
    return (it != m_textures.end()) ? it->second.get() : nullptr;
}

}  // namespace rendering
