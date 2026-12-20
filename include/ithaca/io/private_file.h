// @component io
// @purpose   Soubor, slozka a zamek jen pro prihlaseneho uzivatele: atomicky zapis souboru s pravy 0600 / ACL jen pro uzivatele, zajisteni soukrome slozky 0700, vynuceni a kontrola prav a vyhradni zamek slozky proti druhemu procesu.
// @depends   core
// @thread    worker
//
// Pro data, ktera nesmi cist jiny ucet stroje (soukrome klice, konfigurace profilu a logy):
//
//   POSIX    slozka s pravy 0700, soubor s pravy 0600 (docasny soubor uz pri vytvoreni + rename,
//            nebo dodatecne zprazeni pres enforcePrivateFile bez nasledovani koncoveho symlinku)
//   Windows  slozka i soubor s chranenym seznamem ACL s jedinym zaznamem: plny pristup pro
//            uzivatele procesu (dedeni z nadrazene slozky vypnute)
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

// Je soubor pristupny jen uzivateli procesu (a neni sam koncovym symlinkem)?
// POSIX: bezny soubor, zadna prava pro skupinu a ostatni (0077 == 0) a vlastnik je uzivatel procesu;
// Windows: chraneny ACL, jehoz povolujici zaznamy patri jen uzivateli procesu.
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound (soubor neni), Io (prava nejdou precist).
Result<bool> isPrivateFile(const std::string& path);

// Zprisni prava existujiciho bezneho souboru tak, aby byl pristupny jen uzivateli procesu
// (POSIX 0600 bez nasledovani koncoveho symlinku, Windows chraneny ACL).
// Vlakno: libovolne mimo audio a GUI. Chyba: InvalidArgument (prazdna cesta, neni bezny soubor),
// NotFound (soubor neni), Io (symlink, cizi vlastnik nebo selhalo nastaveni prav).
Status enforcePrivateFile(const std::string& path);

// Zajisti existenci slozky `path` (vcetne nadrazenych slozek) a nastavi na ni soukroma prava jen
// pro uzivatele procesu (POSIX 0700 bez nasledovani koncoveho symlinku, Windows chraneny ACL s
// dedenim jen pro uzivatele procesu). Existujici slozce s volnejsimi pravy (napr. 0755) prava
// zprisni na 0700.
// Vlakno: libovolne mimo audio a GUI. Chyba: InvalidArgument (prazdna cesta), Io (cesta je soubor
// nebo symlink, cizi vlastnik nebo selhalo zalozeni / nastaveni prav).
Status ensurePrivateDirectory(const std::string& path);

// Je slozka pristupna jen uzivateli procesu (a neni sama koncovym symlinkem)?
// POSIX: slozka, zadna prava pro skupinu a ostatni (0077 == 0) a vlastnik je uzivatel procesu;
// Windows: chraneny ACL jen pro uzivatele procesu.
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound (slozka neni), Io (prava nejdou precist).
Result<bool> isPrivateDirectory(const std::string& path);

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

}  // namespace ithaca::io
