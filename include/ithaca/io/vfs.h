// @component io
// @purpose   Port souboroveho systemu (Vfs) a pomocne funkce pro cteni a zapis celych souboru.
// @depends   core
// @thread    worker
//
// Loadery, moduly a nastroje ctou a pisou disk JEN pres toto rozhrani. Skutecny disk je
// adapter nativeVfs() (io/native_vfs.h), testy si dosadi pamet (io/mem_vfs.h). Cesty jsou
// retezce UTF-8. Rozhrani Vfs ma tvar prevzaty z ithaca-legacy (bool + text chyby); nove
// pomocne funkce pod nim vraceji Result / Status.
// Vsechny metody Vfs: libovolne vlakno mimo audio a GUI (blokuji na disku); adaptery jsou
// bezpecne pro soubezne volani z vice vlaken.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/file_handle.h>
#include <ithaca/io/file_writer.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::io {

enum class FileKind : uint8_t { None, File, Dir };

// Co je na ceste. kind == None znamena "neexistuje" (nebo neni soubor ani slozka).
struct Stat {
    FileKind kind = FileKind::None;
    uint64_t size = 0;       // jen File
    uint64_t mtime_ns = 0;   // jen File: cas posledni zmeny. Jednotka a pocatek zavisi na adapteru;
                             // hodnota slouzi JEN k porovnani "zmenilo se / nezmenilo".
};

// Polozka slozky.
struct DirEntry {
    std::string name;                  // jmeno ve slozce (bez cesty)
    std::string path;                  // cela cesta
    FileKind    kind = FileKind::None;
    uint64_t    size = 0;              // jen File
};

class Vfs {
public:
    virtual ~Vfs() = default;

    // Co je na ceste. Neexistujici cesta ani chyba systemu se nehlasi: vraci kind == None.
    virtual Stat stat(const std::string& path) = 0;
    // Obsah slozky (bez "." a ".."), neserazeny. Chyba = prazdny seznam.
    virtual std::vector<DirEntry> list(const std::string& dir) = 0;
    // Pozicovane cteni sdilene vlakny. Chyba: nullptr a text v *err.
    virtual std::shared_ptr<IFileHandle> openRead(const std::string& path, std::string* err = nullptr) = 0;
    // Novy soubor s atomickou zamenou cile pri commit(). Chyba: nullptr a text v *err.
    virtual std::unique_ptr<IFileWriter> openWrite(const std::string& path, std::string* err = nullptr) = 0;
    // Vytvori slozku vcetne nadrazenych. Vraci true, kdyz slozka po volani existuje.
    virtual bool makeDirs(const std::string& dir) = 0;
    // Smaze soubor. Vraci false, kdyz neexistoval nebo smazat nejde.
    virtual bool remove(const std::string& path) = 0;

    // -- prace s cestami -------------------------------------------------------------------
    // Cesta o uroven vys ("" = uz koren). Chybu nehlasi.
    virtual std::string parent(const std::string& path) = 0;
    // Jmeno posledni casti cesty. Chybu nehlasi.
    virtual std::string filename(const std::string& path) = 0;
    // Spojeni slozky a jmena oddelovacem adapteru. Chybu nehlasi.
    virtual std::string join(const std::string& dir, const std::string& name) = 0;
    // Cesta v normalnim tvaru bez koncoveho oddelovace (koren disku zustava). Chybu nehlasi.
    virtual std::string normalize(const std::string& path) = 0;
    // Lezi `path` ve slozce `root`, nebo je to tataz slozka? ("" = koren neni dan -> true)
    virtual bool isUnder(const std::string& root, const std::string& path) = 0;
    // Pracovni slozka procesu. Chybu nehlasi.
    virtual std::string cwd() = 0;
};

// Jmeno bez pripony: "a.tar.gz" -> "a.tar", ".skryty" -> ".skryty".
// Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string stem(const std::string& filename);
// Pripona malymi pismeny vcetne tecky: "A.PNG" -> ".png"; "" = zadna.
// Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string lowerExt(const std::string& filename);

// Vychozi strop velikosti pro cteni celeho souboru do pameti (64 MiB).
inline constexpr uint64_t kDefaultReadLimit = 64ull * 1024 * 1024;

// Cely soubor do pameti. Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound (neexistuje / nejde otevrit), InvalidArgument (vetsi nez max_bytes), Io (cteni selhalo).
Result<std::vector<uint8_t>> readAll(Vfs& vfs, const std::string& path, uint64_t max_bytes = kDefaultReadLimit);
// Totez jako text (bajty se neprevadeji, ocekava se UTF-8). Vlakno a chyby jako readAll.
Result<std::string> readText(Vfs& vfs, const std::string& path, uint64_t max_bytes = kDefaultReadLimit);

// Zapise cely soubor najednou s atomickou zamenou; chybejici nadrazene slozky vytvori.
// Vlakno: libovolne mimo audio a GUI. Chyba: Io (puvodni soubor zustane beze zmeny).
Status writeAll(Vfs& vfs, const std::string& path, const void* data, size_t n);
// Totez pro text. Vlakno a chyba jako writeAll.
Status writeText(Vfs& vfs, const std::string& path, const std::string& text);

}  // namespace ithaca::io
