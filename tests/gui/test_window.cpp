// @component gui-tests
// @purpose   Test se skrytym oknem: ukazkova stranka se vykresli, snimek okna, klik pres vstriknuty vstup, zive okno pri zatizenem vlakne, textura z jineho vlakna, unik zdroju.
// @depends   gui, io
// @thread    gui
//
// Test ma vlastni main(): nejdriv zkusi otevrit skryte okno s OpenGL 3.3. Kdyz to v tomto
// prostredi nejde (stroj bez displeje), skonci kodem 77 a CTest ho oznaci jako preskoceny.
// Okno je po celou dobu SKRYTE a slozka konfigurace je docasna.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include "gui_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/io/image.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <thread>

using namespace ithaca;

namespace {

const int kSkipExitCode = 77;      // shodne se SKIP_RETURN_CODE v tests/gui/CMakeLists.txt

std::unique_ptr<gui::AppHost> openProbe(const gui_test::TempDir& dir, gui_test::ProbeLog& log) {
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(
        gui_test::testSpec(dir), [&log](gui::AppServices& services) { return std::make_unique<gui_test::ProbeApp>(services, log); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    return opened.take();
}

// Pixel snimku okna v logickem bode `pos` (snimek je v pixelech = body x meritko).
const uint8_t* pixelAt(const io::Image& image, view::Vec pos, float pixel_scale) {
    const int x = static_cast<int>(pos.x * pixel_scale);
    const int y = static_cast<int>(pos.y * pixel_scale);
    return &image.pixels[static_cast<size_t>(y) * static_cast<size_t>(image.stride) + static_cast<size_t>(x) * 4u];
}

// Kolik ruznych barev snimek obsahuje (vzorkovane po 7 pixelech).
size_t distinctColors(const io::Image& image) {
    std::set<uint32_t> colors;
    for (int y = 0; y < image.height; y += 7) {
        for (int x = 0; x < image.width; x += 7) {
            const uint8_t* p = &image.pixels[static_cast<size_t>(y) * static_cast<size_t>(image.stride) + static_cast<size_t>(x) * 4u];
            colors.insert(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16));
        }
    }
    return colors.size();
}

}  // namespace

TEST_CASE("okno: ukazkova stranka se vykresli a snimek okna ma ocekavane rozmery a obsah") {
    gui_test::TempDir dir;
    gui_test::FakeSampleHooks hooks;
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir), [&hooks](gui::AppServices&) { return std::make_unique<gui_test::SamplePageApp>(hooks); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    CHECK(host->captureFrame().error().code == ErrorCode::InvalidArgument);     // jeste se nekreslilo
    for (int i = 0; i < 3; ++i) CHECK(host->frame());

    const float scale = host->services().pixelScale();
    CHECK(scale >= 1.f);
    const render::PixelSize size = host->framePixelSize();
    CHECK(size.width == static_cast<int>(960.f * scale));
    CHECK(size.height == static_cast<int>(600.f * scale));
    CHECK(host->services().windowSize().x == 960.f);

    const Result<io::Image> shot = host->captureFrame();
    REQUIRE_MESSAGE(shot.ok(), errorText(shot.error()));
    CHECK(shot.value().width == size.width);
    CHECK(shot.value().height == size.height);
    CHECK(shot.value().format == io::PixelFormat::Rgba8);
    // Snimek neni prazdny: karty, text, graf a tlacitko daji desitky ruznych barev.
    const size_t colors = distinctColors(shot.value());
    MESSAGE("snimek ", size.width, "x", size.height, ", meritko ", scale, ", ruznych barev ", colors);
    CHECK(colors > 30);

    // Snimek jde ulozit jako PNG (do docasne slozky) pres sluzbu okna.
    const std::string path = (dir.path / "shot.png").string();
    host->services().requestScreenshot(path);
    host->frame();
    CHECK(std::filesystem::exists(path));
    CHECK(std::filesystem::file_size(path) > 1000u);

    CHECK(host->renderer().stats().targets == 1);      // cil pro snimky
    const render::RendererStats after = host->close();
    CHECK(after.textures == 0);
    CHECK(after.targets == 0);
}

TEST_CASE("okno: klik na tlacitko pres vstriknuty vstup zmeni stav") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);
    host->frame();
    host->frame();
    CHECK(log.clicks == 0);

    host->injectMouseMove(gui_test::kButtonBox.center());
    host->frame();
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    host->frame();
    CHECK(log.clicks == 1);

    // Zavreni okna: aplikace ho nejdriv odmitne, pak povoli.
    log.allow_close = false;
    host->injectCloseRequest();
    CHECK(host->frame());
    log.allow_close = true;
    host->injectCloseRequest();
    CHECK_FALSE(host->frame());
    CHECK(log.close_questions == 2);
}

