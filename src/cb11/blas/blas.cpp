// @component cb11_blas
// @purpose   Implementace RefC11Blas, Apple Accelerate adapteru a FP32 vrstvovych operaci.
// @depends   -
// @thread    any
#include <ithaca/cb11/blas.h>

#include <algorithm>
#include <cmath>
#include <limits>

#if defined(__APPLE__) && defined(ITHACA_CB11_HAS_ACCELERATE)
#define ACCELERATE_NEW_LAPACK 1
#include <Accelerate/Accelerate.h>
#endif

namespace ithaca::cb11 {

void RefC11Blas::sgemm(bool transA, bool transB,
                       std::size_t m, std::size_t n, std::size_t k,
                       float alpha,
                       const float* a, std::size_t lda,
                       const float* b, std::size_t ldb,
                       float beta,
                       float* c, std::size_t ldc) const noexcept {
    if (m == 0 || n == 0) return;

    for (std::size_t i = 0; i < m; ++i) {
        float* cRow = c + i * ldc;
        if (beta == 0.0f) {
            for (std::size_t j = 0; j < n; ++j) cRow[j] = 0.0f;
        } else if (beta != 1.0f) {
            for (std::size_t j = 0; j < n; ++j) cRow[j] *= beta;
        }
        if (k == 0 || alpha == 0.0f) continue;

        if (!transA && !transB) {
            const float* aRow = a + i * lda;
            for (std::size_t p = 0; p < k; ++p) {
                const float aik = alpha * aRow[p];
                const float* bRow = b + p * ldb;
                for (std::size_t j = 0; j < n; ++j) {
                    cRow[j] += aik * bRow[j];
                }
            }
        } else if (!transA && transB) {
            const float* aRow = a + i * lda;
            for (std::size_t j = 0; j < n; ++j) {
                const float* bRow = b + j * ldb;
                float sum = 0.0f;
                for (std::size_t p = 0; p < k; ++p) {
                    sum += aRow[p] * bRow[p];
                }
                cRow[j] += alpha * sum;
            }
        } else if (transA && !transB) {
            for (std::size_t p = 0; p < k; ++p) {
                const float aik = alpha * a[p * lda + i];
                const float* bRow = b + p * ldb;
                for (std::size_t j = 0; j < n; ++j) {
                    cRow[j] += aik * bRow[j];
                }
            }
        } else {
            for (std::size_t j = 0; j < n; ++j) {
                const float* bRow = b + j * ldb;
                float sum = 0.0f;
                for (std::size_t p = 0; p < k; ++p) {
                    sum += a[p * lda + i] * bRow[p];
                }
                cRow[j] += alpha * sum;
            }
        }
    }
}

void RefC11Blas::sgemv(bool transA,
                       std::size_t m, std::size_t n,
                       float alpha,
                       const float* a, std::size_t lda,
                       const float* x,
                       float beta,
                       float* y) const noexcept {
    if (!transA) {
        for (std::size_t i = 0; i < m; ++i) {
            float sum = 0.0f;
            const float* aRow = a + i * lda;
            for (std::size_t j = 0; j < n; ++j) sum += aRow[j] * x[j];
            y[i] = (beta == 0.0f ? 0.0f : beta * y[i]) + alpha * sum;
        }
    } else {
        for (std::size_t j = 0; j < n; ++j) {
            y[j] = (beta == 0.0f ? 0.0f : beta * y[j]);
        }
        for (std::size_t i = 0; i < m; ++i) {
            const float ax = alpha * x[i];
            const float* aRow = a + i * lda;
            for (std::size_t j = 0; j < n; ++j) y[j] += ax * aRow[j];
        }
    }
}

#if defined(__APPLE__) && defined(ITHACA_CB11_HAS_ACCELERATE)
namespace {

class AccelerateBlas final : public BlasPort {
public:
    const char* name() const noexcept override { return "accelerate"; }

    void sgemm(bool transA, bool transB,
               std::size_t m, std::size_t n, std::size_t k,
               float alpha,
               const float* a, std::size_t lda,
               const float* b, std::size_t ldb,
               float beta,
               float* c, std::size_t ldc) const noexcept override {
        if (m == 0 || n == 0) return;
        if (k == 0) {
            for (std::size_t i = 0; i < m; ++i) {
                float* row = c + i * ldc;
                if (beta == 0.0f) {
                    std::fill(row, row + n, 0.0f);
                } else if (beta != 1.0f) {
                    for (std::size_t j = 0; j < n; ++j) row[j] *= beta;
                }
            }
            return;
        }
        cblas_sgemm(CblasRowMajor,
                    transA ? CblasTrans : CblasNoTrans,
                    transB ? CblasTrans : CblasNoTrans,
                    static_cast<int>(m), static_cast<int>(n), static_cast<int>(k),
                    alpha,
                    a, static_cast<int>(lda),
                    b, static_cast<int>(ldb),
                    beta,
                    c, static_cast<int>(ldc));
    }

