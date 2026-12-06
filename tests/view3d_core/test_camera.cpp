// @component view3d_core-tests
// @purpose   Test kamery a matic: osy sceny v obraze, inverze, promitnuti a paprsek z pixelu, orbit, posun, zoom, fit, ortografie.
// @depends   view3d_core
#include <doctest.h>

#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/math.h>

#include <algorithm>
#include <cstdint>

using namespace ithaca::view3d;

namespace {

bool nearVec(Vec3 a, Vec3 b, float eps = 1e-4f) { return length(a - b) < eps; }

}  // namespace

TEST_CASE("matice: soucin, inverze a lookAt") {
    const Mat4 t = translation({1.f, 2.f, 3.f});
    Mat4 inv;
    REQUIRE(invert(t, inv));
    CHECK(nearVec(transformPoint(inv, {1.f, 2.f, 3.f}), {0.f, 0.f, 0.f}));
    const Mat4 p = perspective(40.f, 1.5f, 0.1f, 50.f) * lookAt({0.3f, 0.2f, 2.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
    REQUIRE(invert(p, inv));
    const Mat4 id = p * inv;
    for (int i = 0; i < 16; ++i) CHECK(id.m[i] == doctest::Approx(Mat4{}.m[i]).epsilon(1e-4));
    Mat4 singular;
    for (float& value : singular.m) value = 0.f;
    CHECK_FALSE(invert(singular, inv));
    // lookAt: bod cile lezi na ose -Z kamery.
    const Mat4 view = lookAt({0.f, 0.f, 2.f}, {0.f, 0.f, 0.f}, {0.f, 1.f, 0.f});
    CHECK(nearVec(transformPoint(view, {0.f, 0.f, 0.f}), {0.f, 0.f, -2.f}));
    // Sloupcove poradi: posun je ve sloupci 3, tedy m[12..14].
    CHECK(t.m[12] == 1.f);
    CHECK(t.m[13] == 2.f);
    CHECK(t.m[14] == 3.f);
}

TEST_CASE("kamera: vychozi pohled - +X vpravo v obraze, +Y nahore, +Z bliz ke kamere") {
    OrbitCamera camera;
    const CameraMatrices m = matrices(camera, 1.f);
    CHECK(nearVec(m.eye, {0.f, 0.f, 0.6f}));
    float x = 0.f;
    float y = 0.f;
    float depth = 0.f;
    REQUIRE(project(m, {0.f, 0.f, 0.f}, x, y, depth));
    CHECK(x == doctest::Approx(0.5f));
    CHECK(y == doctest::Approx(0.5f));
    CHECK(depth == doctest::Approx(0.6f));
    REQUIRE(project(m, {0.05f, 0.f, 0.f}, x, y, depth));
    CHECK(x > 0.5f);                                   // +X (levice osoby) je v obraze vpravo
    REQUIRE(project(m, {0.f, 0.05f, 0.f}, x, y, depth));
    CHECK(y < 0.5f);                                   // +Y nahore (y01 roste dolu)
    float near_depth = 0.f;
    REQUIRE(project(m, {0.f, 0.f, 0.1f}, x, y, near_depth));
    CHECK(near_depth < 0.6f);                          // +Z je bliz ke kamere
    CHECK_FALSE(project(m, {0.f, 0.f, 1.f}, x, y, depth));   // za kamerou
}

TEST_CASE("kamera: paprsek z pixelu prochazi promitnutym bodem (perspektiva i ortografie)") {
    for (const Projection projection : {Projection::Perspective, Projection::Orthographic}) {
        CAPTURE(static_cast<int>(projection));
        OrbitCamera camera;
        camera.projection = projection;
        camera.yaw = 0.4f;
        camera.pitch = -0.2f;
        camera.target = {0.01f, 0.02f, -0.03f};
        const CameraMatrices m = matrices(camera, 16.f / 9.f);
        const Vec3 point{0.04f, -0.03f, 0.05f};
        float x = 0.f;
        float y = 0.f;
        float depth = 0.f;
        REQUIRE(project(m, point, x, y, depth));
        const Ray ray = rayAt(m, x, y);
        CHECK(length(ray.direction) == doctest::Approx(1.f));
        // Vzdalenost bodu od paprsku.
        const Vec3 to_point = point - ray.origin;
        const Vec3 on_ray = ray.at(dot(to_point, ray.direction));
        CHECK(length(point - on_ray) < 1e-4f);
        CHECK(dot(ray.direction, viewDirection(m)) > 0.5f);
        if (projection == Projection::Orthographic) {
            CHECK(dot(ray.direction, viewDirection(m)) == doctest::Approx(1.f));   // rovnobezne paprsky
        }
    }
}

TEST_CASE("kamera: orbit drzi sklon, posun jde s mysi, zoom a fit") {
    OrbitCamera camera;
    camera.orbit(0.5f, 10.f);
    CHECK(camera.pitch < 1.56f);
    CHECK(camera.yaw == doctest::Approx(0.5f));
    camera = OrbitCamera{};
    const CameraMatrices before = matrices(camera, 1.f);
    float x0 = 0.f;
    float y0 = 0.f;
    float depth = 0.f;
    REQUIRE(project(before, {0.f, 0.f, 0.f}, x0, y0, depth));
    // Posun o 50 px vpravo a 20 px dolu v obraze 400 px vysokem: bod v rovine cile jde s mysi.
    camera.pan(50.f, 20.f, 400.f);
    const CameraMatrices after = matrices(camera, 1.f);
    float x1 = 0.f;
    float y1 = 0.f;
    REQUIRE(project(after, {0.f, 0.f, 0.f}, x1, y1, depth));
    CHECK((x1 - x0) * 400.f == doctest::Approx(50.f).epsilon(0.01));
    CHECK((y1 - y0) * 400.f == doctest::Approx(20.f).epsilon(0.01));

    camera.zoom(0.5f);
    CHECK(camera.distance == doctest::Approx(0.3f));
    camera.zoom(-1.f);
    CHECK(camera.distance == doctest::Approx(0.3f));

    const Vec3 box[2] = {{-0.1f, 0.9f, -0.1f}, {0.1f, 1.1f, 0.1f}};
    camera.fit(box, 2);
    CHECK(nearVec(camera.target, {0.f, 1.f, 0.f}));
    const CameraMatrices fitted = matrices(camera, 1.f);
    for (const Vec3& corner : box) {
        float x = 0.f;
        float y = 0.f;
        REQUIRE(project(fitted, corner, x, y, depth));
        CHECK(x >= 0.f);
        CHECK(x <= 1.f);
        CHECK(y >= 0.f);
        CHECK(y <= 1.f);
    }
}

TEST_CASE("kamera: zamereni na podmnozinu vrcholu (oblicej bez krku), vypln a uzky obraz") {
    // "Hlava" 0.2 m vysoko nad "krkem" sahajicim do y = -0.5: oblicej = vrcholy 0..3.
    const float positions[] = {
        -0.08f, 1.55f, 0.1f,  0.08f, 1.55f, 0.1f,  0.08f, 1.75f, 0.1f,  -0.08f, 1.75f, 0.1f,   // oblicej
        -0.05f, 1.0f, 0.f,    0.05f, 1.0f, 0.f,    0.f, -0.5f, 0.f,                             // krk a trup
    };
    const uint32_t face[] = {0, 1, 2, 3, 99};          // 99 je mimo rozsah a preskoci se
    OrbitCamera camera;
    camera.fitVertices(positions, 7, face, 5, 0.1f);
    CHECK(nearVec(camera.target, {0.f, 1.65f, 0.1f}));
    const float face_distance = camera.distance;
    camera.fitVertices(positions, 7, nullptr, 0, 0.1f);   // cela sit: dal a jinam
    CHECK(camera.distance > 3.f * face_distance);
    CHECK(camera.target.y < 1.2f);

    // Vypln: vetsi vypln = vetsi vzdalenost; oblicej se vejde a zabira vic nez polovinu obrazu.
    camera.fitVertices(positions, 7, face, 4, 0.f);
    const float tight = camera.distance;
    camera.fitVertices(positions, 7, face, 4, 0.5f);
    CHECK(camera.distance == doctest::Approx(tight * 1.5f).epsilon(1e-4));
    camera.fitVertices(positions, 7, face, 4, 0.f);
    const CameraMatrices m = matrices(camera, 1.f);
    float lo_y = 1.f;
    float hi_y = 0.f;
    for (int v = 0; v < 4; ++v) {
        float x = 0.f;
        float y = 0.f;
        float depth = 0.f;
        REQUIRE(project(m, {positions[v * 3], positions[v * 3 + 1], positions[v * 3 + 2]}, x, y, depth));
        CHECK(x >= 0.f);
        CHECK(x <= 1.f);
        lo_y = std::min(lo_y, y);
        hi_y = std::max(hi_y, y);
    }
    CHECK(hi_y - lo_y > 0.5f);

    // Uzky obraz (jedno oko split-screen, aspect 0.5): kamera couvne, aby se oblicej vesel i do sirky.
    camera.fitVertices(positions, 7, face, 4, 0.f, 0.5f);
    CHECK(camera.distance > tight);
    const Vec3 box[2] = {{-1.f, -1.f, -1.f}, {1.f, 1.f, 1.f}};
    camera.fitBox(box[0], box[1], 0.f, 0.5f);
    const CameraMatrices narrow = matrices(camera, 0.5f);
    for (const Vec3& corner : box) {
        float x = 0.f;
        float y = 0.f;
        float depth = 0.f;
        REQUIRE(project(narrow, corner, x, y, depth));
        CHECK(x >= -1e-4f);
        CHECK(x <= 1.f + 1e-4f);
    }
    // Zadny platny vrchol: beze zmeny.
    const OrbitCamera before = camera;
    const uint32_t bad[] = {50};
    camera.fitVertices(positions, 7, bad, 1);
    CHECK(camera.distance == before.distance);
}