TEST_CASE("okno: textura odevzdana z jineho vlakna se projevi do nekolika snimku") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);
    for (int i = 0; i < 2; ++i) host->frame();
    const float scale = host->services().pixelScale();

    // Na zacatku je obrazek cerveny.
    Result<io::Image> before = host->captureFrame();
    REQUIRE(before.ok());
    const uint8_t* red = pixelAt(before.value(), gui_test::kImageBox.center(), scale);
    CHECK(red[0] > 200);
    CHECK(red[1] < 60);

    // Pracovni vlakno odevzda zeleny obrazek (jineho rozmeru) - samo nic nenahrava.
    const uint64_t version_before = log.images->version(log.image);
    gui::Images* images = log.images;
    const view::ImageId image = log.image;
    std::thread worker([images, image] {
        images->postUpdate(image, std::make_shared<io::Image>(gui_test::solidImage(64, 64, 0, 255, 0)));
    });
    worker.join();
    CHECK(log.images->version(log.image) == version_before);       // dokud nebezi snimek, nic se nezmenilo

    int frames_needed = 0;
    while (log.images->version(log.image) == version_before && frames_needed < 5) {
        host->frame();
        ++frames_needed;
    }
    MESSAGE("aktualizace textury se projevila po ", frames_needed, " snimku");
    CHECK(frames_needed <= 2);
    Result<io::Image> after = host->captureFrame();
    REQUIRE(after.ok());
    const uint8_t* green = pixelAt(after.value(), gui_test::kImageBox.center(), scale);
    CHECK(green[0] < 60);
    CHECK(green[1] > 200);
    CHECK(log.images->size(log.image).x == 64.f);

    // Cast obrazku z jineho vlakna: modry levy horni roh.
    std::thread region_worker([images, image] {
        images->postRegion(image, {0, 0, 32, 32}, std::make_shared<io::Image>(gui_test::solidImage(32, 32, 0, 0, 255)));
    });
    region_worker.join();
    host->frame();
    host->frame();
    Result<io::Image> region_shot = host->captureFrame();
    REQUIRE(region_shot.ok());
    const uint8_t* blue = pixelAt(region_shot.value(), gui_test::kImageBox.at(0.25f, 0.25f), scale);
    const uint8_t* still_green = pixelAt(region_shot.value(), gui_test::kImageBox.at(0.75f, 0.75f), scale);
    CHECK(blue[2] > 200);
    CHECK(blue[1] < 60);
    CHECK(still_green[1] > 200);

    const render::RendererStats stats = host->close();
    CHECK(stats.textures == 0);                        // obrazek aplikace je uvolneny
    CHECK(stats.targets == 0);
}

