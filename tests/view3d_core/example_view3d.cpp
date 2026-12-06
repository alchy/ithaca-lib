// @component view3d_core-tests
// @purpose   Prekladany priklad ze stranky docs/api/view3d.md: kamera, stereo dvojice, vyber bodu a tah po ose bez okna.
// @depends   view3d_core
#include <doctest.h>

// --- priklad: zacatek ---
#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/picking.h>
#include <ithaca/view3d/stereo.h>

using namespace ithaca::view3d;

// Kotva brady: mys nad ni v obraze 800 x 600 bodu, tah jen po svisle ose.
static bool dragChin(float& new_height) {
    OrbitCamera camera;                       // na ose +Z pred osobou, 0.6 m od cile
    camera.yaw = 0.3f;                        // trochu z boku (smerem k leve strane osoby, +X)
    const CameraMatrices m = matrices(camera, 800.f / 600.f);

    // 1. Ktery bod je pod mysi? (souradnice obrazu 0..1, polomer v bodech)
    const Vec3 anchors[2] = {{0.f, -0.09f, 0.03f}, {0.f, 0.05f, 0.08f}};
    float x01 = 0.f;
    float y01 = 0.f;
    float depth = 0.f;
    if (!project(m, anchors[0], x01, y01, depth)) return false;
    const PointPick pick = pickNearestPoint(m, 800.f, 600.f, x01 + 0.002f, y01, anchors, 2, 8.f);
    if (pick.index != 0) return false;

    // 2. Tah o 30 bodu nahoru, bod smi jen po ose Y.
    DragRule rule;
    rule.kind = DragKind::Axis;
    rule.axis = {0.f, 1.f, 0.f};
    Vec3 moved;
    if (!solveDrag(rule, m, rayAt(m, x01, y01 - 30.f / 600.f), anchors[0], moved)) return false;
    new_height = moved.y;

    // 3. Stereo mockup: dvojice oci pro split-screen (body v 0.6 m maji nulovou paralaxu).
    StereoParams stereo;
    stereo.mode = StereoMode::SideBySide;
    EyeView eyes[2];
    const int count = stereoEyes(matrices(camera, eyeAspect(800.f / 600.f, stereo)), stereo, eyes);
    return count == 2 && eyes[0].viewport01.x == 0.f && eyes[1].viewport01.x == 0.5f;
}
// --- priklad: konec ---

TEST_CASE("priklad view3d: vyber kotvy, tah po ose a stereo dvojice") {
    float height = 0.f;
    REQUIRE(dragChin(height));
    CHECK(height > -0.09f);
}
