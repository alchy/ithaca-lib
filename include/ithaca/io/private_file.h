// @component io
// @purpose   Soubor, slozka a zamek jen pro prihlaseneho uzivatele: atomicky zapis souboru s pravy 0600 / ACL jen pro uzivatele, soukroma slozka 0700 / ACL, kontrola prav a vyhradni zamek slozky proti druhemu procesu.
// @depends   core
// @thread    worker
//
// Pro data, ktera nesmi cist jiny ucet stroje (soukrome klice v souboru, dokud nejsou v cipu):
//
//   POSIX    soubor vznika s pravy 0600 (docasny soubor uz pri vytvoreni), pak rename()
//   Windows  soubor vznika s chranenym seznamem ACL s jedinym zaznamem: plny pristup pro
//            uzivatele procesu (dedeni ze slozky vypnute), pak atomicka zamena
//
// Zapis je atomicky jako u IFileWriter (docasny "<cil>.tmp" ve stejne slozce + replaceFile): ctenar
// uvidi stary soubor, nebo cely novy. Prava jsou jen pojistka proti jinym uctum - pred spravcem
// stroje ani pred programem bezicim pod stejnym uctem soubor nechrani.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace ithaca::io {

// Atomicky zapise soubor (cesta UTF-8), ktery smi cist a psat jen uzivatel procesu.
// Vlakno: libovolne mimo audio a GUI. Chyba: Io (docasny soubor nejde vytvorit, zapis nebo
// zamena selhala, prava nejdou nastavit); cil zustane beze zmeny.
Status writePrivateFile(const std::string& path, std::span<const uint8_t> data);

// Je soubor pristupny jen uzivateli procesu? POSIX: zadna prava pro skupinu a ostatni a vlastnik
// je uzivatel procesu; Windows: chraneny ACL, jehoz povolujici zaznamy patri jen uzivateli procesu.
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound (soubor neni), Io (prava nejdou precist).
Result<bool> isPrivateFile(const std::string& path);

// Vyhradni zamek: soubor `path` drzeny otevreny po dobu zivota objektu. Druhy pokus o zamek teze
// cesty - z jineho procesu i z tohoto - selze hned (neceka). Zamek zanika s objektem i s procesem
// (pad programu ho neponecha); soubor zamku na disku smi zustat.
class FileLock {
public:
    // Vlakno: libovolne mimo audio a GUI. Chyba: Busy (zamek drzi nekdo jiny), Io (soubor nejde
    // vytvorit).
    static Result<std::unique_ptr<FileLock>> acquire(const std::string& path);
    ~FileLock();
    FileLock(const FileLock&) = delete;
    FileLock& operator=(const FileLock&) = delete;

    const std::string& path() const noexcept { return path_; }

private:
    FileLock() = default;

    std::string path_;
#if defined(_WIN32)
    void* handle_ = nullptr;
#else
    int fd_ = -1;
#endif
};

// ---- Soukroma slozka (doplnek S19 bod 19) ------------------------------------------------------

// Zajisti slozku `path` (cesta UTF-8), do ktere smi jen uzivatel procesu: neexistujici zalozi,
// existujici zprisni. Chybejici nadrazene slozky zalozi s vychozimi pravy systemu; soukroma je jen
// posledni slozka cesty.
//   POSIX    prava presne 0700 (nastavena pres otevreny popisovac, koncovy symlink se nenasleduje);
//            slozka musi patrit uzivateli procesu.
//   Windows  chraneny ACL (dedeni z nadrazene slozky vypnute) s jedinym zaznamem: plny pristup pro
//            uzivatele procesu, dedeny do vnorenych souboru a slozek.
// Idempotentni: opakovane volani na soukromou slozku nic nemeni.
// Vlakno: libovolne mimo audio a GUI. Chyba: InvalidArgument (prazdna cesta), Io (cesta je soubor
// nebo symlink, slozka patri jinemu uzivateli, zalozeni nebo nastaveni prav selhalo).
Status ensurePrivateDirectory(const std::string& path);

// Je slozka pristupna jen uzivateli procesu? POSIX: slozka (ne symlink), zadna prava pro skupinu a
// ostatni a vlastnik je uzivatel procesu; Windows: chraneny ACL, jehoz povolujici zaznamy patri jen
// uzivateli procesu. Symlink na slozku vraci false.
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound (slozka neni), Io (prava nejdou precist).
Result<bool> isPrivateDirectory(const std::string& path);

}  // namespace ithaca::io
