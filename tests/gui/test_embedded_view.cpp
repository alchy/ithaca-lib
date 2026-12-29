// @component gui-tests
// @purpose   Test vlozeneho pohledu EmbeddedView (bez SDL3 a bez OpenGL): validace vstupu, 2 soubezne instance s ruznymi motivy/meritky/DPI, klik, captureFrame, resize/setPixelScale a detach bez uniku a UAF.
// @depends   gui, core, io, view, render_api, testkit
// @thread    gui
//
// Program linkuje vyhradne ithaca::gui_embedded (zadne ithaca::gui, zadne SDL3, zadne OpenGL).
// Na macOS vytvari offscreen NSView* bez viditelneho okna, na Windows skryte top-level HWND bez
// ShowWindow. Pokud na headless stroji neni dostupne graficke zarizeni (ErrorCode::Device), test
// vypise duvod a skonci kodem 77 (CTest ho oznaci jako preskoceny).
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/gui/embedded_view.h>
#include <ithaca/gui/images.h>
#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>
#include <ithaca/testkit/fake_renderer.h>
#include <ithaca/view/app.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/ui.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#if defined(__APPLE__)
#  import <AppKit/AppKit.h>
#  import <Foundation/Foundation.h>
#elif defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

using namespace ithaca;

namespace {

constexpr int kSkipExitCode = 77;  // shodne se SKIP_RETURN_CODE v tests/gui/CMakeLists.txt

io::Image solidImage(int width, int height, uint8_t r, uint8_t g, uint8_t b) {
    io::Image image = io::makeImage(width, height, io::PixelFormat::Rgba8);
    for (size_t i = 0; i + 3 < image.pixels.size(); i += 4) {
        image.pixels[i + 0] = r;
        image.pixels[i + 1] = g;
        image.pixels[i + 2] = b;
        image.pixels[i + 3] = 255;
    }
    return image;
}

class NoopApp final : public view::IApp {
public:
    void draw(view::Ui&) override {}
};

#if defined(__APPLE__)

struct TestNativeHost {
    NSView* view = nil;

    TestNativeHost(int width, int height) {
        @autoreleasepool {
            static bool app_initialized = false;
            if (!app_initialized) {
                NSApplication* app = [NSApplication sharedApplication];
                if (app != nil) {
                    [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
                }
                app_initialized = true;
            }
            view = [[NSView alloc] initWithFrame:NSMakeRect(0.0, 0.0, static_cast<CGFloat>(width), static_cast<CGFloat>(height))];
            view.wantsLayer = YES;
        }
    }

    ~TestNativeHost() {
        @autoreleasepool {
            view = nil;
        }
    }

    TestNativeHost(const TestNativeHost&) = delete;
    TestNativeHost& operator=(const TestNativeHost&) = delete;

    gui::NativeViewHandle handle() const noexcept { return gui::NativeViewHandle{(__bridge void*)view}; }
};

#elif defined(_WIN32)

struct TestNativeHost {
    HWND hwnd = nullptr;

    TestNativeHost(int width, int height) {
        static const wchar_t kClassName[] = L"IthacaEmbeddedViewTestHost";
        HINSTANCE instance = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = instance;
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);  // ERROR_CLASS_ALREADY_EXISTS je pri vice instancich v poradku

        RECT rc{0, 0, width, height};
        AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);
        hwnd = CreateWindowExW(
            0,
            kClassName,
            L"ithaca-embedded-view-test",
            WS_OVERLAPPEDWINDOW,  // bez WS_VISIBLE a bez ShowWindow -> zcela skryte okno
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            rc.right - rc.left,
            rc.bottom - rc.top,
            nullptr,
            nullptr,
            instance,
            nullptr);
    }

    ~TestNativeHost() {
        if (hwnd != nullptr) {
            DestroyWindow(hwnd);
            hwnd = nullptr;
        }
    }

    TestNativeHost(const TestNativeHost&) = delete;
    TestNativeHost& operator=(const TestNativeHost&) = delete;

    gui::NativeViewHandle handle() const noexcept { return gui::NativeViewHandle{static_cast<void*>(hwnd)}; }
};

#else

struct TestNativeHost {
    int dummy = 0;

    TestNativeHost(int, int) {}
    gui::NativeViewHandle handle() const noexcept { return gui::NativeViewHandle{const_cast<int*>(&dummy)}; }
};