TEST_CASE("okno: zustava zive, kdyz jine vlakno pocita (mereni casu snimku)") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);
    for (int i = 0; i < 5; ++i) host->frame();        // zahrati (atlas pisem, prvni kresleni)

    // Klidovy stav.
    float idle_max_ms = 0.f;
    double idle_sum_ms = 0.0;
    const int idle_frames = 60;
    for (int i = 0; i < idle_frames; ++i) {
        host->frame();
        idle_max_ms = std::max(idle_max_ms, host->lastFrame().cpu_ms);
        idle_sum_ms += host->lastFrame().cpu_ms;
    }

    // "Uloha": vlakno 300 ms pocita naplno a prubezne odevzdava obrazky. Smycka okna na nej neceka.
    std::atomic<bool> done{false};
    gui::Images* images = log.images;
    const view::ImageId image = log.image;
    std::thread worker([&done, images, image] {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(300);
        uint8_t shade = 0;
        volatile double sink = 0.0;
        while (std::chrono::steady_clock::now() < end) {
            for (int i = 0; i < 200000; ++i) sink = sink + static_cast<double>(i) * 0.5;
            images->postUpdate(image, std::make_shared<io::Image>(gui_test::solidImage(64, 64, shade, shade, 255)));
            ++shade;
        }
        done.store(true);
    });
    float busy_max_ms = 0.f;
    double busy_sum_ms = 0.0;
    int busy_frames = 0;
    const int clicks_before = log.clicks;
    while (!done.load()) {
        // Okno behem prace reaguje i na vstup: kazdych par snimku jeden klik na tlacitko.
        const int phase = busy_frames % 4;
        if (phase == 0) host->injectMouseMove(gui_test::kButtonBox.center());
        if (phase == 1) host->injectMouseButton(view::MouseLeft, true);
        if (phase == 2) host->injectMouseButton(view::MouseLeft, false);
        host->frame();
        busy_max_ms = std::max(busy_max_ms, host->lastFrame().cpu_ms);
        busy_sum_ms += host->lastFrame().cpu_ms;
        ++busy_frames;
    }
    worker.join();
    MESSAGE("cas snimku v klidu: prumer ", idle_sum_ms / idle_frames, " ms, max ", idle_max_ms, " ms; pri praci jineho vlakna: ",
            busy_frames, " snimku, prumer ", busy_sum_ms / std::max(1, busy_frames), " ms, max ", busy_max_ms, " ms");
    CHECK(busy_frames >= 10);                          // za 300 ms prace se okno mnohokrat prekreslilo
    CHECK(busy_max_ms < 250.f);                        // zadny snimek necekal na vypocet (velkorysa mez)
    CHECK(log.clicks > clicks_before);                 // vstup behem prace dosel
}

namespace {

// Aplikace pro kontrolu pixelu: obrazek s pruhlednosti a vyrezem, dlazdena textura, zrno, skvrny,
// kontrolka, orez platna a vypis logu. Vse na pevnych mistech.
constexpr view::Box kAlphaBox{20.f, 20.f, 60.f, 60.f};
constexpr view::Box kCropBox{100.f, 20.f, 60.f, 60.f};
constexpr view::Box kTileBox{180.f, 20.f, 80.f, 80.f};
constexpr view::Box kGrainBox{280.f, 20.f, 100.f, 60.f};
constexpr view::Box kPaperBox{400.f, 20.f, 120.f, 80.f};
constexpr view::Box kLampBox{540.f, 20.f, 120.f, 24.f};
constexpr view::Box kClipArea{20.f, 140.f, 50.f, 50.f};
constexpr view::Box kAfterButton{120.f, 150.f, 90.f, 30.f};
constexpr view::Box kLogBox{240.f, 140.f, 260.f, 100.f};

class PixelApp final : public view::IApp {
public:
    explicit PixelApp(gui::AppServices& services) {
        red_ = services.images().create(gui_test::solidImage(8, 8, 255, 0, 0)).value();
        // Dva pixely vedle sebe: levy cerveny, pravy zeleny.
        io::Image halves = gui_test::solidImage(2, 1, 255, 0, 0);
        halves.pixels[4] = 0;
        halves.pixels[5] = 255;
        halves_ = services.images().create(halves).value();
        for (int i = 0; i < 200; ++i) log_.push_back("log line " + std::to_string(i));
    }
    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        Canvas& back = ui.canvas("back", ui.area());
        const Paint black = Paint::data(rgba8(0, 0, 0));
        back.rect(kAlphaBox, black, 0.f);
        back.rect(kGrainBox, black, 0.f);
        back.rect(kPaperBox, black, 0.f);

