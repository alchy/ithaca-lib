// @component crypto
// @purpose   Argon2id (RFC 9106, verze 0x13): odvozeni klice z hesla nebo PINu s volitelnym tajemstvim a pridruzenymi daty.
// @depends   core
// @thread    worker
//
// Obalka nad referencni implementaci Argon2 (3rd-party/argon2; mbedTLS Argon2 nema), prelozenou
// bez vlaken: drahy (parallelism) se pocitaji po sobe na vlakne volajiciho, vysledek je stejny
// jako s vlakny. Komponenta tak nezaklada vlakna. Volani NENI pod zamkem komponenty (PSA se
// nepouziva), takze dlouhy vypocet neblokuje ostatni funkce crypto.
//
// Vlakno: CPU a pamet narocne (64 MiB = desitky az stovky ms) - nikdy na GUI ani audio vlakne.
// Pracovni pamet ma `memory_kib` KiB, alokuje se na kazde volani a po vypoctu se vynuluje.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>

namespace ithaca::crypto {

// Parametry Argon2id (RFC 9106, kap. 3.1). Volba hodnot je na volajicim (RFC 9106, kap. 4:
// napr. 64 MiB / 3 pruchody / 4 drahy, nebo 2 GiB / 1 / 4).
struct Argon2Params {
    uint32_t memory_kib = 65536;   // m: pamet v KiB; nejmene 8 * parallelism
    uint32_t iterations = 3;       // t: pocet pruchodu, nejmene 1
    uint32_t parallelism = 4;      // p: pocet drah, 1 az kArgon2MaxParallelism
};

// Meze, ktere knihovna prijme (hlida je pred alokaci). Horni mez pameti chrani pred hodnotou
// z poskozeneho nebo podvrzeneho souboru; aplikace si muze dat vlastni, prisnejsi.
inline constexpr uint32_t kArgon2MaxMemoryKib = 4u * 1024u * 1024u;   // 4 GiB
inline constexpr uint32_t kArgon2MaxIterations = 1024;
inline constexpr uint32_t kArgon2MaxParallelism = 255;
inline constexpr size_t   kArgon2MinSaltSize = 8;       // RFC 9106: doporuceno 16 B
inline constexpr size_t   kArgon2MinOutputSize = 4;
inline constexpr size_t   kArgon2MaxOutputSize = 1024;

// Argon2id(heslo, sul) -> `output_size` bajtu klice. Heslo smi byt prazdne.
// Chyba: InvalidArgument (parametry mimo meze, sul kratsi nez 8 B, output_size mimo 4-1024),
// Internal (nedostatek pameti pro `memory_kib` nebo selhani ciziho kodu).
Result<SecretBytes> argon2id(const SecretBytes& password, ByteView salt, const Argon2Params& params,
                             size_t output_size);

// Totez s tajemstvim K (pepper, napr. klic z cipu) a pridruzenymi daty X (RFC 9106, kap. 3.1;
// tvar oficialniho testovaciho vektoru kap. 5.3). Prazdne `secret` i `associated_data` = argon2id().
// Chyba: jako argon2id(); InvalidArgument i pro tajemstvi nebo data delsi nez 2^32 - 1 B.
Result<SecretBytes> argon2idWithSecret(const SecretBytes& password, ByteView salt, const SecretBytes& secret,
                                       ByteView associated_data, const Argon2Params& params, size_t output_size);

// Overi parametry nactene z ulozeneho zaznamu (napr. overovac PINu) proti mezim aplikace PRED
// volanim argon2id: kazde pole musi lezet v <minimum, maximum> a parametry musi projit i mezemi
// knihovny. Chrani pred podvrzenym nebo poskozenym zaznamem (4 GiB alokace = DoS; snizene
// minimum = levnejsi utok hrubou silou na offline kopii).
// Chyba: InvalidArgument (pole mimo meze aplikace nebo knihovny, minimum > maximum).
Status validateArgon2Params(const Argon2Params& params, const Argon2Params& minimum, const Argon2Params& maximum);

}  // namespace ithaca::crypto