#endif

#if defined(__APPLE__) || defined(_WIN32)

struct InstanceState {
    int          frames = 0;
    int          clicks = 0;
    bool         image_created = false;
    bool         shutdown_called = false;
    gui::ThemeId seen_theme = gui::ThemeId::N1;
    bool         seen_dark = false;
    float        seen_ui_scale = 0.f;
    float        seen_view_scale = 0.f;
};

class EmbeddedProbeApp final : public view::IApp {
public:
    EmbeddedProbeApp(gui::AppServices& services, InstanceState& state, uint8_t r, uint8_t g, uint8_t b)
        : state_(state) {
        const Result<view::ImageId> created = services.images().create(solidImage(32, 32, r, g, b));
        if (created.ok()) {
            image_ = created.value();
            state_.image_created = true;
        }
    }

    void draw(view::Ui& ui) override {
        ++state_.frames;
        state_.seen_theme = gui::currentTheme();
        state_.seen_dark = gui::isDarkTheme();
        state_.seen_ui_scale = gui::uiScale();
        state_.seen_view_scale = ui.scale();

        view::Canvas& canvas = ui.canvas("art", {20.f, 88.f, 224.f, 112.f});
        canvas.rect({20.f, 88.f, 224.f, 112.f}, view::Ink::Panel, 4.f);
        canvas.grain({28.f, 96.f, 96.f, 96.f}, 4.f, 0.8f);
        if (image_.valid()) {
            canvas.image(image_, {136.f, 96.f, 96.f, 96.f});
        }

        ui.place({24.f, 24.f, 140.f, 36.f});
        if (ui.button("btn", "Action").clicked) {
            ++state_.clicks;
        }
        ui.place({180.f, 30.f, 220.f, 24.f});
        ui.text("Embedded Instance");
    }

    void onShutdown() override { state_.shutdown_called = true; }

private:
    InstanceState& state_;
    view::ImageId  image_;
};

// Klik levym tlacitkem pres 4 deterministicke snimky (pohyb, stisk, pusteni, dobeh).
void injectClick(gui::EmbeddedView& target, view::Vec pos, gui::EmbeddedView* observer = nullptr) {
    target.injectMouseMove(pos);
    CHECK(target.renderFrame());
    if (observer != nullptr) CHECK(observer->renderFrame());
    target.injectMouseButton(view::MouseLeft, true);
    CHECK(target.renderFrame());
    if (observer != nullptr) CHECK(observer->renderFrame());
    target.injectMouseButton(view::MouseLeft, false);
    CHECK(target.renderFrame());
    if (observer != nullptr) CHECK(observer->renderFrame());
    CHECK(target.renderFrame());
}

size_t distinctColors(const io::Image& image) {
    std::set<uint32_t> colors;
    const int step_y = image.height > 128 ? 5 : 2;
    const int step_x = image.width > 128 ? 5 : 2;
    for (int y = 0; y < image.height; y += step_y) {
        const uint8_t* row = image.pixels.data() + static_cast<size_t>(y) * static_cast<size_t>(image.stride);
        for (int x = 0; x < image.width; x += step_x) {
            const uint8_t* p = row + static_cast<size_t>(x) * 4u;
            colors.insert(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                          (static_cast<uint32_t>(p[2]) << 16));
        }
    }
    return colors.size();
}

#endif

}  // namespace

TEST_CASE("embedded_view: gui_core ImageStore funguje bez SDL3 a bez OpenGL") {
    testkit::FakeRenderer renderer;
    {
        gui::ImageStore images(renderer);
        const Result<view::ImageId> created = images.create(solidImage(16, 16, 200, 90, 40));
        REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
        CHECK(images.size(created.value()).x == doctest::Approx(16.f));
        CHECK(images.size(created.value()).y == doctest::Approx(16.f));
        CHECK(renderer.stats().textures == 1);
        images.release(created.value());
        CHECK(renderer.stats().textures == 0);
    }
    CHECK(renderer.stats().textures == 0);
}