        // Obrazek s polovicni pruhlednosti pres cernou plochu a vyrez prave poloviny zdroje.
        ImageStyle half;
        half.fit = ImageFit::Stretch;
        half.alpha = 0.5f;
        ui.imageStyled(red_, kAlphaBox, half);
        ImageStyle crop;
        crop.fit = ImageFit::Stretch;
        crop.src_uv = {0.75f, 0.f, 0.25f, 1.f};
        ui.imageStyled(halves_, kCropBox, crop);

        Canvas& effects = ui.canvas("effects", ui.area());
        effects.imageTiled(halves_, kTileBox, 20.f);
        effects.grain(kGrainBox, 0.f, 1.f);
        effects.paper(kPaperBox, 1.f, 0.3f);

        ui.place(kLampBox);
        ui.lamp("ON", 1.f, Paint::data(rgba8(0, 255, 0)));

        // Platno orezava na svou plochu: velky modry obdelnik je videt jen v kClipArea, a tlacitko
        // nakreslene POTOM mimo plochu platna orez nesmi zasahnout.
        Canvas& clipped = ui.canvas("clipped", kClipArea);
        clipped.rect({0.f, 100.f, 400.f, 200.f}, Paint::data(rgba8(0, 0, 255)), 0.f);
        ButtonStyle style;
        style.ink = Ink::Coral;
        ui.place(kAfterButton);
        ui.button("after", "After", style);

        std::vector<LogLine> lines;
        for (size_t i = 0; i < log_.size(); ++i) lines.push_back({i + 1 == log_.size() ? Ink::Error : Ink::TextDim, log_[i].c_str()});
        ui.logView("log", lines.data(), static_cast<int>(lines.size()), kLogBox);
    }

private:
    view::ImageId red_;
    view::ImageId halves_;
    std::vector<std::string> log_;
};

// Kolik ruznych hodnot cerveneho kanalu je v obdelniku (vzorkovano po 3 bodech).
size_t redLevels(const io::Image& image, view::Box box, float scale) {
    std::set<uint8_t> levels;
    for (float y = box.y + 2.f; y < box.bottom() - 2.f; y += 3.f) {
        for (float x = box.x + 2.f; x < box.right() - 2.f; x += 3.f) levels.insert(pixelAt(image, {x, y}, scale)[0]);
    }
    return levels.size();
}

}  // namespace

TEST_CASE("okno: obrazek s alfou a vyrezem, dlazdeni, zrno, skvrny, kontrolka, orez platna, konec logu (pixely)") {
    gui_test::TempDir dir;
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir), [](gui::AppServices& services) { return std::make_unique<PixelApp>(services); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    for (int i = 0; i < 4; ++i) host->frame();
    const float scale = host->services().pixelScale();
    const Result<io::Image> shot = host->captureFrame();
    REQUIRE(shot.ok());
    const io::Image& image = shot.value();

    // Ui::imageStyled: polovicni pruhlednost cervene pres cernou = asi 127; vyrez = zelena polovina.
    const uint8_t* half = pixelAt(image, kAlphaBox.center(), scale);
    CHECK(half[0] > 110);
    CHECK(half[0] < 145);
    CHECK(half[1] < 20);
    const uint8_t* crop = pixelAt(image, kCropBox.center(), scale);
    CHECK(crop[1] > 200);
    CHECK(crop[0] < 60);

    // Canvas::imageTiled: dlazdice 20 bodu se opakuje - leva cast kazde dlazdice cervena, prava zelena.
    for (int tile = 0; tile < 4; ++tile) {
        const float x = kTileBox.x + 20.f * static_cast<float>(tile);
        const uint8_t* left = pixelAt(image, {x + 3.f, kTileBox.y + 30.f}, scale);
        const uint8_t* right = pixelAt(image, {x + 17.f, kTileBox.y + 30.f}, scale);
        CHECK(left[0] > 200);
        CHECK(left[1] < 60);
        CHECK(right[1] > 200);
        CHECK(right[0] < 60);
    }

    // Canvas::grain a paper: pres cernou plochu vznikne nerovnomerna kresba (mnoho urovni jasu).
    CHECK(redLevels(image, kGrainBox, scale) > 8);
    CHECK(redLevels(image, kPaperBox, scale) > 8);

    // Ui::lamp: rozsvicena kontrolka v barve z dat.
    const uint8_t* lamp = pixelAt(image, {kLampBox.x + 6.5f, kLampBox.cy()}, scale);
    CHECK(lamp[1] > 200);
    CHECK(lamp[0] < 80);

    // Orez platna: modra jen uvnitr plochy platna; tlacitko kreslene potom je cele videt.
    const uint8_t* inside = pixelAt(image, kClipArea.center(), scale);
    CHECK(inside[2] > 200);
    CHECK(inside[0] < 40);
    const uint8_t* outside = pixelAt(image, {kClipArea.right() + 12.f, kClipArea.cy()}, scale);
    CHECK_FALSE((outside[2] > 200 && outside[0] < 40));
    const uint8_t* button = pixelAt(image, {kAfterButton.x + 6.f, kAfterButton.cy()}, scale);
    const uint8_t* beside = pixelAt(image, {kAfterButton.right() + 20.f, kAfterButton.cy()}, scale);
    CHECK(static_cast<int>(button[0]) - static_cast<int>(beside[0]) > 25);     // koralova plocha tlacitka proti platnu

    // Ui::logView se drzi konce: posledni radek (barva chyby) je videt u spodni hrany.
    int coral = 0;
    for (float y = kLogBox.bottom() - 26.f; y < kLogBox.bottom() - 4.f; y += 1.f) {
        for (float x = kLogBox.x + 8.f; x < kLogBox.x + 110.f; x += 1.f) {
            const uint8_t* p = pixelAt(image, {x, y}, scale);
            if (p[0] > 170 && p[1] < 170 && p[2] < 160 && p[0] - p[2] > 50) ++coral;
        }
    }
    CHECK(coral > 20);

    const render::RendererStats stats = host->close();
    CHECK(stats.textures == 0);                        // vcetne textur stetce (zrno, skvrny)
    CHECK(stats.targets == 0);
}

