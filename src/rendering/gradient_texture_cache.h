#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "gradient/gradient.h"
#include "rendering/gradient_renderer.h"

namespace rendering {

/// @brief 1枚のグラデーションテクスチャと対応する D3D11 リソースを管理するクラス
class GradientTexture {
public:
    GradientTexture() = default;
    ~GradientTexture() { cleanup(); }

    GradientTexture(const GradientTexture&)            = delete;
    GradientTexture& operator=(const GradientTexture&) = delete;
    GradientTexture(GradientTexture&&)                 = delete;
    GradientTexture& operator=(GradientTexture&&)      = delete;

    bool ensureSize(Microsoft::WRL::ComPtr<ID3D11Device> device, int32_t width, int32_t height);
    void render(
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context,
        const GradientRenderer::RenderResources& resources,
        const gradient::Gradient& gradient,
        float display_width,
        float display_height);

    [[nodiscard]] bool needsRedraw(const gradient::Gradient& gradient, int32_t width, int32_t height) const noexcept;
    [[nodiscard]] ID3D11ShaderResourceView* getOutputSrv() const noexcept { return m_output_srv.Get(); }
    [[nodiscard]] int32_t getWidth() const noexcept { return m_texture_width; }
    [[nodiscard]] int32_t getHeight() const noexcept { return m_texture_height; }

    [[nodiscard]] gradient::Color4 samplePixel(
        Microsoft::WRL::ComPtr<ID3D11Device> device,
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context,
        int32_t x,
        int32_t y) const;

    void cleanup();

private:
    int32_t m_texture_width  = 0;
    int32_t m_texture_height = 0;
    bool m_has_rendered      = false;
    gradient::Gradient m_last_gradient;

    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv          = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_output_srv = nullptr;
};

/// @brief ラベル単位でグラデーション GPU テクスチャをキャッシュ管理するクラス
class GradientTextureCache {
public:
    GradientTextureCache() = default;
    ~GradientTextureCache() { cleanup(); }

    GradientTextureCache(const GradientTextureCache&)            = delete;
    GradientTextureCache& operator=(const GradientTextureCache&) = delete;

    bool initialize(Microsoft::WRL::ComPtr<ID3D11Device> device,
                    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context);
    void cleanup();

    [[nodiscard]] bool isInitialized() const noexcept { return m_device && m_context; }

    ID3D11ShaderResourceView* getOrRender(
        const std::string& key,
        const gradient::Gradient& gradient,
        float display_width,
        float display_height,
        bool force_redraw = false);

    [[nodiscard]] gradient::Color4 samplePixel(const std::string& key, int32_t x, int32_t y) const;
    [[nodiscard]] const GradientTexture* find(const std::string& key) const;
    void endFrame();

private:
    static constexpr uint64_t MAX_UNUSED_FRAMES = 60;

    struct CacheEntry {
        std::unique_ptr<GradientTexture> texture;
        uint64_t last_used_frame = 0;
    };

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    GradientRenderer::RenderResources m_resources;
    std::unordered_map<std::string, CacheEntry> m_textures;
    uint64_t m_current_frame = 0;
};

}  // namespace rendering