TEST_CASE("embedded_view: neplatne vstupy attach vraci InvalidArgument") {
    const gui::AppFactory valid_factory = [](gui::AppServices&) { return std::make_unique<NoopApp>(); };

    auto expectInvalid = [](const Result<std::unique_ptr<gui::EmbeddedView>>& res) {
        CHECK_FALSE(res.ok());
#if defined(__APPLE__) || defined(_WIN32)
        CHECK(res.error().code == ErrorCode::InvalidArgument);
#else
        CHECK((res.error().code == ErrorCode::InvalidArgument || res.error().code == ErrorCode::Unsupported));
#endif
    };

    // 1. Null rodicovsky handle.
    {
        gui::EmbeddedViewSpec spec;
        spec.app_id = "ithaca-embedded-invalid";
        spec.width = 400;
        spec.height = 300;
        spec.target_fps = 0.f;
        expectInvalid(gui::EmbeddedView::attach(gui::NativeViewHandle{nullptr}, spec, valid_factory));
    }

    TestNativeHost host(400, 300);
    REQUIRE(host.handle().valid());

    // 2. Neplatne app_id (prazdne i s nepovolenymi znaky).
    {
        gui::EmbeddedViewSpec spec;
        spec.app_id = "";
        spec.width = 400;
        spec.height = 300;
        spec.target_fps = 0.f;
        expectInvalid(gui::EmbeddedView::attach(host.handle(), spec, valid_factory));

        spec.app_id = "bad id/with slash";
        expectInvalid(gui::EmbeddedView::attach(host.handle(), spec, valid_factory));
    }

    // 3. Nulove nebo zaporne rozmery.
    {
        gui::EmbeddedViewSpec spec;
        spec.app_id = "ithaca-embedded-size";
        spec.width = 0;
        spec.height = 300;
        spec.target_fps = 0.f;
        expectInvalid(gui::EmbeddedView::attach(host.handle(), spec, valid_factory));

        spec.width = 400;
        spec.height = 0;
        expectInvalid(gui::EmbeddedView::attach(host.handle(), spec, valid_factory));

        spec.width = -32;
        spec.height = 200;
        expectInvalid(gui::EmbeddedView::attach(host.handle(), spec, valid_factory));
    }

    // 4. Prazdna tovarna.
    {
        gui::EmbeddedViewSpec spec;
        spec.app_id = "ithaca-embedded-factory";
        spec.width = 400;
        spec.height = 300;
        spec.target_fps = 0.f;
        expectInvalid(gui::EmbeddedView::attach(host.handle(), spec, gui::AppFactory{}));
    }
}

#if defined(__APPLE__) || defined(_WIN32)