TEST_CASE("okno: poloha a velikost se ulozi do slozky konfigurace a pri dalsim startu se pouzije") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    const gui::AppFactory make = [&log](gui::AppServices& services) { return std::make_unique<gui_test::ProbeApp>(services, log); };
    gui::AppSpec spec = gui_test::testSpec(dir);
    spec.remember_window = true;                       // slozka konfigurace je docasna (spec.config_dir)
    const std::filesystem::path state_file = dir.path / "ithaca-lib-gui-test.window.json";
    {
        Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(spec, make);
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        std::unique_ptr<gui::AppHost> host = opened.take();
        host->frame();
        CHECK(host->services().windowSize().x == 960.f);
        CHECK_FALSE(std::filesystem::exists(state_file));      // uklada se az pri zavreni
        host->close();
    }
    REQUIRE(std::filesystem::exists(state_file));              // jmeno souboru zacina identifikatorem aplikace
    {
        // Jina vychozi velikost v popisu: ulozena velikost ma prednost.
        spec.width = 1100;
        spec.height = 700;
        Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(spec, make);
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        std::unique_ptr<gui::AppHost> host = opened.take();
        host->frame();
        CHECK(host->services().windowSize().x == 960.f);
        CHECK(host->services().windowSize().y == 600.f);
    }
    {
        // Bez remember_window se ulozena velikost nepouzije.
        spec.remember_window = false;
        Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(spec, make);
        REQUIRE(opened.ok());
        std::unique_ptr<gui::AppHost> host = opened.take();
        host->frame();
        CHECK(host->services().windowSize().x == 1100.f);
    }
}

TEST_CASE("okno: nativni ochrana proti snimani obrazovky jde zapnout i vypnout a blokuje captureFrame") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);
    host->frame();

    CHECK_FALSE(host->services().isScreenCaptureProtected());
#if defined(__APPLE__) || defined(_WIN32)
    CHECK(host->services().setScreenCaptureProtected(true));
    CHECK(host->services().isScreenCaptureProtected());
    host->frame();
    // Pri aktivni ochrane okna proti snimani musi i offscreen captureFrame() odmitnout cteni.
    CHECK(host->captureFrame().error().code == ErrorCode::Unsupported);
    CHECK(host->services().setScreenCaptureProtected(false));
    CHECK_FALSE(host->services().isScreenCaptureProtected());
    CHECK(host->captureFrame().ok());
