// @component io
// @purpose   Soubor, slozka a zamek jen pro prihlaseneho uzivatele: atomicky zapis s pravy 0600 / ACL jen pro uzivatele, soukroma slozka 0700 / ACL, cteni jen soukromeho souboru, prepsani a smazani, kontrola prav a vyhradni zamek slozky.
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
#include <vector>

namespace ithaca::io {

// Atomicky zapise soubor (cesta UTF-8), ktery smi cist a psat jen uzivatel procesu.
// Vlakno: libovolne mimo audio a GUI. Chyba: Io (docasny soubor nejde vytvorit, zapis nebo
// zamena selhala, prava nejdou nastavit); cil zustane beze zmeny.
Status writePrivateFile(const std::string& path, std::span<const uint8_t> data);

// Je soubor pristupny jen uzivateli procesu? POSIX: zadna prava pro skupinu a ostatni a vlastnik
// je uzivatel procesu; Windows: vlastnik je uzivatel procesu nebo skupina Administrators (tak zaklada
// soubory spravce se zvysenymi pravy; spravce ACL obejde tak jako tak) a chraneny ACL, jehoz
// povolujici zaznamy patri jen uzivateli procesu a aspon jeden tam je (prazdny ACL = false).
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound (soubor neni), Io (prava nejdou precist).
Result<bool> isPrivateFile(const std::string& path);

// --- Doplnky: cteni soukromeho souboru a jeho prepsani se smazanim -----------------------------

// Precte cely soukromy soubor (cesta UTF-8) - protejsek writePrivateFile. Kontrola je FAIL-CLOSED a
// dela se na otevrenem souboru (ne na ceste), takze ji nejde obejit zamenou souboru mezi kontrolou
// a ctenim:
//   POSIX    open(O_NOFOLLOW | O_NONBLOCK) - symbolicky odkaz v poslednim clanku cesty se odmitne
//            (odkazy ve slozkach nad nim se nehlidaji), fstat: bezny soubor, vlastnik = efektivni
//            uzivatel procesu, zadna prava pro skupinu a ostatni (mode & 077 == 0)
//   Windows  CreateFileW bez nasledovani reparse pointu (odkaz se odmitne), bezny soubor na disku,
//            chraneny ACL, jehoz povolujici zaznamy patri jen uzivateli procesu (jako isPrivateFile)
// `max_size` je horni mez obsahu; vetsi soubor (i ten, ktery behem cteni naroste) je chyba.
// Vraceny vektor se pri zaniku nenuluje - pro tajemstvi pouzij readPrivateFileInto.
// Vlakno: libovolne mimo audio a GUI.
// Chyba: NotFound (soubor neni - napr. klic se ma vygenerovat), Format (obsah nad max_size),
// Io (odkaz, neni bezny soubor, ciziho vlastnika nebo prilis siroka prava, cteni selhalo).
Result<std::vector<uint8_t>> readPrivateFile(const std::string& path, size_t max_size);

// Totez do pameti volajiciho (napr. crypto::SecretBytes::mutableView()); horni mez je
// buffer.size(). Vraci pocet prectenych bajtu. Pri chybe muze byt buffer castecne prepsany.
// Vlakno a chyby jako readPrivateFile.
Result<size_t> readPrivateFileInto(const std::string& path, std::span<uint8_t> buffer);

// Prepise obsah souboru nulami, zapise ho na disk (fsync / FlushFileBuffers) a soubor smaze.
// Pravidla:
//   - symbolicky odkaz (reparse point) ani jiny nez bezny soubor se NENASLEDUJE ani nemaze -
//     cil odkazu zustane netknuty, vrati se chyba Io,
//   - kdyz prepis selze (napr. soubor bez prava zapisu), soubor se presto smaze a vrati se
//     prvni chyba (Io); kdyz selze i smazani, text chyby nese obe,
//   - chybejici soubor = NotFound (pri mazani "vseho" ho volajici bere jako hotovo).
// POZOR: na SSD, v souborovych systemech s kopirovanim pri zapisu (APFS, Btrfs, ZFS), v zurnalu
// a v zalohach (Time Machine, stiny svazku) muze stary obsah fyzicky zustat. Funkce je jen
// pojistka navic; skutecnou ochranou je sifrovani dat a zniceni klice.
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound, Io.
Status shredFile(const std::string& path);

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
//            uzivatele procesu, dedeny do vnorenych souboru a slozek. Existujici slozka s volnejsimi
//            pravy: kazdy vnoreny soubor a slozka dostane chraneny ACL jen pro uzivatele (jako od
//            writePrivateFile; soubory pak projdou readPrivateFile); pruchod jde pres popisovace, ne
//            podle jmen. Odkaz nebo reparse point, soubor s vice jmeny nebo cizi vlastnik ve strome =
//            Io a slozka sama se nezprisni (opakovane volani to zkusi znovu). Uz soukroma slozka
//            (vcetne dedeni zaznamu do souboru a slozek) se neprochazi.
// Idempotentni: opakovane volani na soukromou slozku nic nemeni (ACL se neprepisuje).
// Vlakno: libovolne mimo audio a GUI. Chyba: InvalidArgument (prazdna cesta), Io (cesta je soubor
// nebo symlink, slozka patri jinemu uzivateli, zalozeni nebo nastaveni prav selhalo).
Status ensurePrivateDirectory(const std::string& path);

// Je slozka pristupna jen uzivateli procesu? POSIX: slozka (ne symlink), zadna prava pro skupinu a
// ostatni a vlastnik je uzivatel procesu; Windows: vlastnik jako u isPrivateFile a chraneny ACL,
// jehoz povolujici zaznamy patri jen uzivateli procesu. Symlink na slozku vraci false.
// Vlakno: libovolne mimo audio a GUI. Chyba: NotFound (slozka neni), Io (prava nejdou precist).
Result<bool> isPrivateDirectory(const std::string& path);

}  // namespace ithaca::io
