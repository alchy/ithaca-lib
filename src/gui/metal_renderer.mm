// @component gui
// @purpose   Implementace 2D Metal rendereru (IRenderer) pro EmbeddedView na macOS: textury, offscreen cile, pocitadla.
// @depends   core, log, io, render_api
// @thread    gui
//
// Objective-C++ s ARC (-fapplication-extension safe). Vsechny textury pouzivaji format
// MTLPixelFormatRGBA8Unorm: Gray8 se rozbali jako (g, g, g, 255) a Rgb8 jako (r, g, b, 255), aby
// vychozi RGBA shader ImGui_ImplMetal kreslil sedotonove i RGB textury stejne jako OpenGL swizzle.
#include "metal_renderer.h"

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/log/log.h>
#include <ithaca/render/renderer.h>

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace ithaca::gui {

namespace {

uint64_t imageBytes(int width, int height, io::PixelFormat format) {
    return static_cast<uint64_t>(width) * static_cast<uint64_t>(height) *
           static_cast<uint64_t>(io::bytesPerPixel(format));
}

void convertToRgba8(const io::Image& src, std::vector<uint8_t>& dst) {
    const size_t w = static_cast<size_t>(src.width);
    const size_t h = static_cast<size_t>(src.height);
    const size_t src_stride = static_cast<size_t>(src.stride);
    const size_t dst_stride = w * 4u;
    dst.resize(dst_stride * h);

    if (src.format == io::PixelFormat::Rgba8) {
        for (size_t y = 0; y < h; ++y) {
            std::memcpy(dst.data() + y * dst_stride, src.pixels.data() + y * src_stride, dst_stride);
        }
    } else if (src.format == io::PixelFormat::Rgb8) {
        for (size_t y = 0; y < h; ++y) {
            const uint8_t* in = src.pixels.data() + y * src_stride;
            uint8_t* out = dst.data() + y * dst_stride;
            for (size_t x = 0; x < w; ++x) {
                out[x * 4u + 0u] = in[x * 3u + 0u];
                out[x * 4u + 1u] = in[x * 3u + 1u];
                out[x * 4u + 2u] = in[x * 3u + 2u];
                out[x * 4u + 3u] = 255u;
            }
        }
    } else if (src.format == io::PixelFormat::Gray8) {
        for (size_t y = 0; y < h; ++y) {
            const uint8_t* in = src.pixels.data() + y * src_stride;
            uint8_t* out = dst.data() + y * dst_stride;
            for (size_t x = 0; x < w; ++x) {
                const uint8_t g = in[x];
                out[x * 4u + 0u] = g;
                out[x * 4u + 1u] = g;
                out[x * 4u + 2u] = g;
                out[x * 4u + 3u] = 255u;
            }
        }
    }
}

id<MTLTexture> makeTexture2D(id<MTLDevice> device, int width, int height, MTLTextureUsage usage) {
    MTLTextureDescriptor* desc =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                           width:static_cast<NSUInteger>(width)
                                                          height:static_cast<NSUInteger>(height)
                                                       mipmapped:NO];
    desc.usage = usage;
    desc.storageMode = MTLStorageModeShared;
    id<MTLTexture> tex = [device newTextureWithDescriptor:desc];
    if (tex == nil) {
        // Fallback pro diskretni GPU na Intel Mac bez unified memory.
        desc.storageMode = MTLStorageModeManaged;
        tex = [device newTextureWithDescriptor:desc];
    }
    return tex;
}

struct MetalTexture {
    id<MTLTexture>         mtl_texture = nil;
    int                    width = 0;
    int                    height = 0;
    io::PixelFormat        format = io::PixelFormat::Rgba8;
    render::TextureOptions options;
    bool                   owned_by_target = false;
};

struct MetalTarget {
    render::TextureId color;
    int               width = 0;
    int               height = 0;
    bool              has_depth = false;
};

class MetalRenderer final : public render::IRenderer {
public:
    MetalRenderer(id<MTLDevice> device, id<MTLCommandQueue> queue) : device_(device), command_queue_(queue) {}

    ~MetalRenderer() override {
        if (!targets_.empty() || live_textures_ > 0) {
            LOG_WARN("gui", "MetalRenderer destroyed with %d textures and %d targets still alive", live_textures_,
                     static_cast<int>(targets_.size()));
        }
        while (!targets_.empty()) destroyTarget(render::TargetId{targets_.begin()->first});
        while (!textures_.empty()) eraseTexture(render::TextureId{textures_.begin()->first});
    }

    // ---- textury ---------------------------------------------------------------------------------
    Result<render::TextureId> createTexture(const io::Image& image, const render::TextureOptions& options) override {
        if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "createTexture: invalid image");
        id<MTLTexture> mtl_tex = makeTexture2D(device_, image.width, image.height, MTLTextureUsageShaderRead);
        if (mtl_tex == nil) return makeError(ErrorCode::Device, "createTexture: MTLDevice failed to create texture");

        uploadRegion(mtl_tex, 0, 0, image);

        MetalTexture entry;
        entry.mtl_texture = mtl_tex;
        entry.width = image.width;
        entry.height = image.height;
        entry.format = image.format;
        entry.options = options;
        entry.owned_by_target = false;

        const render::TextureId id{next_id_++};
        textures_[id.value] = entry;
        ++live_textures_;
        texture_bytes_ += imageBytes(image.width, image.height, image.format);
        countUpload(image);
        return id;
    }

    Status updateTexture(render::TextureId tex_id, const io::Image& image) override {
        const auto it = textures_.find(tex_id.value);
        if (it == textures_.end() || it->second.owned_by_target) {
            return makeError(ErrorCode::NotFound, "updateTexture: unknown texture");
        }
        if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "updateTexture: invalid image");

        MetalTexture& entry = it->second;
        if (entry.width != image.width || entry.height != image.height || entry.format != image.format) {
            id<MTLTexture> replacement = makeTexture2D(device_, image.width, image.height, MTLTextureUsageShaderRead);
            if (replacement == nil) {
                return makeError(ErrorCode::Device, "updateTexture: MTLDevice failed to reallocate texture");
            }
            texture_bytes_ -= imageBytes(entry.width, entry.height, entry.format);
            entry.mtl_texture = replacement;
            entry.width = image.width;
            entry.height = image.height;
            entry.format = image.format;
            texture_bytes_ += imageBytes(entry.width, entry.height, entry.format);
        }
        uploadRegion(entry.mtl_texture, 0, 0, image);
        countUpload(image);
        return okStatus();
    }

    Status updateTextureRegion(render::TextureId tex_id, int x, int y, const io::Image& part) override {
        const auto it = textures_.find(tex_id.value);
        if (it == textures_.end() || it->second.owned_by_target) {
            return makeError(ErrorCode::NotFound, "updateTextureRegion: unknown texture");
        }
        if (!part.valid()) return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: invalid image");

        const MetalTexture& entry = it->second;
        if (part.format != entry.format) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: pixel format differs");
        }
        if (x < 0 || y < 0 || part.width > entry.width - x || part.height > entry.height - y) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: region outside the texture");
        }
        uploadRegion(entry.mtl_texture, x, y, part);
        countUpload(part);
        return okStatus();
    }

    void destroyTexture(render::TextureId tex_id) override {
        const auto it = textures_.find(tex_id.value);
        if (it == textures_.end() || it->second.owned_by_target) return;
        eraseTexture(tex_id);
    }

    render::PixelSize textureSize(render::TextureId tex_id) const override {
        const auto it = textures_.find(tex_id.value);
        if (it == textures_.end()) return {};
        return {it->second.width, it->second.height};
    }

    // ---- 3D metody (nepodporovano v 2D MetalRendereru) -------------------------------------------
    Result<render::MeshId> createMesh(const render::MeshDesc&) override {
        return makeError(ErrorCode::Unsupported, "MetalRenderer: 3D meshes are not supported");
    }

    Status updateMeshPositions(render::MeshId, const float*, size_t) override {
        return makeError(ErrorCode::NotFound, "MetalRenderer: unknown mesh");
    }

    void destroyMesh(render::MeshId) override {}
    void drawMesh(const render::DrawMesh&) override {}
    void drawPoints(const render::DrawPoints&) override {}
    void drawLines(const render::DrawLines&) override {}

    // ---- offscreen render targets ----------------------------------------------------------------
    Result<render::TargetId> createTarget(int width, int height, bool depth) override {
        if (width <= 0 || height <= 0) {
            return makeError(ErrorCode::InvalidArgument, "createTarget: size must be positive");
        }
        id<MTLTexture> color_mtl =
            makeTexture2D(device_, width, height, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
        if (color_mtl == nil) {
            return makeError(ErrorCode::Device, "createTarget: MTLDevice failed to create target texture");
        }

        MetalTexture color;
        color.mtl_texture = color_mtl;
        color.width = width;
        color.height = height;
        color.format = io::PixelFormat::Rgba8;
        color.owned_by_target = true;

        const render::TextureId color_id{next_id_++};
        textures_[color_id.value] = color;

        MetalTarget target;
        target.color = color_id;
        target.width = width;
        target.height = height;
        target.has_depth = depth;

        const render::TargetId target_id{next_id_++};
        targets_[target_id.value] = target;
        return target_id;
    }

    Status resizeTarget(render::TargetId target_id, int width, int height) override {
        const auto it = targets_.find(target_id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "resizeTarget: unknown target");
        if (width <= 0 || height <= 0) {
            return makeError(ErrorCode::InvalidArgument, "resizeTarget: size must be positive");
        }
        MetalTarget& target = it->second;
        if (target.width == width && target.height == height) return okStatus();

        id<MTLTexture> color_mtl =
            makeTexture2D(device_, width, height, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead);
        if (color_mtl == nil) {
            return makeError(ErrorCode::Device, "resizeTarget: MTLDevice failed to resize target texture");
        }
        auto tex_it = textures_.find(target.color.value);
        if (tex_it == textures_.end()) {
            return makeError(ErrorCode::Device, "resizeTarget: target color texture missing");
        }
        tex_it->second.mtl_texture = color_mtl;
        tex_it->second.width = width;
        tex_it->second.height = height;
        target.width = width;
        target.height = height;
        return okStatus();
    }

    void destroyTarget(render::TargetId target_id) override {
        const auto it = targets_.find(target_id.value);
        if (it == targets_.end()) return;
        if (open_target_ == target_id.value) endTarget();
        const render::TextureId color = it->second.color;
        targets_.erase(it);
        eraseTexture(color);
    }

    Status beginTarget(render::TargetId target_id, const float clear_rgba[4]) override {
        const auto it = targets_.find(target_id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "beginTarget: unknown target");
        if (open_target_ != 0) return makeError(ErrorCode::Busy, "beginTarget: another target is open");
        const auto tex_it = textures_.find(it->second.color.value);
        if (tex_it == textures_.end() || tex_it->second.mtl_texture == nil) {
            return makeError(ErrorCode::Device, "beginTarget: target texture missing");
        }

        @autoreleasepool {
            MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
            pass.colorAttachments[0].texture = tex_it->second.mtl_texture;
            pass.colorAttachments[0].loadAction = MTLLoadActionClear;
            pass.colorAttachments[0].storeAction = MTLStoreActionStore;
            const double r = clear_rgba ? static_cast<double>(clear_rgba[0]) : 0.0;
            const double g = clear_rgba ? static_cast<double>(clear_rgba[1]) : 0.0;
            const double b = clear_rgba ? static_cast<double>(clear_rgba[2]) : 0.0;
            const double a = clear_rgba ? static_cast<double>(clear_rgba[3]) : 1.0;
            pass.colorAttachments[0].clearColor = MTLClearColorMake(r, g, b, a);

            id<MTLCommandBuffer> cmd = [command_queue_ commandBuffer];
            if (cmd == nil) return makeError(ErrorCode::Device, "beginTarget: failed to create MTLCommandBuffer");
            id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
            if (enc == nil) {
                return makeError(ErrorCode::Device, "beginTarget: failed to create MTLRenderCommandEncoder");
            }
            [enc endEncoding];
            [cmd commit];
            [cmd waitUntilCompleted];
        }

        open_target_ = target_id.value;
        return okStatus();
    }

    void endTarget() override { open_target_ = 0; }

    render::TextureId targetTexture(render::TargetId target_id) const override {
        const auto it = targets_.find(target_id.value);
        return it == targets_.end() ? render::TextureId{} : it->second.color;
    }

    Result<io::Image> readTarget(render::TargetId target_id) override {
        const auto it = targets_.find(target_id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "readTarget: unknown target");
        const MetalTarget& target = it->second;
        const auto tex_it = textures_.find(target.color.value);
        if (tex_it == textures_.end() || tex_it->second.mtl_texture == nil) {
            return makeError(ErrorCode::Device, "readTarget: target texture missing");
        }

        id<MTLTexture> tex = tex_it->second.mtl_texture;
        if (tex.storageMode == MTLStorageModeManaged) {
            @autoreleasepool {
                id<MTLCommandBuffer> cmd = [command_queue_ commandBuffer];
                if (cmd != nil) {
                    id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
                    if (blit != nil) {
                        [blit synchronizeResource:tex];
                        [blit endEncoding];
                    }
                    [cmd commit];
                    [cmd waitUntilCompleted];
                }
            }
        }

        // Metal uklada radky textury cile shora dolu: shodne s konvenci io::Image.
        io::Image out = io::makeImage(target.width, target.height, io::PixelFormat::Rgba8);
        const MTLRegion region =
            MTLRegionMake2D(0, 0, static_cast<NSUInteger>(target.width), static_cast<NSUInteger>(target.height));
        [tex getBytes:out.pixels.data()
          bytesPerRow:static_cast<NSUInteger>(out.stride)
           fromRegion:region
          mipmapLevel:0];
        return out;
    }

    // ---- obrazovka a zakladni stavy (bezpecne no-op v 2D MetalRendereru) -------------------------
    void beginFrame(int, int, const float[4]) override {
        if (open_target_ != 0) endTarget();
    }
    void setViewport(int, int, int, int) override {}
    void setBlend(render::BlendMode) override {}
    void setDepthTest(bool) override {}

    // ---- mereni a nativni handle -----------------------------------------------------------------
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

    uint64_t nativeHandle(render::TextureId tex_id) const override {
        const auto it = textures_.find(tex_id.value);
        if (it == textures_.end() || it->second.mtl_texture == nil) return 0;
        return static_cast<uint64_t>(reinterpret_cast<uintptr_t>((__bridge void*)it->second.mtl_texture));
    }

    void* rawTargetTexture(render::TargetId target_id) const {
        const auto it = targets_.find(target_id.value);
        if (it == targets_.end()) return nullptr;
        const auto tex_it = textures_.find(it->second.color.value);
        if (tex_it == textures_.end() || tex_it->second.mtl_texture == nil) return nullptr;
        return (__bridge void*)tex_it->second.mtl_texture;
    }

private:
    void eraseTexture(render::TextureId tex_id) {
        const auto it = textures_.find(tex_id.value);
        if (it == textures_.end()) return;
        if (!it->second.owned_by_target) {
            --live_textures_;
            texture_bytes_ -= imageBytes(it->second.width, it->second.height, it->second.format);
        }
        it->second.mtl_texture = nil;
        textures_.erase(it);
    }

    void uploadRegion(id<MTLTexture> tex, int x, int y, const io::Image& image) {
        const MTLRegion region =
            MTLRegionMake2D(static_cast<NSUInteger>(x), static_cast<NSUInteger>(y),
                            static_cast<NSUInteger>(image.width), static_cast<NSUInteger>(image.height));
        if (image.format == io::PixelFormat::Rgba8 && (image.stride % 4) == 0) {
            [tex replaceRegion:region
                   mipmapLevel:0
                     withBytes:image.pixels.data()
                   bytesPerRow:static_cast<NSUInteger>(image.stride)];
            return;
        }
        convertToRgba8(image, scratch_rgba_);
        [tex replaceRegion:region
               mipmapLevel:0
                 withBytes:scratch_rgba_.data()
               bytesPerRow:static_cast<NSUInteger>(image.width) * 4u];
    }

    void countUpload(const io::Image& image) {
        ++uploads_;
        uploaded_bytes_ += imageBytes(image.width, image.height, image.format);
    }

    id<MTLDevice>                              device_ = nil;
    id<MTLCommandQueue>                        command_queue_ = nil;
    std::unordered_map<uint32_t, MetalTexture> textures_;
    std::unordered_map<uint32_t, MetalTarget>  targets_;
    std::vector<uint8_t>                       scratch_rgba_;
    uint32_t                                   next_id_ = 1;
    uint32_t                                   open_target_ = 0;
    int                                        live_textures_ = 0;
    uint64_t                                   texture_bytes_ = 0;
    uint64_t                                   uploads_ = 0;
    uint64_t                                   uploaded_bytes_ = 0;
};

}  // namespace

Result<std::unique_ptr<render::IRenderer>> createMetalRenderer(void* mtl_device) {
    if (mtl_device == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "createMetalRenderer: mtl_device is null");
    }
    id<MTLDevice> device = (__bridge id<MTLDevice>)mtl_device;
    id<MTLCommandQueue> queue = [device newCommandQueue];
    if (queue == nil) {
        return makeError(ErrorCode::Device, "createMetalRenderer: failed to create MTLCommandQueue");
    }
    const char* name = device.name != nil ? [device.name UTF8String] : nullptr;
    LOG_INFO("gui", "MetalRenderer initialized on %s", name ? name : "unknown");
    return std::unique_ptr<render::IRenderer>(new MetalRenderer(device, queue));
}

void* metalTargetTexture(render::IRenderer& r, render::TargetId target_id) {
    auto* metal = dynamic_cast<MetalRenderer*>(&r);
    if (metal == nullptr) return nullptr;
    return metal->rawTargetTexture(target_id);
}

}  // namespace ithaca::gui
