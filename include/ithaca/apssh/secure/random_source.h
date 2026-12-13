// @component apssh_secure
// @purpose   Port nahody pro jadro protokolu (jednorazove klice) a jeho dve implementace: system a pevna fronta.
// @depends   core, crypto
// @thread    any
//
// Jadro protokolu si nahodu nebere samo: dostane ji portem, aby sly zlate vektory s pevnymi
// klici a testy bez nahody.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ithaca::apssh::secure {

// Zdroj nahodnych bajtu. Vlakno: jedna instance se vola z jednoho vlakna.
class RandomSource {
public:
    virtual ~RandomSource() = default;
    // Vyplni `output` nahodnymi bajty. Chyba: Internal (zdroj selhal nebo dosel) - vystup se
    // pak nesmi pouzit.
    virtual Status fill(std::span<uint8_t> output) = 0;
};

// Nahoda operacniho systemu (crypto::randomBytes). Sdilena instance bez stavu; vlakno libovolne mimo RT.
RandomSource& systemRandomSource();

// Pevna fronta bajtu pro testy a zlate vektory: vydava bajty v poradi, v jakem byly vlozeny.
// NIKDY v provozu. Chyba fill: Internal, kdyz ve fronte neni dost bajtu (nic se nevyda).
class QueuedRandomSource final : public RandomSource {
public:
    QueuedRandomSource() = default;
    // Prida bajty na konec fronty.
    void push(crypto::ByteView bytes);
    // Pocet bajtu, ktere jeste zbyvaji.
    size_t remaining() const noexcept { return queue_.size() - position_; }

    Status fill(std::span<uint8_t> output) override;

private:
    std::vector<uint8_t> queue_;
    size_t               position_ = 0;
};

}  // namespace ithaca::apssh::secure
