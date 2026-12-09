// @component render
// @purpose   Implementace IRenderer nad OpenGL 3.3 core: textury, site a 3D kresleni (GlScene), cile mimo obrazovku, zakladni stavy.
// @depends   log
// @thread    gui
#include "gl_headers.h"
#include "gl_scene.h"
#include "native_handle.h"

#include <ithaca/log/log.h>
#include <ithaca/render/opengl.h>

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace ithaca::render {

namespace {

// Format obrazku prevedeny na trojici konstant OpenGL.
struct GlFormat {
    GLint  internal = GL_RGBA8;
    GLenum format = GL_RGBA;
};

GlFormat glFormatOf(io::PixelFormat format) {
    switch (format) {
        case io::PixelFormat::Gray8: return {GL_R8, GL_RED};
        case io::PixelFormat::Rgb8:  return {GL_RGB8, GL_RGB};
        case io::PixelFormat::Rgba8: return {GL_RGBA8, GL_RGBA};
    }
    return {};
}

struct Texture {
    GLuint          name = 0;
    int             width = 0;
    int             height = 0;
    io::PixelFormat format = io::PixelFormat::Rgba8;
    TextureOptions  options;
    bool            owned_by_target = false;
};

struct Target {
    GLuint    framebuffer = 0;
    GLuint    depth = 0;          // renderbuffer hloubky; 0 = bez hloubky
    TextureId color;
    int       width = 0;
    int       height = 0;
    bool      has_depth = false;
};

uint64_t imageBytes(int width, int height, io::PixelFormat format) {
    return static_cast<uint64_t>(width) * static_cast<uint64_t>(height) * static_cast<uint64_t>(io::bytesPerPixel(format));
}

class GlRenderer final : public IRenderer, public INativeTextures {
public:
    ~GlRenderer() override {
        // Zdroje, ktere volajici nezrusil, se uvolni tady (a ohlasi do logu - je to unik).
        if (!targets_.empty() || live_textures_ > 0 || scene_.meshCount() > 0) {
            LOG_WARN("render", "renderer destroyed with %d textures, %d targets and %d meshes still alive", live_textures_,
                     static_cast<int>(targets_.size()), scene_.meshCount());
        }
        scene_.release();
        while (!targets_.empty()) destroyTarget(TargetId{targets_.begin()->first});
        while (!textures_.empty()) eraseTexture(TextureId{textures_.begin()->first});
    }

    // ---- textury ---------------------------------------------------------------------------------
    Result<TextureId> createTexture(const io::Image& image, const TextureOptions& options) override {
        if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "createTexture: invalid image");
        Texture texture;
        glGenTextures(1, &texture.name);
        if (texture.name == 0) return makeError(ErrorCode::Device, "createTexture: glGenTextures failed");
        texture.options = options;
        allocate(texture, image.width, image.height, image.format, &image);
        const TextureId id{next_id_++};
        textures_[id.value] = texture;
        ++live_textures_;
        return id;
    }

    Status updateTexture(TextureId id, const io::Image& image) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || it->second.owned_by_target) return makeError(ErrorCode::NotFound, "updateTexture: unknown texture");
        if (!image.valid()) return makeError(ErrorCode::InvalidArgument, "updateTexture: invalid image");
        Texture& texture = it->second;
        if (texture.width != image.width || texture.height != image.height || texture.format != image.format) {
            texture_bytes_ -= imageBytes(texture.width, texture.height, texture.format);
            allocate(texture, image.width, image.height, image.format, &image);
        } else {
            upload(texture, 0, 0, image);
        }
        return okStatus();
    }

    Status updateTextureRegion(TextureId id, int x, int y, const io::Image& part) override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end() || it->second.owned_by_target) return makeError(ErrorCode::NotFound, "updateTextureRegion: unknown texture");
        if (!part.valid()) return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: invalid image");
        Texture& texture = it->second;
        if (part.format != texture.format) return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: pixel format differs");
        if (x < 0 || y < 0 || x + part.width > texture.width || y + part.height > texture.height) {
            return makeError(ErrorCode::InvalidArgument, "updateTextureRegion: region outside the texture");
        }
        upload(texture, x, y, part);
        return okStatus();
    }

    void destroyTexture(TextureId id) override {
        const auto it = textures_.find(id.value);
        // Texturu cile nejde zrusit zvlast - zanikne s cilem (destroyTarget).
        if (it == textures_.end() || it->second.owned_by_target) return;
        eraseTexture(id);
    }

    PixelSize textureSize(TextureId id) const override {
        const auto it = textures_.find(id.value);
        if (it == textures_.end()) return {};
        return {it->second.width, it->second.height};
    }

    // ---- site a 3D kresleni (GlScene) ---------------------------------------------------------------
    Result<MeshId> createMesh(const MeshDesc& mesh) override {
        if (mesh.positions == nullptr || mesh.vertex_count == 0) return makeError(ErrorCode::InvalidArgument, "createMesh: no positions");
        if (mesh.triangles == nullptr || mesh.triangle_count == 0) return makeError(ErrorCode::InvalidArgument, "createMesh: no triangles");
        for (size_t i = 0; i < mesh.triangle_count * 3; ++i) {
            if (mesh.triangles[i] >= mesh.vertex_count) return makeError(ErrorCode::InvalidArgument, "createMesh: triangle index out of range");
        }
        const MeshId id{next_id_++};
        const Status created = scene_.createMesh(id.value, mesh);
        if (!created.ok()) return created;
        return id;
    }

    Status updateMeshPositions(MeshId id, const float* positions, size_t vertex_count) override {
        return scene_.updatePositions(id.value, positions, vertex_count);
    }

    void destroyMesh(MeshId id) override { scene_.destroyMesh(id.value); }

    void drawMesh(const DrawMesh& draw) override {
        GLuint texture = 0;
        if ((draw.material == Material::Textured || draw.material == Material::TexturedLit) && draw.texture.valid()) {
            const auto it = textures_.find(draw.texture.value);
            if (it != textures_.end()) texture = it->second.name;
        }
        GLuint bump = 0;
        if (draw.material == Material::TexturedLit && draw.bump_texture.valid()) {
            const auto it = textures_.find(draw.bump_texture.value);
            if (it != textures_.end()) bump = it->second.name;
        }
        if (scene_.drawMesh(draw, texture, bump)) ++draw_calls_;
    }

    void drawPoints(const DrawPoints& draw) override {
        if (scene_.drawPoints(draw, static_cast<float>(viewport_width_), static_cast<float>(viewport_height_))) ++draw_calls_;
    }

    void drawLines(const DrawLines& draw) override {
        if (scene_.drawLines(draw, static_cast<float>(viewport_width_), static_cast<float>(viewport_height_))) ++draw_calls_;
    }

    // ---- cile --------------------------------------------------------------------------------------
    Result<TargetId> createTarget(int width, int height, bool depth) override {
        if (width <= 0 || height <= 0) return makeError(ErrorCode::InvalidArgument, "createTarget: size must be positive");
        Target target;
        target.has_depth = depth;
        Texture color;
        glGenTextures(1, &color.name);
        glGenFramebuffers(1, &target.framebuffer);
        if (color.name == 0 || target.framebuffer == 0) return makeError(ErrorCode::Device, "createTarget: cannot create framebuffer");
        color.owned_by_target = true;
        target.color = TextureId{next_id_++};
        textures_[target.color.value] = color;
        const Status built = buildTarget(target, width, height);
        if (!built.ok()) {
            glDeleteFramebuffers(1, &target.framebuffer);
            if (target.depth) glDeleteRenderbuffers(1, &target.depth);
            eraseTexture(target.color);
            return built;
        }
        const TargetId id{next_id_++};
        targets_[id.value] = target;
        return id;
    }

    Status resizeTarget(TargetId id, int width, int height) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "resizeTarget: unknown target");
        if (width <= 0 || height <= 0) return makeError(ErrorCode::InvalidArgument, "resizeTarget: size must be positive");
        if (it->second.width == width && it->second.height == height) return okStatus();
        return buildTarget(it->second, width, height);
    }

    void destroyTarget(TargetId id) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return;
        if (open_target_ == id.value) endTarget();
        glDeleteFramebuffers(1, &it->second.framebuffer);
        if (it->second.depth) glDeleteRenderbuffers(1, &it->second.depth);
        const TextureId color = it->second.color;
        targets_.erase(it);
        eraseTexture(color);
    }

    Status beginTarget(TargetId id, const float clear_rgba[4]) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "beginTarget: unknown target");
        if (open_target_ != 0) return makeError(ErrorCode::Busy, "beginTarget: another target is open");
        open_target_ = id.value;
        glBindFramebuffer(GL_FRAMEBUFFER, it->second.framebuffer);
        setViewport(0, 0, it->second.width, it->second.height);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(clear_rgba[0], clear_rgba[1], clear_rgba[2], clear_rgba[3]);
        GLbitfield mask = GL_COLOR_BUFFER_BIT;
        if (it->second.has_depth) {
            glDepthMask(GL_TRUE);
            mask |= GL_DEPTH_BUFFER_BIT;
        }
        glClear(mask);
        return okStatus();
    }

    void endTarget() override {
        if (open_target_ == 0) return;
        open_target_ = 0;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    TextureId targetTexture(TargetId id) const override {
        const auto it = targets_.find(id.value);
        return it == targets_.end() ? TextureId{} : it->second.color;
    }

    Result<io::Image> readTarget(TargetId id) override {
        const auto it = targets_.find(id.value);
        if (it == targets_.end()) return makeError(ErrorCode::NotFound, "readTarget: unknown target");
        const Target& target = it->second;
        io::Image flipped = io::makeImage(target.width, target.height, io::PixelFormat::Rgba8);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, target.framebuffer);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, target.width, target.height, GL_RGBA, GL_UNSIGNED_BYTE, flipped.pixels.data());
        const GLenum gl_error = glGetError();
        // Vratit cteni tam, kde bylo: otevreny cil, nebo obrazovka.
        GLuint restore = 0;
        if (open_target_ != 0) restore = targets_[open_target_].framebuffer;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, restore);
        if (gl_error != GL_NO_ERROR) return makeError(ErrorCode::Device, "readTarget: glReadPixels failed");
        // OpenGL cte radky zdola nahoru; obrazek knihovny je ma shora dolu.
        io::Image image = io::makeImage(target.width, target.height, io::PixelFormat::Rgba8);
        const size_t row_bytes = static_cast<size_t>(image.stride);
        for (int y = 0; y < target.height; ++y) {
            std::memcpy(&image.pixels[static_cast<size_t>(y) * row_bytes],
                        &flipped.pixels[static_cast<size_t>(target.height - 1 - y) * row_bytes], row_bytes);
        }
        return image;
    }

    // ---- obrazovka a stavy ---------------------------------------------------------------------------
    void beginFrame(int width, int height, const float clear_rgba[4]) override {
        if (open_target_ != 0) endTarget();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        setViewport(0, 0, width, height);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(clear_rgba[0], clear_rgba[1], clear_rgba[2], clear_rgba[3]);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void setViewport(int x, int y, int width, int height) override {
        viewport_width_ = width;
        viewport_height_ = height;
        glViewport(x, y, width, height);
    }

    void setBlend(BlendMode mode) override {
        if (mode == BlendMode::None) {
            glDisable(GL_BLEND);
            return;
        }
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        if (mode == BlendMode::Alpha) glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    }

    void setDepthTest(bool enabled) override {
        if (enabled) glEnable(GL_DEPTH_TEST);
        else glDisable(GL_DEPTH_TEST);
    }

    RendererStats stats() const override {
        RendererStats out;
        out.textures = live_textures_;
        out.targets = static_cast<int>(targets_.size());
        out.texture_bytes = texture_bytes_;
        out.uploads = uploads_;
        out.uploaded_bytes = uploaded_bytes_;
        out.meshes = scene_.meshCount();
        out.draw_calls = draw_calls_;
        return out;
    }

    uint64_t nativeHandle(TextureId id) const override {
        const auto it = textures_.find(id.value);
        return it == textures_.end() ? 0 : static_cast<uint64_t>(it->second.name);
    }

private:
    // Zrusi texturu vcetne textury cile (tu smi rusit jen destroyTarget).
    void eraseTexture(TextureId id) {
        const auto it = textures_.find(id.value);
        if (it == textures_.end()) return;
        if (!it->second.owned_by_target) {
            --live_textures_;
            texture_bytes_ -= imageBytes(it->second.width, it->second.height, it->second.format);
        }
        glDeleteTextures(1, &it->second.name);
        textures_.erase(it);
    }

    // Zalozi (nebo znovu zalozi) uloziste textury a volitelne nahraje data.
    void allocate(Texture& texture, int width, int height, io::PixelFormat format, const io::Image* image) {
        texture.width = width;
        texture.height = height;
        texture.format = format;
        const GlFormat gl = glFormatOf(format);
        glBindTexture(GL_TEXTURE_2D, texture.name);
        const GLint filter = texture.options.filter == TextureFilter::Linear ? GL_LINEAR : GL_NEAREST;
        const GLint wrap = texture.options.wrap == TextureWrap::Repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
        if (format == io::PixelFormat::Gray8) {
            // Seda textura se cte jako (r, r, r, 1), aby se kreslila stejne jako barevna.
            const GLint swizzle[4] = {GL_RED, GL_RED, GL_RED, GL_ONE};
            glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
        }
        setUnpack(image);
        glTexImage2D(GL_TEXTURE_2D, 0, gl.internal, width, height, 0, gl.format, GL_UNSIGNED_BYTE,
                     image ? image->pixels.data() : nullptr);
        resetUnpack();
        glBindTexture(GL_TEXTURE_2D, 0);
        if (!texture.owned_by_target) texture_bytes_ += imageBytes(width, height, format);
        if (image) countUpload(*image);
    }

    void upload(const Texture& texture, int x, int y, const io::Image& image) {
        const GlFormat gl = glFormatOf(image.format);
        glBindTexture(GL_TEXTURE_2D, texture.name);
        setUnpack(&image);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, image.width, image.height, gl.format, GL_UNSIGNED_BYTE, image.pixels.data());
        resetUnpack();
        glBindTexture(GL_TEXTURE_2D, 0);
        countUpload(image);
    }

    // Radek obrazku muze byt delsi nez sirka * bajty na pixel (stride).
    static void setUnpack(const io::Image* image) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (image) glPixelStorei(GL_UNPACK_ROW_LENGTH, image->stride / io::bytesPerPixel(image->format));
    }
    static void resetUnpack() { glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); }

    void countUpload(const io::Image& image) {
        ++uploads_;
        uploaded_bytes_ += imageBytes(image.width, image.height, image.format);
    }

    // Postavi framebuffer cile v danem rozmeru (pouziva se pri vzniku i zmene rozmeru).
    Status buildTarget(Target& target, int width, int height) {
        Texture& color = textures_[target.color.value];
        allocate(color, width, height, io::PixelFormat::Rgba8, nullptr);
        glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color.name, 0);
        if (target.has_depth) {
            if (target.depth == 0) glGenRenderbuffers(1, &target.depth);
            glBindRenderbuffer(GL_RENDERBUFFER, target.depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, target.depth);
        }
        const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        GLuint restore = 0;
        if (open_target_ != 0) restore = targets_[open_target_].framebuffer;
        glBindFramebuffer(GL_FRAMEBUFFER, restore);
        if (status != GL_FRAMEBUFFER_COMPLETE) return makeError(ErrorCode::Device, "render target framebuffer is incomplete");
        target.width = width;
        target.height = height;
        return okStatus();
    }

    std::unordered_map<uint32_t, Texture> textures_;
    std::unordered_map<uint32_t, Target>  targets_;
    uint32_t next_id_ = 1;
    uint32_t open_target_ = 0;
    int      live_textures_ = 0;
    uint64_t texture_bytes_ = 0;
    uint64_t uploads_ = 0;
    uint64_t uploaded_bytes_ = 0;
    uint64_t draw_calls_ = 0;
    int      viewport_width_ = 1;          // prave nastavena vykreslovaci oblast (sirka car a bodu v pixelech)
    int      viewport_height_ = 1;
    detail::GlScene scene_;
};

}  // namespace

Result<std::unique_ptr<IRenderer>> createOpenGlRenderer(GlLoader loader) {
#if ITHACA_RENDER_USES_GLAD
    if (loader == nullptr) return makeError(ErrorCode::InvalidArgument, "createOpenGlRenderer: loader is required on this platform");
    if (gladLoadGL(reinterpret_cast<GLADloadfunc>(loader)) == 0) {
        return makeError(ErrorCode::Device, "createOpenGlRenderer: cannot load OpenGL functions");
    }
#else
    (void)loader;
#endif
    GLint major = 0;
    GLint minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    if (major < 3 || (major == 3 && minor < 3)) {
        return makeError(ErrorCode::Device, "createOpenGlRenderer: OpenGL 3.3 core is required, context has " +
                                                std::to_string(major) + "." + std::to_string(minor));
    }
    const char* name = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    LOG_INFO("render", "OpenGL %d.%d, %s", major, minor, name ? name : "?");
    return std::unique_ptr<IRenderer>(new GlRenderer());
}

uint64_t nativeTextureHandle(const IRenderer& renderer, TextureId id) {
    if (const auto* native = dynamic_cast<const INativeTextures*>(&renderer)) return native->nativeHandle(id);
    return id.value;
}

}  // namespace ithaca::render
