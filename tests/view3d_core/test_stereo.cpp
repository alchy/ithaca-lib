// @component view3d_core-tests
// @purpose   Test stereo dvojice: body v rovine konvergence maji nulovou disparitu, body mimo ni maji paralaxu se spravnym znamenkem, prohozeni oci, pomer stran poloviny.
// @depends   view3d_core
#include <doctest.h>

#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/stereo.h>

#include <cmath>

using namespace ithaca::view3d;

namespace {

// Poloha bodu v obraze oka (0..1 v ramci jeho poloviny).
void projectEye(const EyeView& eye, Vec3 p, float& x, float& y) {
    float depth = 0.f;
    REQUIRE(project(eye.camera, p, x, y, depth));
}

}  // namespace

TEST_CASE("stereo: mono vrati jedno oko pres cely obraz") {
    const CameraMatrices center = matrices(OrbitCamera{}, 1.5f);
    StereoParams params;
    EyeView eyes[2];
    CHECK(stereoEyes(center, params, eyes) == 1);
    CHECK(eyes[0].eye == 0);
    CHECK(eyes[0].viewport01.w == 1.f);
    CHECK(eyeAspect(2.f, params) == 2.f);
}

TEST_CASE("stereo rovnobezne osy: cela rovina konvergence ma nulovou disparitu, bliz zaporna, dal kladna") {
    OrbitCamera camera;
    camera.distance = 0.6f;
    StereoParams params;
    params.mode = StereoMode::SideBySide;
    params.convergence_distance = 0.6f;          // rovina konvergence prochazi cilem
    const CameraMatrices center = matrices(camera, eyeAspect(2.f, params));
    EyeView eyes[2];
    REQUIRE(stereoEyes(center, params, eyes) == 2);
    CHECK(eyes[0].eye == -1);
    CHECK(eyes[1].eye == 1);
    CHECK(eyes[0].viewport01.x == 0.f);
    CHECK(eyes[1].viewport01.x == 0.5f);
    CHECK(eyes[0].camera.eye.x == doctest::Approx(-0.032f));
    CHECK(eyes[1].camera.eye.x == doctest::Approx(0.032f));

    // Body v rovine z = 0 (vzdalenost 0.6 m od kamery), i mimo osu: stejna poloha v obou ocich.
    for (const Vec3 p : {Vec3{0.f, 0.f, 0.f}, Vec3{0.08f, -0.05f, 0.f}, Vec3{-0.1f, 0.07f, 0.f}}) {
        float xl = 0.f, yl = 0.f, xr = 0.f, yr = 0.f;
        projectEye(eyes[0], p, xl, yl);
        projectEye(eyes[1], p, xr, yr);
        CHECK(xl == doctest::Approx(xr).epsilon(1e-4));
        CHECK(yl == doctest::Approx(yr).epsilon(1e-4));
    }
    // Bod blize kamere (z = +0.2): leve oko ho vidi vic vpravo (zkrizena paralaxa, "pred obrazovkou").
    float xl = 0.f, yl = 0.f, xr = 0.f, yr = 0.f;
    projectEye(eyes[0], {0.f, 0.03f, 0.2f}, xl, yl);
    projectEye(eyes[1], {0.f, 0.03f, 0.2f}, xr, yr);
    CHECK(xl > xr + 0.01f);
    CHECK(yl == doctest::Approx(yr).epsilon(1e-4));     // zadna svisla paralaxa
    // Bod dal (z = -0.3): opacne znamenko.
    projectEye(eyes[0], {0.f, 0.f, -0.3f}, xl, yl);
    projectEye(eyes[1], {0.f, 0.f, -0.3f}, xr, yr);
    CHECK(xl < xr - 0.005f);
}

TEST_CASE("stereo sbihave osy: bod konvergence na ose ma nulovou disparitu") {
    OrbitCamera camera;
    camera.yaw = 0.3f;
    StereoParams params;
    params.mode = StereoMode::SideBySide;
    params.convergence = Convergence::ToeIn;
    params.convergence_distance = 0.6f;
    const CameraMatrices center = matrices(camera, eyeAspect(1.6f, params));
    EyeView eyes[2];
    REQUIRE(stereoEyes(center, params, eyes) == 2);
    float xl = 0.f, yl = 0.f, xr = 0.f, yr = 0.f;
    projectEye(eyes[0], camera.target, xl, yl);
    projectEye(eyes[1], camera.target, xr, yr);
    CHECK(xl == doctest::Approx(0.5f).epsilon(1e-4));
    CHECK(xr == doctest::Approx(0.5f).epsilon(1e-4));
    CHECK(yl == doctest::Approx(yr).epsilon(1e-4));
    // Bod blize kamere ma zkrizenou paralaxu i tady.
    const Vec3 toward_camera = camera.target + normalize(camera.eye() - camera.target) * 0.2f;
    projectEye(eyes[0], toward_camera, xl, yl);
    projectEye(eyes[1], toward_camera, xr, yr);
    CHECK(xl > xr + 0.01f);
}

TEST_CASE("stereo: prohozeni oci, pomer stran poloviny a ortografie") {
    StereoParams params;
    params.mode = StereoMode::SideBySide;
    params.swap_eyes = true;
    EyeView eyes[2];
    REQUIRE(stereoEyes(matrices(OrbitCamera{}, 1.f), params, eyes) == 2);
    CHECK(eyes[0].eye == -1);
    CHECK(eyes[0].viewport01.x == 0.5f);               // leve oko kresleno vpravo
    CHECK(eyes[1].viewport01.x == 0.f);

    CHECK(eyeAspect(2.f, params) == 1.f);              // Native: polovina obrazu 2:1 ma pomer 1:1
    params.half_aspect = HalfAspect::Squeezed;
    CHECK(eyeAspect(2.f, params) == 2.f);              // Squeezed: oko ma pomer celeho obrazu

    // Ortografie: posun obrazu by paralaxu nevytvoril, pouzije se natoceni - bod mimo rovinu
    // konvergence ma ruznou polohu v ocich, bod v ni stejnou.
    OrbitCamera ortho;
    ortho.projection = Projection::Orthographic;
    params.swap_eyes = false;
    REQUIRE(stereoEyes(matrices(ortho, 1.f), params, eyes) == 2);
    float xl = 0.f, yl = 0.f, xr = 0.f, yr = 0.f;
    projectEye(eyes[0], {0.f, 0.f, 0.f}, xl, yl);
    projectEye(eyes[1], {0.f, 0.f, 0.f}, xr, yr);
    CHECK(xl == doctest::Approx(xr).epsilon(1e-4));
    projectEye(eyes[0], {0.f, 0.f, 0.2f}, xl, yl);
    projectEye(eyes[1], {0.f, 0.f, 0.2f}, xr, yr);
    CHECK(std::fabs(xl - xr) > 0.005f);
}
