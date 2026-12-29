// @component gui
// @purpose   Zastupna implementace EmbeddedView pro platformy mimo macOS a Windows (Linux apod.): validace a ErrorCode::Unsupported.
// @depends   core, io, view, render_api
// @thread    gui
#include <ithaca/core/result.h>
#include <ithaca/gui/embedded_view.h>
#include <ithaca/gui/images.h>
#include <ithaca/io/image.h>
#include <ithaca/render/memory_renderer.h>
#include <ithaca/render/renderer.h>
#include <ithaca/view/app.h>
#include <ithaca/view/dialogs.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::gui {

namespace {

// Stejna pravidla jako util::isValidAppId (1..48 znaku, a-z A-Z 0-9 '-' '_').
bool isValidEmbeddedAppId(const std::string& app) noexcept {
    if (app.empty() || app.size() > 48) return false;
    for (const char c : app) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = (c >= '0' && c <= '9');
        const bool mark = (c == '-' || c == '_');
        if (!letter && !digit && !mark) return false;
    }
    return true;
}

class StubDialogs final : public view::Dialogs {
public:
    view::DialogId openFile(const std::vector<view::FileFilter>&, const std::string&, bool) override { return 0; }
    view::DialogId openFolder(const std::string&) override { return 0; }
    view::DialogId saveFile(const std::vector<view::FileFilter>&, const std::string&) override { return 0; }
    bool take(view::DialogId, std::vector<std::string>&) override { return false; }
};

class StubImages final : public Images {
public:
    Result<view::ImageId> load(const std::string&) override {
        return makeError(ErrorCode::Unsupported, "Images::load: embedded view is not supported on this platform");
    }
    Result<view::ImageId> create(const io::Image&) override {
        return makeError(ErrorCode::Unsupported, "Images::create: embedded view is not supported on this platform");
    }
    Status update(view::ImageId, const io::Image&) override {
        return makeError(ErrorCode::Unsupported, "Images::update: embedded view is not supported on this platform");
    }
    void release(view::ImageId) override {}
    view::Vec size(view::ImageId) const override { return {}; }
    void postUpdate(view::ImageId, std::shared_ptr<const io::Image>) override {}
    void postRegion(view::ImageId, PixelRect, std::shared_ptr<const io::Image>) override {}
    uint64_t version(view::ImageId) const override { return 0; }
    void setUploadBudget(int, float) override {}
    Result<view::ImageId> wrapTexture(render::TextureId) override {
        return makeError(ErrorCode::Unsupported, "Images::wrapTexture: embedded view is not supported on this platform");
    }
    render::TextureId textureOf(view::ImageId) const override { return {}; }
};

class StubServices final : public AppServices {
public:
    explicit StubServices(render::IRenderer& renderer) : renderer_(renderer) {}

    void setTitle(const std::string&) override {}
    void requestQuit() override {}
    Status openUrl(const std::string&) override {
        return makeError(ErrorCode::Unsupported, "openUrl: embedded view is not supported on this platform");
    }
    Status revealInFileManager(const std::string&) override {
        return makeError(ErrorCode::Unsupported, "revealInFileManager: embedded view is not supported on this platform");
    }
    void setClipboardText(const std::string&) override {}
    view::Dialogs& dialogs() override { return dialogs_; }
    Images& images() override { return images_; }
    void defer(std::function<void()>) override {}
    void requestScreenshot(const std::string&) override {}
    void setFramePacing(const FramePacing&) override {}
    void setWindowSize(int, int) override {}
    view::Vec windowSize() const override { return {}; }
    float pixelScale() const override { return 1.f; }
    render::IRenderer& renderer() override { return renderer_; }

private:
    render::IRenderer& renderer_;
    StubDialogs        dialogs_;
    StubImages         images_;
};

}  // namespace

struct EmbeddedView::Impl {
    Impl() : services(renderer) {}

    render::MemoryRenderer renderer;
    StubServices           services;
    view::FrameInfo        frame_info;
    bool                   paused = false;
};

EmbeddedView::EmbeddedView() : impl_(std::make_unique<Impl>()) {}

EmbeddedView::~EmbeddedView() = default;

Result<std::unique_ptr<EmbeddedView>> EmbeddedView::attach(NativeViewHandle parent, const EmbeddedViewSpec& spec,
                                                           const AppFactory& make) {
    if (!parent.valid()) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: parent view handle is null");
    }
    if (!isValidEmbeddedAppId(spec.app_id)) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: app_id is not a valid application id");
    }
    if (spec.width <= 0 || spec.height <= 0 || spec.min_width <= 0 || spec.min_height <= 0) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: view dimensions must be positive");
    }
    if (!make) {
        return makeError(ErrorCode::InvalidArgument, "EmbeddedView::attach: application factory is empty");
    }
    return makeError(ErrorCode::Unsupported, "EmbeddedView::attach: embedded view is not supported on this platform");
}

render::RendererStats EmbeddedView::detach() { return {}; }

bool EmbeddedView::isAttached() const noexcept { return false; }

void EmbeddedView::setSize(int, int) {}

void EmbeddedView::setPixelScale(float) {}

void EmbeddedView::setPaused(bool paused) { impl_->paused = paused; }

bool EmbeddedView::isPaused() const noexcept { return impl_->paused; }

bool EmbeddedView::renderFrame() { return false; }

AppServices& EmbeddedView::services() { return impl_->services; }

render::IRenderer& EmbeddedView::renderer() { return impl_->renderer; }

const view::FrameInfo& EmbeddedView::lastFrame() const { return impl_->frame_info; }

render::PixelSize EmbeddedView::framePixelSize() const { return {}; }

Result<io::Image> EmbeddedView::captureFrame() {
    return makeError(ErrorCode::Unsupported, "EmbeddedView::captureFrame: embedded view is not supported on this platform");
}

std::optional<view::Box> EmbeddedView::lastBox(const std::string&) const { return std::nullopt; }

void EmbeddedView::injectMouseMove(view::Vec) {}

void EmbeddedView::injectMouseButton(int, bool) {}

void EmbeddedView::injectMouseWheel(float) {}

void EmbeddedView::injectKey(view::Key, bool) {}

void EmbeddedView::injectModifiers(uint8_t) {}

void EmbeddedView::injectText(const std::string&) {}

void EmbeddedView::injectDrop(const std::vector<std::string>&) {}

void EmbeddedView::injectSystemEvent(const SystemEvent&) {}

}  // namespace ithaca::gui
