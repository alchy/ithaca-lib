// @component gui
// @purpose   Implementace render::IRenderer nad Direct3D 11: 2D textury (Gray8/Rgb8/Rgba8 -> DXGI_FORMAT_R8G8B8A8_UNORM), offscreen cile, readTarget pres staging texturu a vlastni RAII ComPtr bez ATL.
// @depends   core, log, io, render_api
// @thread    gui
//
// Urceno pro Windows EmbeddedView (DAW pluginy i samostatne vlozene pohledy). Nepouziva ATL
// CComPtr ani OpenGL, aby byla 100% kompatibilni s MinGW-w64 i MSVC.
#if defined(_WIN32)

#include "d3d11_renderer.h"

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/log/log.h>
#include <ithaca/render/renderer.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ithaca::gui {

namespace {

// Lehky vlastni RAII chytry ukazatel nad IUnknown::AddRef() / Release() (bez ATL, plne funkcni
// v MinGW-w64 i MSVC).
template <typename T>
class ComPtr {
public:
    ComPtr() noexcept = default;
    explicit ComPtr(T* ptr) noexcept : ptr_(ptr) {}
    ~ComPtr() noexcept { reset(); }

    ComPtr(const ComPtr& other) noexcept : ptr_(other.ptr_) {
        if (ptr_ != nullptr) ptr_->AddRef();
    }
    ComPtr& operator=(const ComPtr& other) noexcept {
        if (this != &other) {
            if (other.ptr_ != nullptr) other.ptr_->AddRef();
            reset();
            ptr_ = other.ptr_;
        }
        return *this;
    }
    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) { other.ptr_ = nullptr; }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    void reset(T* ptr = nullptr) noexcept {
        if (ptr_ != nullptr) ptr_->Release();
        ptr_ = ptr;
    }

    T* get() const noexcept { return ptr_; }
    T* operator->() const noexcept { return ptr_; }
    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    // Vystupni parametr COM funkci (nejdriv uvolni pripadny drivejsi ukazatel).
    T** put() noexcept {
        reset();
        return &ptr_;
    }

    // Prevezme cizi surovy ukazatel s navysenim poctu referenci.
    static ComPtr fromBorrow(T* ptr) noexcept {
        if (ptr != nullptr) ptr->AddRef();
        return ComPtr(ptr);
    }

private:
    T* ptr_ = nullptr;
};

uint64_t imageBytes(int width, int height, io::PixelFormat format) {
    return static_cast<uint64_t>(width) * static_cast<uint64_t>(height) *
           static_cast<uint64_t>(io::bytesPerPixel(format));
}

// Rozbali Gray8, Rgb8 nebo Rgba8 (s libovolnym stride) do tesneho bufferu RGBA8 shora dolu.
std::vector<uint8_t> expandToRgba8(const io::Image& image) {
    const size_t width = static_cast<size_t>(image.width);
    const size_t height = static_cast<size_t>(image.height);
    const size_t stride = static_cast<size_t>(image.stride);
    std::vector<uint8_t> out(width * height * 4u);
    const uint8_t* src_base = image.pixels.data();
    uint8_t* dst_base = out.data();

    switch (image.format) {
        case io::PixelFormat::Gray8:
            for (size_t y = 0; y < height; ++y) {
                const uint8_t* src = src_base + y * stride;
                uint8_t* dst = dst_base + y * width * 4u;
                for (size_t x = 0; x < width; ++x) {
                    const uint8_t g = src[x];
                    dst[x * 4u + 0u] = g;
                    dst[x * 4u + 1u] = g;
                    dst[x * 4u + 2u] = g;
                    dst[x * 4u + 3u] = 255u;
                }
            }
            break;
        case io::PixelFormat::Rgb8:
            for (size_t y = 0; y < height; ++y) {
                const uint8_t* src = src_base + y * stride;
                uint8_t* dst = dst_base + y * width * 4u;
                for (size_t x = 0; x < width; ++x) {
                    dst[x * 4u + 0u] = src[x * 3u + 0u];
                    dst[x * 4u + 1u] = src[x * 3u + 1u];
                    dst[x * 4u + 2u] = src[x * 3u + 2u];
                    dst[x * 4u + 3u] = 255u;
                }
            }
            break;
        case io::PixelFormat::Rgba8:
            for (size_t y = 0; y < height; ++y) {
                std::memcpy(dst_base + y * width * 4u, src_base + y * stride, width * 4u);
            }
            break;
    }
    return out;
}

