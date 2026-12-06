// @component view3d-tests
// @purpose   Test kresleni viewportu se skrytym oknem: render do obrazku (orientace, jedno oko), split-screen kresli dve poloviny s paralaxou a prohozenim oci, obraz v okne neni prevraceny, unik zdroju.
// @depends   gui, io, view3d_core
// @thread    gui
//
// Test ma vlastni main(): kdyz v tomto prostredi nejde otevrit skryte okno s OpenGL 3.3, skonci
// kodem 77 a CTest ho oznaci jako preskoceny. Okno je po celou dobu SKRYTE.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include "view3d_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/io/image.h>
#include <ithaca/view3d/stereo.h>

#include <cstdio>
#include <memory>

using namespace ithaca;

namespace {

const int kSkipExitCode = 77;

// Teziste cervenych pixelu v obdelniku obrazku (x, y v pixelech); count = 0, kdyz tam nic neni.
struct Centroid {
    float x = 0.f;
    float y = 0.f;
    int   count = 0;
};

Centroid redCentroid(const io::Image& image, int x0, int y0, int x1, int y1) {
    Centroid out;
    double sx = 0.0;
    double sy = 0.0;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const uint8_t* p = &image.pixels[static_cast<size_t>(y) * static_cast<size_t>(image.stride) + static_cast<size_t>(x) * 4u];
            if (p[0] > 200 && p[1] < 60 && p[2] < 60) {
                sx += x;
                sy += y;
                ++out.count;
            }
        }
    }
    if (out.count > 0) {
        out.x = static_cast<float>(sx / out.count);
        out.y = static_cast<float>(sy / out.count);
    }
    return out;
}

// Prazdna aplikace pro zkousku prostredi.
class EmptyApp final : public view::IApp {
public:
    void draw(view::Ui&) override {}
};

}  // namespace

TEST_CASE("viewport: render do obrazku - jedno oko a split-screen se dvema polovinami") {
    view3d_test::TempDir dir;
    view3d_test::Log log;
    // Maly ctverec NAD stredem (y = +0.06) a BLIZ kamere (z = +0.15) nez rovina konvergence:
    // svisla poloha hlida orientaci obrazku, vodorovna paralaxu.
    view3d_test::Quad quad(0.03f, 0.06f, 0.15f);
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(view3d_test::testSpec(dir, false), [&](gui::AppServices& services) {
        return std::make_unique<view3d_test::App>(services, log, quad, std::vector<view3d::PointMarker>{});
    });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    host->frame();
    REQUIRE(log.viewport != nullptr);

    // Jedno oko: ctverec vodorovne uprostred, v horni polovine obrazku.
    Result<io::Image> mono = log.viewport->renderToImage(200, 100, log.camera);
    REQUIRE_MESSAGE(mono.ok(), errorText(mono.error()));
    CHECK(mono.value().width == 200);
    const Centroid center = redCentroid(mono.value(), 0, 0, 200, 100);
    REQUIRE(center.count > 20);
    CHECK(center.x == doctest::Approx(100.f).epsilon(0.03));
    CHECK(center.y < 45.f);

    // Split-screen: v obou polovinach je ctverec; ve vlastni polovine je v levem oku dal vpravo
    // nez v pravem (bod pred rovinou konvergence = zkrizena paralaxa). Kopie obrazu by to nesplnila.
    view3d::StereoParams params;
    params.mode = view3d::StereoMode::SideBySide;
    params.eye_separation = 0.064f;
    params.convergence_distance = 0.6f;
    log.viewport->setStereo(params);
    Result<io::Image> stereo = log.viewport->renderToImage(200, 100, log.camera);
    REQUIRE(stereo.ok());
    const Centroid left = redCentroid(stereo.value(), 0, 0, 100, 100);
    const Centroid right = redCentroid(stereo.value(), 100, 0, 200, 100);
    REQUIRE(left.count > 5);
    REQUIRE(right.count > 5);
    CHECK(left.x - (right.x - 100.f) > 2.f);
    CHECK(left.y == doctest::Approx(right.y).epsilon(0.02));   // zadna svisla paralaxa
    CHECK(left.y < 45.f);

    // Prohozeni oci: poloviny si vymeni obsah.
    params.swap_eyes = true;
    log.viewport->setStereo(params);
    Result<io::Image> swapped = log.viewport->renderToImage(200, 100, log.camera);
    REQUIRE(swapped.ok());
    const Centroid swapped_left = redCentroid(swapped.value(), 0, 0, 100, 100);
    const Centroid swapped_right = redCentroid(swapped.value(), 100, 0, 200, 100);
    CHECK(swapped_left.x == doctest::Approx(right.x - 100.f).epsilon(0.02));
    CHECK(swapped_right.x - 100.f == doctest::Approx(left.x).epsilon(0.02));

    // Obraz v okne (pres view::Ui): ctverec je i tam v horni polovine boxu - textura cile se
    // zobrazuje spravne otocena. Box viewportu je 400 x 300 bodu vlevo nahore.
    params.mode = view3d::StereoMode::Mono;
    log.viewport->setStereo(params);
    host->frame();
    host->frame();
    const Result<io::Image> shot = host->captureFrame();
    REQUIRE_MESSAGE(shot.ok(), errorText(shot.error()));
    const float scale = host->services().pixelScale();
    const int box_w = static_cast<int>(400.f * scale);
    const int box_h = static_cast<int>(300.f * scale);
    const Centroid window = redCentroid(shot.value(), 0, 0, box_w, box_h);
    REQUIRE(window.count > 20);
    CHECK(window.y < 0.45f * static_cast<float>(box_h));
    CHECK(window.x == doctest::Approx(0.5f * static_cast<float>(box_w)).epsilon(0.03));

    // Split-screen v okne: cervena v obou polovinach boxu.
    params.mode = view3d::StereoMode::SideBySide;
    params.swap_eyes = false;
    log.viewport->setStereo(params);
    host->frame();
    host->frame();
    const Result<io::Image> stereo_shot = host->captureFrame();
    REQUIRE(stereo_shot.ok());
    CHECK(redCentroid(stereo_shot.value(), 0, 0, box_w / 2, box_h).count > 5);
    CHECK(redCentroid(stereo_shot.value(), box_w / 2, 0, box_w, box_h).count > 5);

    CHECK(log.viewport->renderToImage(0, 10, log.camera).error().code == ErrorCode::InvalidArgument);

    // Unik zdroju: po zavreni nic nezustalo (sit, cil viewportu, obrazek cile).
    const render::RendererStats stats = host->close();
    CHECK(stats.meshes == 0);
    CHECK(stats.targets == 0);
    CHECK(stats.textures == 0);
}

int main(int argc, char** argv) {
    {
        view3d_test::TempDir dir;
        Result<std::unique_ptr<gui::AppHost>> probe =
            gui::AppHost::open(view3d_test::testSpec(dir, false), [](gui::AppServices&) { return std::make_unique<EmptyApp>(); });
        if (!probe.ok() && probe.error().code == ErrorCode::Unsupported) {
            std::printf("PRESKOCENO: v tomto prostredi nejde otevrit okno s OpenGL 3.3 (%s).\n", errorText(probe.error()).c_str());
            return kSkipExitCode;
        }
    }
    doctest::Context context(argc, argv);
    return context.run();
}
