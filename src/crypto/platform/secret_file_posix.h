// @component crypto_platform
// @purpose   Soubor s tajemstvim ve slozce jen pro uzivatele (POSIX): atomicky zapis bez prepisu i s prepisem, fail-closed cteni (symlink, cizi vlastnik, volna prava = odmitnuti) a smazani s prepisem nulami.
// @depends   core, crypto
// @thread    any
//
// Doplnek add/linux-keys: zaklad souborove zalohy na Linuxu ("linux_file"), kdyz neni Secret Service.
// Platformove nezavisly POSIX kod (preklada se i na macOS, kde ho overuji testy). Pravidla:
//   - slozka: otevre se bez nasledovani odkazu (O_DIRECTORY | O_NOFOLLOW), musi patrit efektivnimu
//     uzivateli procesu a nemit zadna prava pro skupinu a ostatni (mode & 077 == 0);
//   - soubor se cte jen pres popisovac otevreny relativne ke slozce (openat, O_NOFOLLOW): bezny soubor
//     (S_ISREG), vlastnik = efektivni uzivatel, mode & 077 == 0. Jinak VerificationFailed;
//   - zapis: jedinecny docasny soubor (O_CREAT | O_EXCL, prava 0600) -> zapis -> fsync -> link (bez
//     prepisu) nebo rename (s prepisem) -> fsync slozky. Ctenar vidi stary soubor, nebo cely novy;
//   - smazani: prepis nulami, fsync, unlink, fsync slozky. Odkaz ani cizi soubor se nemaze (Io).
// Prava chrani jen pred jinymi ucty; pred spravcem stroje ani pred programem pod stejnym uctem ne.
// Odkazy ve slozkach NAD posledni slozkou cesty se nehlidaji (stejne jako io::readPrivateFile).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <string>

namespace ithaca::crypto::platform::secret_file {

// Je slozka soukroma? ok; NotFound (neni); VerificationFailed (odkaz, neni slozka, cizi vlastnik,
// volna prava); Io (nejde otevrit z jineho duvodu).
Status checkPrivateDirectory(const std::string& dir);

// Zapise soubor `name` ve slozce `dir`, jen kdyz zatim neexistuje: true = zapsano, false = uz existoval
// (obsah beze zmeny, docasny soubor smazan). Chyba: InvalidArgument (jmeno s '/' nebo prazdne), chyby
// checkPrivateDirectory, Io. Chyba vzdy znamena "cil nezapsan": jakmile je cil na miste, vrati se true,
// i kdyz selze uklid docasneho jmena nebo fsync slozky (zbytek uklidi remove()).
Result<bool> createExclusive(const std::string& dir, const std::string& name, ByteView data);

// Zapise soubor `name` ve slozce `dir`; existujici atomicky nahradi. Chyby jako createExclusive (chyba =
// stary obsah plati). Stary obsah zanikne bez prepisu nulami.
Status replace(const std::string& dir, const std::string& name, ByteView data);

// Precte soubor `name` ze slozky `dir` (nejvys max_bytes). Chyba: NotFound (slozka nebo soubor neni),
// VerificationFailed (slozka nebo soubor neprojde kontrolou vyse), Format (vetsi nez max_bytes), Io.
Result<SecretBytes> read(const std::string& dir, const std::string& name, size_t max_bytes);

// Prepise soubor nulami, zapise na disk a smaze ho. Neexistujici slozka nebo soubor neni chyba.
// Chyba: VerificationFailed (slozka neprojde kontrolou), Io (odkaz, neni bezny soubor, cizi vlastnik,
// prepis nebo smazani selhalo). Kdyz selze prepis, soubor se presto smaze a vrati se Io. Soubor s vice
// odkazy (hardlink) se jen odpoji, bez prepisu. Smaze i docasne soubory "<name>.tmp.<16 hex>" po padu
// zapisu (volajici musi drzet zamek, ktery soubezny zapis vylouci).
Status remove(const std::string& dir, const std::string& name);

}  // namespace ithaca::crypto::platform::secret_file