ComPtr<ID3D11SamplerState> makeSampler(ID3D11Device* device, const render::TextureOptions& options) {
    D3D11_SAMPLER_DESC desc{};
    desc.Filter = options.filter == render::TextureFilter::Nearest
                      ? D3D11_FILTER_MIN_MAG_MIP_POINT
                      : D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    const D3D11_TEXTURE_ADDRESS_MODE addr = options.wrap == render::TextureWrap::Repeat
                                                ? D3D11_TEXTURE_ADDRESS_WRAP
                                                : D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.AddressU = addr;
    desc.AddressV = addr;
    desc.AddressW = addr;
    desc.MipLODBias = 0.0f;
    desc.MaxAnisotropy = 1;
    desc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
    desc.MinLOD = 0.0f;
    desc.MaxLOD = D3D11_FLOAT32_MAX;

    ComPtr<ID3D11SamplerState> sampler;
    device->CreateSamplerState(&desc, sampler.put());
    return sampler;
}

class D3D11Renderer final : public render::IRenderer {
public:
    D3D11Renderer(ID3D11Device* device, ID3D11DeviceContext* context)
        : device_(ComPtr<ID3D11Device>::fromBorrow(device)),
          context_(ComPtr<ID3D11DeviceContext>::fromBorrow(context)) {}

    ~D3D11Renderer() override {
        if (open_target_ != 0) endTarget();
        if (!targets_.empty() || live_textures_ > 0) {
            LOG_WARN("gui", "D3D11Renderer destroyed with %d textures and %d targets still alive",
                     live_textures_, static_cast<int>(targets_.size()));
        }
        targets_.clear();
        textures_.clear();
        prev_rtv_.reset();
        prev_dsv_.reset();
    }

    // ---- textury ---------------------------------------------------------------------------------
    Result<render::TextureId> createTexture(const io::Image& image,
                                            const render::TextureOptions& options) override {
        if (!image.valid()) {
            return makeError(ErrorCode::InvalidArgument, "createTexture: invalid image");
        }
        Texture tex;
        tex.options = options;
        const Status created = allocateTexture(tex, image.width, image.height, image.format, &image,
                                               D3D11_BIND_SHADER_RESOURCE);
        if (!created.ok()) return created;

        const render::TextureId id{next_id_++};
        textures_[id.value] = std::move(tex);
        ++live_textures_;
        texture_bytes_ += imageBytes(image.width, image.height, image.format);
        countUpload(image);
        return id;
    }

