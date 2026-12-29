#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <map>
#include <tuple>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace rendering {

/// @brief Win32 RCDATA に埋め込んだ SVG アイコンを lunasvg でラスタライズし D3D11 SRV としてキャッシュする
class SvgIconCache {
public:
    SvgIconCache() = default;
    ~SvgIconCache() { cleanup(); }

    SvgIconCache(const SvgIconCache&)            = delete;
    SvgIconCache& operator=(const SvgIconCache&) = delete;

    bool initialize(Microsoft::WRL::ComPtr<ID3D11Device> device);
    void cleanup();

    [[nodiscard]] bool isInitialized() const noexcept { return m_device != nullptr; }

    [[nodiscard]] ID3D11ShaderResourceView* getOrRender(WORD resource_id, int32_t width_px, int32_t height_px);
    [[nodiscard]] ID3D11ShaderResourceView* getOrRender(WORD resource_id, int32_t size_px)
    {
        return getOrRender(resource_id, size_px, size_px);
    }

    void endFrame();

private:
    static constexpr uint64_t MAX_UNUSED_FRAMES = 60;
    static constexpr int32_t MAX_DIMENSION_PX   = 512;

    using CacheKey = std::tuple<WORD, int32_t, int32_t>;
    struct CacheEntry {
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
        uint64_t last_used_frame = 0;
    };

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    std::map<CacheKey, CacheEntry> m_entries;
    uint64_t m_current_frame = 0;
};

}  // namespace rendering