#else
    CHECK_FALSE(host->services().setScreenCaptureProtected(true));
    CHECK_FALSE(host->services().isScreenCaptureProtected());
#endif
    host->close();
}

TEST_CASE("okno: H-11 runApp s realnym oknem ignoruje ITHACA_SCREENSHOT bez allow_test_capture_hooks") {
    gui_test::TempDir dir;
    const std::filesystem::path forbidden_png = dir.path / "window_forbidden.png";
    const std::filesystem::path allowed_png = dir.path / "window_allowed.png";

    class TwoFrameApp final : public view::IApp {
    public:
        explicit TwoFrameApp(gui::AppServices& s) : services_(s) {}
        void draw(view::Ui&) override {
            if (++frames_ >= 2) services_.requestQuit();
        }
    private:
        gui::AppServices& services_;
        int               frames_ = 0;
    };

#if defined(_WIN32)
    _putenv_s("ITHACA_SCREENSHOT", forbidden_png.string().c_str());
    _putenv_s("ITHACA_SCREENSHOT_FRAME", "1");
#else
    ::setenv("ITHACA_SCREENSHOT", forbidden_png.string().c_str(), 1);
    ::setenv("ITHACA_SCREENSHOT_FRAME", "1", 1);
#endif
    gui::AppSpec prod_spec = gui_test::testSpec(dir, false);
    CHECK_FALSE(prod_spec.allow_test_capture_hooks);
    std::string arg0 = "ithaca-window-h11";
    char* prod_argv[] = {arg0.data(), nullptr};
    const int rc_prod = gui::runApp(
        prod_spec,
        [](gui::AppServices& s) { return std::make_unique<TwoFrameApp>(s); },
        1, prod_argv);
#if defined(_WIN32)
    _putenv_s("ITHACA_SCREENSHOT", "");
    _putenv_s("ITHACA_SCREENSHOT_FRAME", "");
#else
    ::unsetenv("ITHACA_SCREENSHOT");
    ::unsetenv("ITHACA_SCREENSHOT_FRAME");
#endif
    CHECK(rc_prod == 0);
    CHECK_FALSE(std::filesystem::exists(forbidden_png));

    // Kdyz test explicitne povoli allow_test_capture_hooks = true, --screenshot funguje.
    gui::AppSpec test_spec = gui_test::testSpec(dir, false);
    test_spec.allow_test_capture_hooks = true;
    std::string flag_frames = "--frames";
    std::string val_frames = "2";
    std::string flag_shot = "--screenshot";
    std::string val_shot = allowed_png.string();
    char* test_argv[] = {arg0.data(), flag_frames.data(), val_frames.data(), flag_shot.data(), val_shot.data(), nullptr};
    gui_test::FakeSampleHooks hooks;
    const int rc_test = gui::runApp(
        test_spec,
        [&hooks](gui::AppServices&) { return std::make_unique<gui_test::SamplePageApp>(hooks); },
        5, test_argv);
    CHECK(rc_test == 0);
    CHECK(std::filesystem::exists(allowed_png));
}

int main(int argc, char** argv) {
    // Zkouska prostredi: jde otevrit skryte okno s OpenGL 3.3?
    {
        gui_test::TempDir dir;
        gui_test::ProbeLog log;
        Result<std::unique_ptr<gui::AppHost>> probe = gui::AppHost::open(
            gui_test::testSpec(dir), [&log](gui::AppServices& services) { return std::make_unique<gui_test::ProbeApp>(services, log); });
        if (!probe.ok() && probe.error().code == ErrorCode::Unsupported) {
            std::printf("PRESKOCENO: v tomto prostredi nejde otevrit okno (%s).\n", errorText(probe.error()).c_str());
            std::printf("Test s oknem potrebuje displej; na stroji s displejem musi projit.\n");
            return kSkipExitCode;
        }
    }
    doctest::Context context(argc, argv);
    return context.run();
}