    Status updateTexture(render::TextureId id, const io::Image& image) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || it->second.owned_by_target) {
            return makeError(ErrorCode::NotFound, "updateTexture: unknown texture");
        }
        if (!image.valid()) {
            return makeError(ErrorCode::InvalidArgument, "updateTexture: invalid image");
        }
        Texture& existing = it->second;
        if (existing.width == image.width && existing.height == image.height &&
            existing.format == image.format) {
            const std::vector<uint8_t> rgba = expandToRgba8(image);
            context_->UpdateSubresource(existing.tex.get(), 0, nullptr, rgba.data(),
                                        static_cast<UINT>(image.width * 4), 0);
            countUpload(image);
            return okStatus();
        }

        Texture replacement;
        replacement.options = existing.options;
        const Status created = allocateTexture(replacement, image.width, image.height, image.format,
                                               &image, D3D11_BIND_SHADER_RESOURCE);
        if (!created.ok()) return created;

        texture_bytes_ -= imageBytes(existing.width, existing.height, existing.format);
        existing = std::move(replacement);
        texture_bytes_ += imageBytes(existing.width, existing.height, existing.format);
        countUpload(image);
        return okStatus();
    }

    Status updateTextureRegion(render::TextureId id, int x, int y, const io::Image& part) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || it->second.owned_by_target) {
            return makeError(ErrorCode::NotFound, "updateTextureRegion: unknown texture");
        }
        if (!part.valid()) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: invalid image");
        }
        const Texture& existing = it->second;
        if (part.format != existing.format) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: pixel format differs");
        }
        if (x < 0 || y < 0 || part.width > existing.width - x || part.height > existing.height - y) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: region outside the texture");
        }

        const std::vector<uint8_t> rgba = expandToRgba8(part);
        D3D11_BOX box{};
        box.left = static_cast<UINT>(x);
        box.top = static_cast<UINT>(y);
        box.front = 0;
        box.right = static_cast<UINT>(x + part.width);
        box.bottom = static_cast<UINT>(y + part.height);
        box.back = 1;
        context_->UpdateSubresource(existing.tex.get(), 0, &box, rgba.data(),
                                    static_cast<UINT>(part.width * 4), 0);
        countUpload(part);
        return okStatus();
    }

    void destroyTexture(render::TextureId id) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || it->second.owned_by_target) return;
        --live_textures_;
        texture_bytes_ -= imageBytes(it->second.width, it->second.height, it->second.format);
        textures_.erase(it);
    }

    render::PixelSize textureSize(render::TextureId id) const override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end()) return {};
        return {it->second.width, it->second.height};
    }

    // ---- 3D metody (nepodporovano v 2D D3D11 rendereru) -----------------------------------------
    Result<render::MeshId> createMesh(const render::MeshDesc& mesh) override {
        (void)mesh;
        return makeError(ErrorCode::Unsupported, "D3D11Renderer: 3D meshes are not supported");
    }

    Status updateMeshPositions(render::MeshId id, const float* positions, size_t vertex_count) override {
        (void)id;
        (void)positions;
        (void)vertex_count;
        return makeError(ErrorCode::NotFound, "D3D11Renderer: unknown mesh");
    }

    void destroyMesh(render::MeshId id) override { (void)id; }
    void drawMesh(const render::DrawMesh& draw) override { (void)draw; }
    void drawPoints(const render::DrawPoints& draw) override { (void)draw; }
    void drawLines(const render::DrawLines& draw) override { (void)draw; }

    // ---- offscreen cile -------------------------------------------------------------------------
    Result<render::TargetId> createTarget(int width, int height, bool depth) override {
        if (width <= 0 || height <= 0) {
            return makeError(ErrorCode::InvalidArgument, "createTarget: size must be positive");
        }
        Texture color;
        color.owned_by_target = true;
        Target target;
        target.has_depth = depth;
        const Status built = buildTargetResources(target, color, width, height);
        if (!built.ok()) return built;

        const render::TextureId color_id{next_id_++};
        const render::TargetId target_id{next_id_++};
        target.color = color_id;
        textures_[color_id.value] = std::move(color);
        targets_[target_id.value] = std::move(target);
        return target_id;
    }

    Status resizeTarget(render::TargetId id, int width, int height) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) {
            return makeError(ErrorCode::NotFound, "resizeTarget: unknown target");
        }
        if (width <= 0 || height <= 0) {
            return makeError(ErrorCode::InvalidArgument, "resizeTarget: size must be positive");
        }
        Target& target = it->second;
        if (target.width == width && target.height == height) return okStatus();

        Texture new_color;
        new_color.owned_by_target = true;
        Target new_target;
        new_target.has_depth = target.has_depth;
        new_target.color = target.color;
        const Status built = buildTargetResources(new_target, new_color, width, height);
        if (!built.ok()) return built;

        textures_[target.color.value] = std::move(new_color);
        target = std::move(new_target);
        if (open_target_ == id.value) {
            ID3D11RenderTargetView* rtv = target.rtv.get();
            context_->OMSetRenderTargets(1, &rtv, target.dsv.get());
            setViewport(0, 0, target.width, target.height);
        }
        return okStatus();
    }

    void destroyTarget(render::TargetId id) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return;
        if (open_target_ == id.value) endTarget();
        const render::TextureId color_id = it->second.color;
        targets_.erase(it);
        textures_.erase(color_id.value);
    }

    Status beginTarget(render::TargetId id, const float clear_rgba[4]) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) {
            return makeError(ErrorCode::NotFound, "beginTarget: unknown target");
        }
        if (open_target_ != 0) {
            return makeError(ErrorCode::Busy, "beginTarget: another target is open");
        }
        Target& target = it->second;
        prev_rtv_.reset();
        prev_dsv_.reset();
        context_->OMGetRenderTargets(1, prev_rtv_.put(), prev_dsv_.put());
        prev_vp_count_ = 1;
        context_->RSGetViewports(&prev_vp_count_, &prev_vp_);

        ID3D11RenderTargetView* rtv = target.rtv.get();
        context_->OMSetRenderTargets(1, &rtv, target.dsv.get());
        setViewport(0, 0, target.width, target.height);
        const float fallback[4] = {0.f, 0.f, 0.f, 1.f};
        const float* col = clear_rgba != nullptr ? clear_rgba : fallback;
        context_->ClearRenderTargetView(rtv, col);
        if (target.dsv) {
            context_->ClearDepthStencilView(target.dsv.get(),
                                            D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        }
        open_target_ = id.value;
        return okStatus();
    }

    void endTarget() override {
        if (open_target_ == 0) return;
        open_target_ = 0;
        ID3D11RenderTargetView* rtv = prev_rtv_.get();
        context_->OMSetRenderTargets(1, &rtv, prev_dsv_.get());
        if (prev_vp_count_ > 0) {
            context_->RSSetViewports(1, &prev_vp_);
        }
        prev_rtv_.reset();
        prev_dsv_.reset();
        prev_vp_count_ = 0;
    }

    render::TextureId targetTexture(render::TargetId id) const override {
        const auto it = targets_.find(id.value);
        return it == targets_.end() ? render::TextureId{} : it->second.color;
    }

    Result<io::Image> readTarget(render::TargetId id) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) {
            return makeError(ErrorCode::NotFound, "readTarget: unknown target");
        }
        const Target& target = it->second;
        const auto tex_it = textures_.find(target.color.value);
        if (tex_it == textures_.end() || !tex_it->second.tex) {
            return makeError(ErrorCode::Device, "readTarget: missing target texture");
        }

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(target.width);
        desc.Height = static_cast<UINT>(target.height);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0;

        ComPtr<ID3D11Texture2D> staging;
        if (FAILED(device_->CreateTexture2D(&desc, nullptr, staging.put()))) {
            return makeError(ErrorCode::Device, "readTarget: CreateTexture2D(staging) failed");
        }

        context_->CopyResource(staging.get(), tex_it->second.tex.get());

        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context_->Map(staging.get(), 0, D3D11_MAP_READ, 0, &mapped))) {
            return makeError(ErrorCode::Device, "readTarget: Map staging texture failed");
        }

        // Direct3D 11 uklada radky textury shora dolu - stejne jako io::Image.
        io::Image out = io::makeImage(target.width, target.height, io::PixelFormat::Rgba8);
        const auto* src = static_cast<const uint8_t*>(mapped.pData);
        const size_t row_bytes = static_cast<size_t>(out.stride);
        for (int y = 0; y < target.height; ++y) {
            std::memcpy(&out.pixels[static_cast<size_t>(y) * row_bytes],
                        src + static_cast<size_t>(y) * static_cast<size_t>(mapped.RowPitch),
                        row_bytes);
        }
        context_->Unmap(staging.get(), 0);
        return out;
    }

    // ---- snimek a zakladni stavy ----------------------------------------------------------------
    void beginFrame(int width, int height, const float clear_rgba[4]) override {
        if (open_target_ != 0) endTarget();
        setViewport(0, 0, width, height);
        if (clear_rgba != nullptr) {
            ComPtr<ID3D11RenderTargetView> bound_rtv;
            context_->OMGetRenderTargets(1, bound_rtv.put(), nullptr);
            if (bound_rtv) context_->ClearRenderTargetView(bound_rtv.get(), clear_rgba);
        }
    }

    void setViewport(int x, int y, int width, int height) override {
        if (width <= 0 || height <= 0) return;
        D3D11_VIEWPORT vp{};
        vp.TopLeftX = static_cast<float>(x);
        vp.TopLeftY = static_cast<float>(y);
        vp.Width = static_cast<float>(width);
        vp.Height = static_cast<float>(height);
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        context_->RSSetViewports(1, &vp);
    }

    void setBlend(render::BlendMode mode) override { (void)mode; }
    void setDepthTest(bool enabled) override { (void)enabled; }

    // ---- mereni a nativni handle ----------------------------------------------------------------
    render::RendererStats stats() const override {
        render::RendererStats out;
        out.textures = live_textures_;
        out.targets = static_cast<int>(targets_.size());
        out.meshes = 0;
        out.texture_bytes = texture_bytes_;
        out.uploads = uploads_;
        out.uploaded_bytes = uploaded_bytes_;
        out.draw_calls = 0;
        return out;
    }

    uint64_t nativeHandle(render::TextureId id) const override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || !it->second.srv) return 0;
        return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(it->second.srv.get()));
    }

    ID3D11RenderTargetView* targetRtv(render::TargetId id) const noexcept {
        const auto it = targets_.find(id.value);
        return it == targets_.end() ? nullptr : it->second.rtv.get();
    }