TEST_CASE("embedded_view: 2 soubezne instance, motivy, meritka, klik, captureFrame, resize/DPI a detach bez UAF") {
#  if defined(__APPLE__)
    @autoreleasepool
#  endif
    {
        TestNativeHost host1(480, 320);
        TestNativeHost host2(520, 340);
        REQUIRE(host1.handle().valid());
        REQUIRE(host2.handle().valid());

        InstanceState state1;
        InstanceState state2;

        gui::EmbeddedViewSpec spec1;
        spec1.app_id = "ithaca-embedded-one";
        spec1.width = 480;
        spec1.height = 320;
        spec1.min_width = 240;
        spec1.min_height = 180;
        spec1.theme = gui::ThemeId::TerracottaDark;
        spec1.ui_scale = 1.0f;
        spec1.target_fps = 0.f;

        gui::EmbeddedViewSpec spec2;
        spec2.app_id = "ithaca-embedded-two";
        spec2.width = 520;
        spec2.height = 340;
        spec2.min_width = 240;
        spec2.min_height = 180;
        spec2.theme = gui::ThemeId::NocturnoLight;
        spec2.ui_scale = 1.5f;
        spec2.target_fps = 0.f;

        Result<std::unique_ptr<gui::EmbeddedView>> attached1 = gui::EmbeddedView::attach(
            host1.handle(), spec1, [&state1](gui::AppServices& services) {
                return std::make_unique<EmbeddedProbeApp>(services, state1, 220, 40, 40);
            });
        REQUIRE_MESSAGE(attached1.ok(), errorText(attached1.error()));
        std::unique_ptr<gui::EmbeddedView> view1 = attached1.take();

        Result<std::unique_ptr<gui::EmbeddedView>> attached2 = gui::EmbeddedView::attach(
            host2.handle(), spec2, [&state2](gui::AppServices& services) {
                return std::make_unique<EmbeddedProbeApp>(services, state2, 40, 120, 220);
            });
        REQUIRE_MESSAGE(attached2.ok(), errorText(attached2.error()));
        std::unique_ptr<gui::EmbeddedView> view2 = attached2.take();

        view1->setPixelScale(1.0f);
        view2->setPixelScale(2.0f);

        CHECK(view1->isAttached());
        CHECK(view2->isAttached());
        CHECK(state1.image_created);
        CHECK(state2.image_created);

        // 1. Prokladane snimky v obou instancich.
        for (int i = 0; i < 2; ++i) {
            CHECK(view1->renderFrame());
            CHECK(view2->renderFrame());
        }
        CHECK(state1.frames == 2);
        CHECK(state2.frames == 2);

        // Izolace motivu, ui_scale a pixelScale mezi instancemi.
        CHECK(state1.seen_theme == gui::ThemeId::TerracottaDark);
        CHECK(state1.seen_dark);
        CHECK(state1.seen_ui_scale == doctest::Approx(1.0f));
        CHECK(state1.seen_view_scale == doctest::Approx(1.0f));
        CHECK(view1->services().pixelScale() == doctest::Approx(1.0f));

        CHECK(state2.seen_theme == gui::ThemeId::NocturnoLight);
        CHECK_FALSE(state2.seen_dark);
        CHECK(state2.seen_ui_scale == doctest::Approx(1.5f));
        CHECK(state2.seen_view_scale == doctest::Approx(1.5f));
        CHECK(view2->services().pixelScale() == doctest::Approx(2.0f));

        // 2. lastBox("btn") a vstriknuty klik zasahne jen cilovou instanci.
        const std::optional<view::Box> box1 = view1->lastBox("btn");
        const std::optional<view::Box> box2 = view2->lastBox("btn");
        REQUIRE(box1.has_value());
        REQUIRE(box2.has_value());
        CHECK(box1->w > 0.f);
        CHECK(box1->h > 0.f);
        CHECK(box2->w > 0.f);
        CHECK(box2->h > 0.f);

        injectClick(*view1, box1->center(), view2.get());
        CHECK(state1.clicks == 1);
        CHECK(state2.clicks == 0);

        injectClick(*view2, box2->center(), view1.get());
        CHECK(state1.clicks == 1);
        CHECK(state2.clicks == 1);

        // Motivy ani meritka se navzajem neprepsaly ani po interakci.
        CHECK(state1.seen_theme == gui::ThemeId::TerracottaDark);
        CHECK(state1.seen_ui_scale == doctest::Approx(1.0f));
        CHECK(state2.seen_theme == gui::ThemeId::NocturnoLight);
        CHECK(state2.seen_ui_scale == doctest::Approx(1.5f));

        // 3. captureFrame() v obou instancich vraci platny RGBA8 obrazek fyzickych rozmeru.
        const render::PixelSize px1 = view1->framePixelSize();
        CHECK(px1.width == 480);
        CHECK(px1.height == 320);
        const Result<io::Image> shot1 = view1->captureFrame();
        REQUIRE_MESSAGE(shot1.ok(), errorText(shot1.error()));
        CHECK(shot1.value().format == io::PixelFormat::Rgba8);
        CHECK(shot1.value().width == px1.width);
        CHECK(shot1.value().height == px1.height);
        CHECK(shot1.value().pixels.size() >=
              static_cast<size_t>(shot1.value().stride) * static_cast<size_t>(shot1.value().height));
        CHECK(distinctColors(shot1.value()) > 3);

        const render::PixelSize px2 = view2->framePixelSize();
        CHECK(px2.width == 1040);
        CHECK(px2.height == 680);
        const Result<io::Image> shot2 = view2->captureFrame();
        REQUIRE_MESSAGE(shot2.ok(), errorText(shot2.error()));
        CHECK(shot2.value().format == io::PixelFormat::Rgba8);
        CHECK(shot2.value().width == px2.width);
        CHECK(shot2.value().height == px2.height);
        CHECK(shot2.value().pixels.size() >=
              static_cast<size_t>(shot2.value().stride) * static_cast<size_t>(shot2.value().height));
        CHECK(distinctColors(shot2.value()) > 3);

        // 4. Dynamicka zmena velikosti a pixelScale (prestavba atlasu pisem bez padu).
        view1->setSize(640, 400);
        view1->setPixelScale(2.0f);
        CHECK(view1->renderFrame());
        CHECK(view1->renderFrame());
        CHECK(view1->services().pixelScale() == doctest::Approx(2.0f));
        CHECK(view1->framePixelSize().width == 1280);
        CHECK(view1->framePixelSize().height == 800);
        const Result<io::Image> shot1_hidpi = view1->captureFrame();
        REQUIRE_MESSAGE(shot1_hidpi.ok(), errorText(shot1_hidpi.error()));
        CHECK(shot1_hidpi.value().width == 1280);
        CHECK(shot1_hidpi.value().height == 800);

        view1->setPixelScale(1.0f);
        CHECK(view1->renderFrame());
        CHECK(view1->renderFrame());
        CHECK(view1->services().pixelScale() == doctest::Approx(1.0f));
        CHECK(view1->framePixelSize().width == 640);
        CHECK(view1->framePixelSize().height == 400);
        const Result<io::Image> shot1_lodpi = view1->captureFrame();
        REQUIRE_MESSAGE(shot1_lodpi.ok(), errorText(shot1_lodpi.error()));
        CHECK(shot1_lodpi.value().width == 640);
        CHECK(shot1_lodpi.value().height == 400);

        // 5. detach() prvni instance bez uniku zdroju; druha instance zije dal bez use-after-free.
        const render::RendererStats stats1 = view1->detach();
        CHECK_FALSE(view1->isAttached());
        CHECK(state1.shutdown_called);
        CHECK(stats1.textures == 0);
        CHECK(stats1.targets == 0);
        CHECK_FALSE(view1->renderFrame());
        const render::RendererStats stats1_repeat = view1->detach();
        CHECK(stats1_repeat.textures == 0);
        CHECK(stats1_repeat.targets == 0);
        view1.reset();

        CHECK(view2->isAttached());
        CHECK(view2->renderFrame());
        CHECK(view2->renderFrame());
        const std::optional<view::Box> box2_after = view2->lastBox("btn");
        REQUIRE(box2_after.has_value());
        injectClick(*view2, box2_after->center());
        CHECK(state2.clicks == 2);
        CHECK(state2.seen_theme == gui::ThemeId::NocturnoLight);
        CHECK(state2.seen_ui_scale == doctest::Approx(1.5f));
        const Result<io::Image> shot2_after = view2->captureFrame();
        REQUIRE_MESSAGE(shot2_after.ok(), errorText(shot2_after.error()));
        CHECK(shot2_after.value().width == 1040);
        CHECK(shot2_after.value().height == 680);

        const render::RendererStats stats2 = view2->detach();
        CHECK_FALSE(view2->isAttached());
        CHECK(state2.shutdown_called);
        CHECK(stats2.textures == 0);
        CHECK(stats2.targets == 0);
        view2.reset();
    }
}

