// @component cb11_ports
// @purpose   Abstraktni port pro ukladani a vyhledavani znalostniho indexu (mmap, RAM, SQLite, VFS).
// @depends   core
// @thread    any
//
// Umoznuje vymenit zpusob perzistence znalostniho indexu (plochy soubor, pametovy slovnik,
// SQLite nebo vzdalene uloziste) bez jakekoli zmeny vyhledavaci a neuro-symbolicke logiky.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ithaca/core/result.h>

namespace ithaca::cb11 {

// Zakladni zaznam v klic-hodnota ulozisti indexu (klic = UTF-8 retezec, hodnota = bajty).
struct IndexEntry {
    std::string          key;
    std::vector<uint8_t> payload;
};

// Rozhrani perzistentniho nebo pametoveho uloziste pro vrstvu indexu CB11.
class IndexStoragePort {
public:
    virtual ~IndexStoragePort() = default;

    // Nazev backendu uloziste (napr. "memory", "mmap_file", "sqlite").
    virtual const char* backendName() const noexcept = 0;

    // Nacte hodnotu pod klicem; vraci ErrorCode::NotFound, pokud klic neexistuje.
    virtual ithaca::Result<std::vector<uint8_t>> get(std::string_view key) const = 0;

    // Ulozi nebo prepise hodnotu pod klicem.
    virtual ithaca::Status put(std::string_view key, std::span<const uint8_t> value) = 0;

    // Odstrani zaznam pod klicem (vraci Ok i pokud klic neexistoval).
    virtual ithaca::Status remove(std::string_view key) = 0;

    // Vrati pocet ulozenych zaznamu.
    virtual std::size_t count() const noexcept = 0;

    // Synchronizuje zmeny na trvale uloziste (pro pametovy adapter no-op).
    virtual ithaca::Status sync() = 0;
};

}  // namespace ithaca::cb11
