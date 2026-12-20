// @component crypto
// @purpose   Vnitrni pomocnici nad PSA Crypto: zamek s inicializaci, prevod chyb, drzitel klice.
// @depends   core
// @thread    any
//
// Vnitrni hlavicka (neni v include/): jedine misto, kde se typy mbedTLS potkavaji s typy knihovny.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <psa/crypto.h>

#include <cstddef>
#include <cstdint>
#include <mutex>

namespace ithaca::crypto::detail {

// Po dobu zivota drzi zamek komponenty a pri prvnim pouziti inicializuje PSA Crypto
// (psa_crypto_init: generator nahody ze systemove entropie). mbedTLS se preklada bez vlastnich
// zamku, proto vsechna volani PSA (tabulka klicu, generator) jdou pod timto jednim zamkem.
class PsaSession {
public:
    PsaSession();

    // false = PSA Crypto se nepodarilo inicializovat; chyba je v error().
    bool         ok() const noexcept { return error_.ok(); }
    const Error& error() const noexcept { return error_; }

    // Docasne pusti zamek komponenty (dlouha prace mimo mbedTLS uprostred volani, napr. dotaz na
    // uloziste duvery systemu z overovaciho zpetneho volani TLS) a zase ho vezme.
    void unlock() { lock_.unlock(); }
    void relock() { lock_.lock(); }

private:
    std::unique_lock<std::mutex> lock_;
    Error                        error_;
};

// Prevede stav PSA na chybu knihovny; `operation` je anglicky popis pro log (bez tajemstvi).
// PSA_SUCCESS se prevede na Internal (vola se jen pri neocekavanem vysledku).
Error psaError(psa_status_t status, const char* operation);

// Klic v pameti PSA; pri zaniku se znici (psa_destroy_key klic v tabulce prepise).
class PsaKey {
public:
    PsaKey() noexcept = default;
    ~PsaKey();
    PsaKey(PsaKey&& other) noexcept;
    PsaKey& operator=(PsaKey&& other) noexcept;
    PsaKey(const PsaKey&) = delete;
    PsaKey& operator=(const PsaKey&) = delete;

    void          reset() noexcept;
    psa_key_id_t  id() const noexcept { return id_; }
    psa_key_id_t* out() noexcept {
        reset();
        return &id_;
    }

private:
    psa_key_id_t id_ = 0;
};

// Nahraje klic do pameti PSA. `bits` 0 = odvodit z delky dat.
psa_status_t importKey(PsaKey& key, psa_key_type_t type, size_t bits, psa_key_usage_t usage,
                       psa_algorithm_t algorithm, ByteView data);

// Ukazatel pro predani do PSA: prazdny pohled muze mit data() == nullptr, PSA dostane platnou adresu.
const uint8_t* inputPointer(ByteView data) noexcept;

}  // namespace ithaca::crypto::detail