    void sgemv(bool transA,
               std::size_t m, std::size_t n,
               float alpha,
               const float* a, std::size_t lda,
               const float* x,
               float beta,
               float* y) const noexcept override {
        if (m == 0 || n == 0) return;
        cblas_sgemv(CblasRowMajor,
                    transA ? CblasTrans : CblasNoTrans,
                    static_cast<int>(m), static_cast<int>(n),
                    alpha,
                    a, static_cast<int>(lda),
                    x, 1,
                    beta,
                    y, 1);
    }
};

}  // namespace
#endif

const BlasPort& refC11Blas() noexcept {
    static const RefC11Blas instance;
    return instance;
}

const BlasPort& defaultBlas() noexcept {
#if defined(__APPLE__) && defined(ITHACA_CB11_HAS_ACCELERATE)
    static const AccelerateBlas instance;
    return instance;
#else
    return refC11Blas();
#endif
}

void linear(const BlasPort& blas,
            const float* x, std::size_t rows, std::size_t inFeatures,
            const float* weight, std::size_t outFeatures,
            const float* bias,
            float* out) noexcept {
    if (rows == 0 || outFeatures == 0) return;
    blas.sgemm(/*transA=*/false, /*transB=*/true,
               rows, outFeatures, inFeatures,
               1.0f,
               x, inFeatures,
               weight, inFeatures,
               0.0f,
               out, outFeatures);
    if (bias != nullptr) {
        for (std::size_t r = 0; r < rows; ++r) {
            float* dst = out + r * outFeatures;
            for (std::size_t j = 0; j < outFeatures; ++j) {
                dst[j] += bias[j];
            }
        }
    }
}

void layerNorm(const float* x, std::size_t rows, std::size_t d,
               const float* gamma, const float* beta,
               float eps,
               float* out) noexcept {
    if (rows == 0 || d == 0) return;
    const double invD = 1.0 / static_cast<double>(d);
    for (std::size_t r = 0; r < rows; ++r) {
        const float* src = x + r * d;
        float* dst = out + r * d;

        double sum = 0.0;
        for (std::size_t j = 0; j < d; ++j) sum += static_cast<double>(src[j]);
        const double mean = sum * invD;

        double varSum = 0.0;
        for (std::size_t j = 0; j < d; ++j) {
            const double diff = static_cast<double>(src[j]) - mean;
            varSum += diff * diff;
        }
        const float invStd = static_cast<float>(1.0 / std::sqrt(varSum * invD + static_cast<double>(eps)));
        const float meanF = static_cast<float>(mean);

        for (std::size_t j = 0; j < d; ++j) {
            float v = (src[j] - meanF) * invStd;
            if (gamma != nullptr) v *= gamma[j];
            if (beta != nullptr) v += beta[j];
            dst[j] = v;
        }
    }
}

void geluInplace(float* data, std::size_t n) noexcept {
    constexpr float kInvSqrt2 = 0.70710678118654752440f;
    for (std::size_t i = 0; i < n; ++i) {
        const float x = data[i];
        data[i] = 0.5f * x * (1.0f + std::erff(x * kInvSqrt2));
    }
}

void softmaxRowsInplace(float* data, std::size_t rows, std::size_t cols) noexcept {
    if (rows == 0 || cols == 0) return;
    for (std::size_t r = 0; r < rows; ++r) {
        float* row = data + r * cols;
        float mx = row[0];
        for (std::size_t j = 1; j < cols; ++j) {
            if (row[j] > mx) mx = row[j];
        }
        double sum = 0.0;
        for (std::size_t j = 0; j < cols; ++j) {
            const float e = std::exp(row[j] - mx);
            row[j] = e;
            sum += static_cast<double>(e);
        }
        const float invSum = (sum > 0.0) ? static_cast<float>(1.0 / sum) : 0.0f;
        for (std::size_t j = 0; j < cols; ++j) {
            row[j] *= invSum;
        }
    }
}

void l2NormalizeRowsInplace(float* data, std::size_t rows, std::size_t cols, float eps) noexcept {
    if (rows == 0 || cols == 0) return;
    for (std::size_t r = 0; r < rows; ++r) {
        float* row = data + r * cols;
        double normSq = 0.0;
        for (std::size_t j = 0; j < cols; ++j) {
            const double v = static_cast<double>(row[j]);
            normSq += v * v;
        }
        const float denom = std::max(static_cast<float>(std::sqrt(normSq)), eps);
        const float inv = 1.0f / denom;
        for (std::size_t j = 0; j < cols; ++j) {
            row[j] *= inv;
        }
    }
}

uint32_t crc32(std::span<const uint8_t> bytes) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint8_t b : bytes) {
        crc ^= static_cast<uint32_t>(b);
        for (int k = 0; k < 8; ++k) {
            const uint32_t mask = static_cast<uint32_t>(-static_cast<int32_t>(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

}  // namespace ithaca::cb11
