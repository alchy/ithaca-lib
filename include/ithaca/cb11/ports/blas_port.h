// @component cb11_ports
// @purpose   Abstraktni port pro linearni algebru (SGEMM/SGEMV) - umoznuje zamenu Accelerate / OpenBLAS / RefC11.
// @depends   -
// @thread    any
//
// Ciste rozhrani bez I/O a bez zavislosti na konkretni knihovne.
// Neuro-symbolicke site (cb11_net_kg2, cb11_net_sv) pracuji vyhradne pres tento port,
// takze lze stejny kod testovat na prenositelne C11 referenci i provozovat na Apple Accelerate.
#pragma once

#include <cstddef>

namespace ithaca::cb11 {

// Rozlozeni matic v pameti: vsechny matice jsou row-major (C-contiguous), FP32.
class BlasPort {
public:
    virtual ~BlasPort() = default;

    // Lidsky nazev backendu (napr. "accelerate", "openblas", "ref_c11").
    virtual const char* name() const noexcept = 0;

    // C = alpha * op(A) * op(B) + beta * C, vsechny matice row-major.
    // Rozmery vysledne matice C jsou (m x n), spolecna dimenze je k.
    //   - transA == false: A ma tvar (m x k), lda >= k
    //   - transA == true:  A ma tvar (k x m), lda >= m
    //   - transB == false: B ma tvar (k x n), ldb >= n
    //   - transB == true:  B ma tvar (n x k), ldb >= k
    //   - C ma tvar (m x n), ldc >= n
    virtual void sgemm(bool transA, bool transB,
                       std::size_t m, std::size_t n, std::size_t k,
                       float alpha,
                       const float* a, std::size_t lda,
                       const float* b, std::size_t ldb,
                       float beta,
                       float* c, std::size_t ldc) const noexcept = 0;

    // y = alpha * op(A) * x + beta * y, A je row-major (m x n).
    virtual void sgemv(bool transA,
                       std::size_t m, std::size_t n,
                       float alpha,
                       const float* a, std::size_t lda,
                       const float* x,
                       float beta,
                       float* y) const noexcept = 0;
};

}  // namespace ithaca::cb11
