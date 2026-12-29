#include "rendering/svg_icon_cache.h"

#include <lunasvg.h>

#include <algorithm>
#include <exception>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace rendering {

bool SvgIconCache::initialize(Microsoft::WRL::ComPtr<ID3D11Device> device)
{
    m_device        = std::move(device);
    m_current_frame = 0;
    return m_device != nullptr;
}

void SvgIconCache::cleanup()
{
    m_entries.clear();
    m_device.Reset();
    m_current_frame = 0;
}

ID3D11ShaderResourceView* SvgIconCache::getOrRender(WORD resource_id, int32_t width_px, int32_t height_px)
{
    if (!m_device || resource_id == 0 || width_px <= 0 || height_px <= 0) {
        return nullptr;
    }

    const int32_t w = std::clamp(width_px, 1, MAX_DIMENSION_PX);
    const int32_t h = std::clamp(height_px, 1, MAX_DIMENSION_PX);
    const CacheKey key{resource_id, w, h};

    if (auto it = m_entries.find(key); it != m_entries.end()) {
        it->second.last_used_frame = m_current_frame;
        return it->second.srv.Get();
    }

    try {
        HMODULE module = reinterpret_cast<HMODULE>(&__ImageBase);
        HRSRC resource = ::FindResourceW(module, MAKEINTRESOURCEW(resource_id), RT_RCDATA);
        if (!resource) {
            return nullptr;
        }
        const DWORD size = ::SizeofResource(module, resource);
        if (size == 0) {
            return nullptr;
        }
        HGLOBAL loaded = ::LoadResource(module, resource);
        if (!loaded) {
            return nullptr;
        }
        const auto* bytes = static_cast<const char*>(::LockResource(loaded));
        if (!bytes) {
            return nullptr;
        }

        auto document = lunasvg::Document::loadFromData(bytes, size);
        if (!document) {
            return nullptr;
        }
        auto bitmap = document->renderToBitmap(static_cast<int>(w), static_cast<int>(h));
        if (bitmap.isNull()) {
            return nullptr;
        }
        bitmap.convertToRGBA();

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width            = static_cast<UINT>(bitmap.width());
        desc.Height           = static_cast<UINT>(bitmap.height());
        desc.MipLevels        = 1;
        desc.ArraySize        = 1;
        desc.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage            = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags        = D3D11_BIND_SHADER_RESOURCE;

        const D3D11_SUBRESOURCE_DATA init_data{bitmap.data(), static_cast<UINT>(bitmap.stride()), 0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
        if (FAILED(m_device->CreateTexture2D(&desc, &init_data, &texture)) ||
            FAILED(m_device->CreateShaderResourceView(texture.Get(), nullptr, &srv))) {
            return nullptr;
        }

        auto [it, inserted] = m_entries.emplace(key, CacheEntry{std::move(srv), m_current_frame});
        return it->second.srv.Get();
    } catch (const std::exception&) {
        return nullptr;
    }
}

void SvgIconCache::endFrame()
{
    ++m_current_frame;
    std::erase_if(m_entries, [this](const auto& kv) {
        return (m_current_frame - kv.second.last_used_frame) > MAX_UNUSED_FRAMES;
    });
}

}  // namespace rendering
