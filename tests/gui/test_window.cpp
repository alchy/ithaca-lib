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
