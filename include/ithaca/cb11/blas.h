// @component cb11_blas
// @purpose   L1 fragment: linearni algebra (Accelerate / RefC11Blas) a aktivacni / normalizacni operace FP32.
// @depends   cb11_ports
// @thread    any
//
// Cista matematika bez I/O a bez vlaken. Pouzivaji ji site cb11_net_kg2 a cb11_net_sv.
// Vsechny operace dodrzuji presnou FP32 semantiku PyTorch (vcetne presneho GELU pres std::erff
// a LayerNorm s eps = 1e-5f), aby parita vuci referencnimu Python/PyTorch modelu byla < 1e-6.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include <ithaca/cb11/ports/blas_port.h>

namespace ithaca::cb11 {

// Prenositelna C++20/C11 referencni implementace BlasPort (vzdy dostupna, vhodna i pro testy).
class RefC11Blas final : public BlasPort {
public:
    const char* name() const noexcept override { return "ref_c11"; }

    void sgemm(bool transA, bool transB,
               std::size_t m, std::size_t n, std::size_t k,
               float alpha,
               const float* a, std::size_t lda,
               const float* b, std::size_t ldb,
               float beta,
               float* c, std::size_t ldc) const noexcept override;

    void sgemv(bool transA,
               std::size_t m, std::size_t n,
               float alpha,
               const float* a, std::size_t lda,
               const float* x,
               float beta,
               float* y) const noexcept override;
};

// Vrati vychozi procesovy BlasPort (na macOS Apple Accelerate, jinak RefC11Blas).
const BlasPort& defaultBlas() noexcept;

// Vrati vzdy prenositelnou referencni implementaci RefC11Blas.
const BlasPort& refC11Blas() noexcept;

// --- Pomocne FP32 vrstvove operace nad BlasPort ----------------------------------------------

// y[rows, outFeatures] = x[rows, inFeatures] * weight[outFeatures, inFeatures]^T + bias[outFeatures]
// Parametr bias muze byt nullptr (bez biasu, napr. AspectPool::res).
void linear(const BlasPort& blas,
            const float* x, std::size_t rows, std::size_t inFeatures,
            const float* weight, std::size_t outFeatures,
            const float* bias,
            float* out) noexcept;

// LayerNorm po radcich: pro kazdy radek (delka d) spocita (x - mean) / sqrt(var + eps) * gamma + beta.
// gamma i beta mohou byt nullptr (pak se nasobeni / pricitani preskoci).
void layerNorm(const float* x, std::size_t rows, std::size_t d,
               const float* gamma, const float* beta,
               float eps,
               float* out) noexcept;

// Presne GELU (PyTorch nn.GELU(approximate='none')): 0.5 * x * (1 + erf(x / sqrt(2))).
void geluInplace(float* data, std::size_t n) noexcept;

// Numericky stabilni softmax po radcich matice (rows x cols).
void softmaxRowsInplace(float* data, std::size_t rows, std::size_t cols) noexcept;

// L2 normalizace po radcich matice (rows x cols): x / max(||x||_2, eps).
void l2NormalizeRowsInplace(float* data, std::size_t rows, std::size_t cols, float eps = 1e-12f) noexcept;

// Standardni IEEE 802.3 CRC32 (pro kontrolni soucty fragmentu a indexu).
uint32_t crc32(std::span<const uint8_t> bytes) noexcept;

}  // namespace ithaca::cb11
