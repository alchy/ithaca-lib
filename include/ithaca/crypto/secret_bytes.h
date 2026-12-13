// @component crypto
// @purpose   Tajne bajty, ktere se pri zaniku vynuluji; bezpecne nulovani a porovnani v konstantnim case.
// @depends   -
// @thread    any
//
// Spolecne typy komponenty crypto. Komponenta je tenka obalka nad mbedTLS (PSA Crypto): nedela
// zadne I/O, nezaklada vlakna a typy mbedTLS se v techto hlavickach neobjevuji.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace ithaca::crypto {

// Pohled na bajty jen pro cteni (klic, zprava, nonce ...). Nevlastni pamet.
using ByteView = std::span<const uint8_t>;

// Prepise pamet nulami tak, ze to prekladac nesmi vypustit. Vlakno: libovolne, RT-SAFE.
// Chybu nehlasi (data == nullptr nebo size == 0 nedela nic).
void secureZero(void* data, size_t size) noexcept;

// Porovna dva useky bajtu v case, ktery nezavisi na obsahu (jen na delce). Ruzne delky = false.
// Pouzivej pro tajemstvi, znacky a kody; nikdy memcmp. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
bool constantTimeEqual(ByteView left, ByteView right) noexcept;

// Tajne bajty (soukromy klic, sdilene tajemstvi, odvozeny klic). Pamet se pri zaniku objektu
// i pri presunu vynuluje. Velikost je dana pri vzniku a nemeni se (zadna realokace = zadne
// zapomenute kopie). Kopie jen vyslovne pres clone().
// Vlakno: jeden objekt patri jednomu vlaknu. Chybu nehlasi.
class SecretBytes {
public:
    // Prazdne tajemstvi.
    SecretBytes() noexcept = default;
    // `size` nulovych bajtu.
    explicit SecretBytes(size_t size);
    // Kopie dat volajiciho (puvodni pamet si volajici vynuluje sam: secureZero).
    explicit SecretBytes(ByteView data);
    ~SecretBytes();

    SecretBytes(SecretBytes&& other) noexcept;
    SecretBytes& operator=(SecretBytes&& other) noexcept;
    SecretBytes(const SecretBytes&) = delete;
    SecretBytes& operator=(const SecretBytes&) = delete;

    // Vyslovna kopie.
    SecretBytes clone() const;

    const uint8_t* data() const noexcept { return data_.get(); }
    uint8_t*       data() noexcept { return data_.get(); }
    size_t         size() const noexcept { return size_; }
    bool           empty() const noexcept { return size_ == 0; }

    // Pohled na obsah; plati, dokud objekt zije.
    ByteView           view() const noexcept { return ByteView(data_.get(), size_); }
    std::span<uint8_t> mutableView() noexcept { return std::span<uint8_t>(data_.get(), size_); }

private:
    void wipe() noexcept;

    std::unique_ptr<uint8_t[]> data_;
    size_t                     size_ = 0;
};

}  // namespace ithaca::crypto
