// @component view3d_core-tests
// @purpose   Test vyberu a tahu: nejblizsi bod k mysi, paprsek proti trojuhelniku a siti, omezeni tahu v rovine obrazu, po ose, v rovine a po povrchu site.
// @depends   view3d_core
#include <doctest.h>

#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/picking.h>

#include <cmath>

using namespace ithaca::view3d;

namespace {

bool nearVec(Vec3 a, Vec3 b, float eps = 1e-4f) { return length(a - b) < eps; }

// Ctverec 0.2 x 0.2 m v rovine z = 0 kolem pocatku (dva trojuhelniky).
const float kQuad[12] = {-0.1f, -0.1f, 0.f, 0.1f, -0.1f, 0.f, 0.1f, 0.1f, 0.f, -0.1f, 0.1f, 0.f};
const uint32_t kQuadTriangles[6] = {0, 1, 2, 0, 2, 3};

}  // namespace

TEST_CASE("vyber: nejblizsi bod v polomeru, pri shode v obraze vyhraje bliz kamere") {
    const CameraMatrices m = matrices(OrbitCamera{}, 1.f);
    const Vec3 points[3] = {{0.f, 0.f, 0.f}, {0.05f, 0.f, 0.f}, {0.f, 0.f, 0.1f}};
    // Mys presne ve stredu: bod 0 i bod 2 lezi na ose - vyhraje bod 2 (blize kamere).
    PointPick pick = pickNearestPoint(m, 400.f, 400.f, 0.5f, 0.5f, points, 3, 10.f);
    CHECK(pick.index == 2);
    CHECK(pick.distance_px == doctest::Approx(0.f));
    // Mys nad bodem 1.
    float x = 0.f;
    float y = 0.f;
    float depth = 0.f;
    REQUIRE(project(m, points[1], x, y, depth));
    pick = pickNearestPoint(m, 400.f, 400.f, x + 3.f / 400.f, y, points, 3, 10.f);
    CHECK(pick.index == 1);
    CHECK(pick.distance_px == doctest::Approx(3.f).epsilon(0.01));
    // Mimo polomer.
    CHECK(pickNearestPoint(m, 400.f, 400.f, 0.9f, 0.9f, points, 3, 10.f).index == -1);
    CHECK(pickNearestPoint(m, 400.f, 400.f, 0.5f, 0.5f, static_cast<const Vec3*>(nullptr), 0, 10.f).index == -1);
}

TEST_CASE("paprsek: trojuhelnik a sit - nejblizsi zasah s barycentrickymi souradnicemi") {
    Ray ray;
    ray.origin = {0.05f, -0.05f, 1.f};
    ray.direction = {0.f, 0.f, -1.f};
    float t = 0.f;
    float u = 0.f;
    float v = 0.f;
    CHECK(rayTriangle(ray, {-0.1f, -0.1f, 0.f}, {0.1f, -0.1f, 0.f}, {0.1f, 0.1f, 0.f}, t, u, v));
    CHECK(t == doctest::Approx(1.f));
    Ray away = ray;
    away.direction = {0.f, 0.f, 1.f};
    CHECK_FALSE(rayTriangle(away, {-0.1f, -0.1f, 0.f}, {0.1f, -0.1f, 0.f}, {0.1f, 0.1f, 0.f}, t, u, v));

    // Dve vrstvy: ctverec v z = 0 a tentyz posunuty na z = 0.05 (bliz). Zasah = blizsi vrstva.
    float two_layers[24];
    uint32_t triangles[12];
    for (int i = 0; i < 12; ++i) {
        two_layers[i] = kQuad[i];
        two_layers[12 + i] = kQuad[i] + (i % 3 == 2 ? 0.05f : 0.f);
    }
    for (int i = 0; i < 6; ++i) {
        triangles[i] = kQuadTriangles[i];
        triangles[6 + i] = kQuadTriangles[i] + 4;
    }
    MeshRef mesh{two_layers, 8, triangles, 4};
    const MeshHit hit = raycastMesh(ray, mesh);
    REQUIRE(hit.hit);
    CHECK(hit.triangle == 2);
    CHECK(nearVec(hit.position, {0.05f, -0.05f, 0.05f}));
    CHECK(hit.bary[0] + hit.bary[1] + hit.bary[2] == doctest::Approx(1.f));
    // Bod z barycentrickych souradnic se shoduje s bodem zasahu.
    Vec3 rebuilt;
    for (int k = 0; k < 3; ++k) {
        const uint32_t index = triangles[hit.triangle * 3 + static_cast<uint32_t>(k)];
        rebuilt = rebuilt + Vec3{two_layers[index * 3], two_layers[index * 3 + 1], two_layers[index * 3 + 2]} * hit.bary[k];
    }
    CHECK(nearVec(rebuilt, hit.position));
    Ray miss = ray;
    miss.origin = {0.5f, 0.5f, 1.f};
    CHECK_FALSE(raycastMesh(miss, mesh).hit);
}