private:
    struct Texture {
        ComPtr<ID3D11Texture2D>          tex;
        ComPtr<ID3D11ShaderResourceView> srv;
        ComPtr<ID3D11SamplerState>       sampler;
        int                              width = 0;
        int                              height = 0;
        io::PixelFormat                  format = io::PixelFormat::Rgba8;
        render::TextureOptions           options;
        bool                             owned_by_target = false;
    };

    struct Target {
        render::TextureId              color;
        ComPtr<ID3D11RenderTargetView> rtv;
        ComPtr<ID3D11Texture2D>        depth_tex;
        ComPtr<ID3D11DepthStencilView> dsv;
        int                            width = 0;
        int                            height = 0;
        bool                           has_depth = false;
    };

    Status allocateTexture(Texture& out, int width, int height, io::PixelFormat format,
                           const io::Image* image, UINT bind_flags) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = static_cast<UINT>(width);
        desc.Height = static_cast<UINT>(height);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = bind_flags;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = 0;

        std::vector<uint8_t> rgba;
        D3D11_SUBRESOURCE_DATA init{};
        const D3D11_SUBRESOURCE_DATA* init_ptr = nullptr;
        if (image != nullptr) {
            rgba = expandToRgba8(*image);
            init.pSysMem = rgba.data();
            init.SysMemPitch = static_cast<UINT>(width * 4);
            init.SysMemSlicePitch = 0;
            init_ptr = &init;
        }

        ComPtr<ID3D11Texture2D> tex;
        if (FAILED(device_->CreateTexture2D(&desc, init_ptr, tex.put()))) {
            return makeError(ErrorCode::Device, "D3D11Renderer: CreateTexture2D failed");
        }

        D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc{};
        srv_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srv_desc.Texture2D.MostDetailedMip = 0;
        srv_desc.Texture2D.MipLevels = 1;
        ComPtr<ID3D11ShaderResourceView> srv;
        if (FAILED(device_->CreateShaderResourceView(tex.get(), &srv_desc, srv.put()))) {
            return makeError(ErrorCode::Device, "D3D11Renderer: CreateShaderResourceView failed");
        }

        ComPtr<ID3D11SamplerState> sampler = makeSampler(device_.get(), out.options);
        if (!sampler) {
            return makeError(ErrorCode::Device, "D3D11Renderer: CreateSamplerState failed");
        }

        out.tex = std::move(tex);
        out.srv = std::move(srv);
        out.sampler = std::move(sampler);
        out.width = width;
        out.height = height;
        out.format = format;
        return okStatus();
    }

    Status buildTargetResources(Target& target, Texture& color, int width, int height) {
        const Status tex_status = allocateTexture(
            color, width, height, io::PixelFormat::Rgba8, nullptr,
            D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE);
        if (!tex_status.ok()) return tex_status;

        ComPtr<ID3D11RenderTargetView> rtv;
        if (FAILED(device_->CreateRenderTargetView(color.tex.get(), nullptr, rtv.put()))) {
            return makeError(ErrorCode::Device, "D3D11Renderer: CreateRenderTargetView failed");
        }

        ComPtr<ID3D11Texture2D> depth_tex;
        ComPtr<ID3D11DepthStencilView> dsv;
        if (target.has_depth) {
            D3D11_TEXTURE2D_DESC depth_desc{};
            depth_desc.Width = static_cast<UINT>(width);
            depth_desc.Height = static_cast<UINT>(height);
            depth_desc.MipLevels = 1;
            depth_desc.ArraySize = 1;
            depth_desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
            depth_desc.SampleDesc.Count = 1;
            depth_desc.SampleDesc.Quality = 0;
            depth_desc.Usage = D3D11_USAGE_DEFAULT;
            depth_desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
            depth_desc.CPUAccessFlags = 0;
            depth_desc.MiscFlags = 0;
            if (FAILED(device_->CreateTexture2D(&depth_desc, nullptr, depth_tex.put()))) {
                return makeError(ErrorCode::Device, "D3D11Renderer: CreateTexture2D(depth) failed");
            }
            if (FAILED(device_->CreateDepthStencilView(depth_tex.get(), nullptr, dsv.put()))) {
                return makeError(ErrorCode::Device, "D3D11Renderer: CreateDepthStencilView failed");
            }
        }

        target.rtv = std::move(rtv);
        target.depth_tex = std::move(depth_tex);
        target.dsv = std::move(dsv);
        target.width = width;
        target.height = height;
        return okStatus();
    }

    void countUpload(const io::Image& image) {
        ++uploads_;
        uploaded_bytes_ += imageBytes(image.width, image.height, image.format);
    }

    // Zarizeni a kontext jsou deklarovany prvni, aby zanikly jako posledni az po vsech zdrojich.
    ComPtr<ID3D11Device>        device_;
    ComPtr<ID3D11DeviceContext> context_;

    std::unordered_map<uint32_t, Texture> textures_;
    std::unordered_map<uint32_t, Target>  targets_;
    ComPtr<ID3D11RenderTargetView>        prev_rtv_;
    ComPtr<ID3D11DepthStencilView>        prev_dsv_;
    D3D11_VIEWPORT                        prev_vp_{};
    UINT                                  prev_vp_count_ = 0;
    uint32_t                              next_id_ = 1;
    uint32_t                              open_target_ = 0;
    int                                   live_textures_ = 0;
    uint64_t                              texture_bytes_ = 0;
    uint64_t                              uploads_ = 0;
    uint64_t                              uploaded_bytes_ = 0;
};

}  // namespace

Result<std::unique_ptr<render::IRenderer>> createD3D11Renderer(ID3D11Device* device,
                                                               ID3D11DeviceContext* context) {
    if (device == nullptr || context == nullptr) {
        return makeError(ErrorCode::InvalidArgument,
                         "createD3D11Renderer: device and context must not be null");
    }
    return std::unique_ptr<render::IRenderer>(new D3D11Renderer(device, context));
}

ID3D11RenderTargetView* d3d11TargetRtv(render::IRenderer& r, render::TargetId id) {
    const auto* d3d = dynamic_cast<const D3D11Renderer*>(&r);
    return d3d != nullptr ? d3d->targetRtv(id) : nullptr;
}

}  // namespace ithaca::gui

#endif  // _WIN32
