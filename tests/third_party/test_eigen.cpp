// @component third_party-tests
// @purpose   Smoke test Eigen: reseni male soustavy linearnich rovnic.
// @depends   -
#include <doctest.h>

#include <Eigen/Dense>

TEST_CASE("eigen: soustava 3x3 ma ocekavane reseni") {
    // 2x +  y -  z =   8
    // -3x - y + 2z = -11
    // -2x + y + 2z =  -3      reseni: x = 2, y = 3, z = -1
    Eigen::Matrix3d a;
    a << 2.0, 1.0, -1.0,
        -3.0, -1.0, 2.0,
        -2.0, 1.0, 2.0;
    const Eigen::Vector3d b(8.0, -11.0, -3.0);

    const Eigen::Vector3d x = a.colPivHouseholderQr().solve(b);

    CHECK(x(0) == doctest::Approx(2.0));
    CHECK(x(1) == doctest::Approx(3.0));
    CHECK(x(2) == doctest::Approx(-1.0));
    CHECK((a * x - b).norm() < 1e-12);
}