TEST_CASE("tah: rovina obrazu, osa, rovina s normalou a vlastni omezeni") {
    OrbitCamera camera;
    camera.yaw = 0.3f;
    const CameraMatrices m = matrices(camera, 1.f);
    const Vec3 start{0.02f, 0.01f, 0.f};
    const Ray ray = rayAt(m, 0.6f, 0.4f);
    Vec3 out;

    // Rovina obrazu: bod lezi na paprsku a ve stejne hloubce jako start.
    DragRule screen;
    REQUIRE(solveDrag(screen, m, ray, start, out));
    CHECK(dot(out - start, viewDirection(m)) == doctest::Approx(0.f).epsilon(1e-5));
    const Vec3 on_ray = ray.at(dot(out - ray.origin, ray.direction));
    CHECK(nearVec(out, on_ray));

    // Osa Y: meni se jen y.
    DragRule axis;
    axis.kind = DragKind::Axis;
    axis.axis = {0.f, 1.f, 0.f};
    REQUIRE(solveDrag(axis, m, ray, start, out));
    CHECK(out.x == doctest::Approx(start.x));
    CHECK(out.z == doctest::Approx(start.z));
    CHECK(out.y > start.y);                            // mys nad bodem (y01 = 0.4)

    // Rovina Y/Z (normala X): x se nemeni.
    DragRule plane;
    plane.kind = DragKind::Plane;
    plane.axis = {1.f, 0.f, 0.f};
    REQUIRE(solveDrag(plane, m, ray, start, out));
    CHECK(out.x == doctest::Approx(start.x).epsilon(1e-5));

    // Osa rovnobezna s paprskem nema reseni.
    DragRule along;
    along.kind = DragKind::Axis;
    along.axis = ray.direction;
    CHECK_FALSE(solveDrag(along, m, ray, start, out));

    // Vlastni omezeni: kruznice o polomeru 0.1 kolem pocatku v rovine z = 0.
    DragRule circle;
    circle.kind = DragKind::Custom;
    circle.custom = [](const DragQuery& query, Vec3& result) {
        if (!query.screen_plane_valid) return false;
        const Vec3 flat{query.screen_plane_point.x, query.screen_plane_point.y, 0.f};
        result = normalize(flat) * 0.1f;
        return true;
    };
    REQUIRE(solveDrag(circle, m, ray, start, out));
    CHECK(length(out) == doctest::Approx(0.1f));
    DragRule empty;
    empty.kind = DragKind::Custom;
    CHECK_FALSE(solveDrag(empty, m, ray, start, out));
}

TEST_CASE("tah po povrchu site: bod lezi na siti, mimo sit reseni neni") {
    const CameraMatrices m = matrices(OrbitCamera{}, 1.f);
    const DragRule rule = slideOnMesh(MeshRef{kQuad, 4, kQuadTriangles, 2});
    Vec3 out;
    REQUIRE(solveDrag(rule, m, rayAt(m, 0.55f, 0.45f), {0.f, 0.f, 0.f}, out));
    CHECK(out.z == doctest::Approx(0.f).epsilon(1e-5));
    CHECK(out.x > 0.f);
    CHECK(out.y > 0.f);
    CHECK_FALSE(solveDrag(rule, m, rayAt(m, 0.95f, 0.95f), {0.f, 0.f, 0.f}, out));
}