#endif

int main(int argc, char** argv) {
#if defined(__APPLE__) || defined(_WIN32)
    // Zkouska prostredi: je na tomto stroji dostupne graficke zarizeni pro EmbeddedView?
#  if defined(__APPLE__)
    @autoreleasepool
#  endif
    {
        TestNativeHost probe_host(320, 240);
        if (!probe_host.handle().valid()) {
            std::printf("PRESKOCENO: v tomto prostredi nelze vytvorit nativni rodicovsky pohled pro EmbeddedView.\n");
            return kSkipExitCode;
        }
        gui::EmbeddedViewSpec spec;
        spec.app_id = "ithaca-embedded-probe";
        spec.width = 320;
        spec.height = 240;
        spec.target_fps = 0.f;
        Result<std::unique_ptr<gui::EmbeddedView>> probe = gui::EmbeddedView::attach(
            probe_host.handle(), spec, [](gui::AppServices&) { return std::make_unique<NoopApp>(); });
        if (!probe.ok() && (probe.error().code == ErrorCode::Device || probe.error().code == ErrorCode::Unsupported)) {
            std::printf("PRESKOCENO: v tomto prostredi neni dostupne graficke zarizeni pro EmbeddedView (%s).\n",
                        errorText(probe.error()).c_str());
            return kSkipExitCode;
        }
        if (probe.ok()) {
            probe.value()->detach();
        }
    }
#endif
    doctest::Context context(argc, argv);
    return context.run();
}
