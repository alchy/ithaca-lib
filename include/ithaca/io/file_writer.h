// @component io
// @purpose   Zapis souboru s atomickou zamenou: pise se do docasneho souboru, commit ho prejmenuje na cil.
// @depends   -
// @thread    worker
//
// Rozbity zapis (pad programu, plny disk) nikdy neposkodi existujici soubor a ctenar nikdy
// neuvidi rozepsany obsah: bud stary soubor, nebo cely novy. Docasny soubor je "<cil>.tmp" ve
// stejne slozce (prejmenovani je atomicke jen v ramci jednoho disku). Jeden cil smi v jednu
// chvili zapisovat jen jeden zapisovatel.
#pragma once

#include <ithaca/io/file_handle.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace ithaca::io {

// Rozepsany soubor. Ziskava se z Vfs::openWrite nebo openFileWriter.
// Vsechny metody: jedno vlakno na objekt, mimo audio a GUI.
struct IFileWriter {
    // Zniceni bez commit() docasny soubor smaze (stejne jako abandon()).
    virtual ~IFileWriter() = default;

    // Pripise n bajtu na konec. Chyba: false (plny disk, zapis po commit / abandon / readBack).
    virtual bool write(const void* data, size_t n) = 0;
    // Prepise n bajtu uz zapsaneho obsahu od pozice `offset` (napr. hlavicka s delkou).
    // Chyba: false, kdyz rozsah presahuje dosud zapsanou velikost nebo zapis selze.
    virtual bool writeAt(uint64_t offset, const void* data, size_t n) = 0;
    // Dosud zapsana velikost v bajtech. Chybu nehlasi.
    virtual uint64_t size() const = 0;
    // Cteni dosud zapsaneho obsahu (kontrola pred commit). Zapis se tim uzavre: po readBack()
    // uz write() vraci false. Handle plati do commit() / abandon(). Chyba: nullptr.
    virtual std::shared_ptr<IFileHandle> readBack() = 0;
    // Atomicky nahradi cil docasnym souborem. Chyba: false a text v *err; cil zustane puvodni
    // a docasny soubor se smaze.
    virtual bool commit(std::string* err = nullptr) = 0;
    // Zahodi rozepsany obsah, cil zustane beze zmeny. Chybu nehlasi.
    virtual void abandon() = 0;
};

// Zapis na disk (cesta UTF-8): docasny "<path>.tmp" + replaceFile pri commit().
// Vlakno: libovolne mimo audio a GUI. Chyba: nullptr a text v *err (docasny soubor nejde vytvorit).
std::unique_ptr<IFileWriter> openFileWriter(const std::string& path, std::string* err = nullptr);

}  // namespace ithaca::io
