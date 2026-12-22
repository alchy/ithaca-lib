// @component io
// @purpose   Pozicovane cteni souboru sdilene vlakny (IFileHandle), postupne cteni a atomicka zamena souboru.
// @depends   -
// @thread    worker
//
// IFileHandle nema sdileny kurzor: kazde cteni nese vlastni absolutni pozici (pread), takze
// vice vlaken cte TYZ handle bez zamku. Pouziva se pro banky o nekolika GB i pro prilohy
// artefaktu. Nic z vrstvy io neni RT-bezpecne: audio vlakno soubory necte.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace ithaca::io {

// Otevreny soubor pro cteni. Zije, dokud na nej nekdo drzi shared_ptr.
struct IFileHandle {
    virtual ~IFileHandle() = default;

    // Precte PRESNE n bajtu od absolutni pozice `offset`. Vlakno: libovolne mimo audio a GUI
    // (blokuje na disku); vice vlaken smi cist soucasne. Chyba: false = kratke cteni (konec
    // souboru driv nez n bajtu) nebo chyba systemu; obsah `buffer` je pak neurceny.
    virtual bool readAt(uint64_t offset, void* buffer, size_t n) const = 0;

    // Velikost souboru v bajtech v okamziku otevreni. Vlakno: libovolne. Chybu nehlasi.
    virtual uint64_t size() const = 0;
};

// Otevre soubor na disku (cesta UTF-8) pro pozicovane cteni. Vlakno: libovolne mimo audio a GUI.
// Chyba: nullptr a anglicky text v *err (soubor neexistuje, neni to soubor, nejde otevrit).
std::shared_ptr<IFileHandle> openFileHandle(const std::string& path, std::string* err = nullptr);

// Atomicky nahradi soubor `to` souborem `from` (`from` zmizi). Funguje i kdyz ma `to` nekdo
// otevreny pres openFileHandle: stary handle dal cte puvodni data, nove otevreni vidi novy
// soubor. POSIX: rename(); Windows: FileRenameInfoEx s POSIX semantikou a FlushFileBuffers,
// zalozne MoveFileEx s MOVEFILE_WRITE_THROUGH (na Windows je prejmenovani pri uspechu zapsane na disku).
// Vlakno: libovolne mimo audio a GUI. Chyba: false a text v *err (`from` zustane na miste; jedina
// vyjimka na Windows: "replaced, but cannot flush" - cil uz ma novy obsah, zapis na disk nepotvrzen).
bool replaceFile(const std::string& from, const std::string& to, std::string* err = nullptr);

// Postupne cteni dlouheho souboru po castech nad IFileHandle (vlastni kurzor, jeden ctenar).
//
//   SequentialReader reader(handle);
//   while (size_t got = reader.read(block, sizeof block)) { ...zpracuj got bajtu... }
//   if (reader.failed()) { ...chyba cteni... }
class SequentialReader {
public:
    // Zacne cist od zacatku souboru. Vlakno: libovolne. Chybu nehlasi (handle nesmi byt nullptr).
    explicit SequentialReader(std::shared_ptr<const IFileHandle> handle) : handle_(std::move(handle)) {}

    // Precte nejvys n bajtu a posune kurzor. Vraci pocet prectenych bajtu; 0 = konec souboru
    // nebo chyba (rozlisi failed()). Vlakno: jedno vlakno na objekt, mimo audio a GUI.
    size_t read(void* buffer, size_t n) {
        const uint64_t left = remaining();
        const size_t take = static_cast<size_t>(std::min<uint64_t>(left, n));
        if (take == 0 || failed_) return 0;
        if (!handle_->readAt(position_, buffer, take)) {
            failed_ = true;
            return 0;
        }
        position_ += take;
        return take;
    }

    // Pozice kurzoru od zacatku souboru. Vlakno: vlakno ctenare. Chybu nehlasi.
    uint64_t position() const { return position_; }
    // Kolik bajtu zbyva do konce. Vlakno: vlakno ctenare. Chybu nehlasi.
    uint64_t remaining() const { return handle_->size() - position_; }
    // true = nektere cteni selhalo (dalsi read() uz vraci 0). Vlakno: vlakno ctenare. Chybu nehlasi.
    bool failed() const { return failed_; }

private:
    std::shared_ptr<const IFileHandle> handle_;
    uint64_t position_ = 0;
    bool     failed_ = false;
};

}  // namespace ithaca::io
