// @component cb11_blas-tests
// @purpose   Jednotkove testy fragmentu cb11_blas (Accelerate vs RefC11Blas, LayerNorm, GELU, softmax, CRC32).
// @depends   cb11_blas
// @thread    any
#include <doctest.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include <ithaca/cb11/blas.h>

TEST_CASE("cb11_blas: defaultBlas matches RefC11Blas on sgemm and linear") {
    const auto& ref = ithaca::cb11::refC11Blas();
    const auto& def = ithaca::cb11::defaultBlas();

    const std::size_t M = 5, K = 7, N = 4;
    std::vector<float> A(M * K), W(N * K), bias(N);
    for (std::size_t i = 0; i < A.size(); ++i) A[i] = static_cast<float>(static_cast<int>(i) - 10) * 0.13f;
    for (std::size_t i = 0; i < W.size(); ++i) W[i] = static_cast<float>(static_cast<int>(i) - 14) * 0.17f;
    for (std::size_t i = 0; i < N; ++i) bias[i] = 0.05f * static_cast<float>(i + 1);

    std::vector<float> outRef(M * N, 0.0f), outDef(M * N, 0.0f);
    ithaca::cb11::linear(ref, A.data(), M, K, W.data(), N, bias.data(), outRef.data());
    ithaca::cb11::linear(def, A.data(), M, K, W.data(), N, bias.data(), outDef.data());

    for (std::size_t i = 0; i < M * N; ++i) {
        const float tol = 1e-6f * (1.0f + std::fabs(outRef[i]));
        CHECK(std::fabs(outRef[i] - outDef[i]) <= tol);
    }
}

TEST_CASE("cb11_blas: exact GELU, LayerNorm, softmax, L2 norm, CRC32") {
    std::vector<float> x = {-2.0f, -1.0f, 0.0f, 1.0f, 2.0f};
    ithaca::cb11::geluInplace(x.data(), x.size());
    CHECK(std::fabs(x[2] - 0.0f) < 1e-7f);
    CHECK(std::fabs(x[3] - 0.84134475f) < 1e-6f);
    CHECK(std::fabs(x[1] - (-0.15865525f)) < 1e-6f);

    std::vector<float> lnIn = {1.0f, 2.0f, 3.0f, 4.0f};
    std::vector<float> lnOut(4, 0.0f);
    ithaca::cb11::layerNorm(lnIn.data(), 1, 4, nullptr, nullptr, 1e-5f, lnOut.data());
    float mean = 0.0f;
    for (float v : lnOut) mean += v;
    CHECK(std::fabs(mean) < 1e-6f);

    std::vector<float> sm = {1.0f, 2.0f, 3.0f};
    ithaca::cb11::softmaxRowsInplace(sm.data(), 1, 3);
    CHECK(std::fabs((sm[0] + sm[1] + sm[2]) - 1.0f) < 1e-6f);
    CHECK(sm[2] > sm[1]);

    std::vector<float> v = {3.0f, 4.0f};
    ithaca::cb11::l2NormalizeRowsInplace(v.data(), 1, 2);
    CHECK(std::fabs(v[0] - 0.6f) < 1e-6f);
    CHECK(std::fabs(v[1] - 0.8f) < 1e-6f);

    const uint8_t msg[9] = {'1','2','3','4','5','6','7','8','9'};
    CHECK(ithaca::cb11::crc32(msg) == 0xCBF43926u);
}
