// @component crypto
// @purpose   Vnitrni typy klienta TLS: rozebrane koreny duvery (mbedTLS) a overeni retezu ulozistem systemu.
// @depends   core
// @thread    any
//
// Vnitrni hlavicka (neni v include/). Kazdy system ma jednu jednotku:
//   Windows  system_trust_windows.cpp  verifyChainWithSystem (CryptoAPI)
//   macOS    system_trust_macos.cpp    verifyChainWithSystem (Security.framework)
//   jinde    system_trust_files.cpp    systemRoots (CA ze souboru nebo slozky - Linux, Android;
//                                      retez overi mbedTLS)
//   mimo Windows  ca_directory.cpp     addCaDirectory (slozka CA Androidu bez CA vypnutych uzivatelem)
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/tls.h>

#include <mbedtls/x509_crt.h>

#include <memory>
#include <string>
#include <vector>

namespace ithaca::crypto {

// Koreny duvery rozebrane mbedTLS. Vznik, plneni i zanik jdou pod zamkem komponenty (PsaSession),
// ktery si bere konstruktor volajiciho, ne tato struktura.
struct TlsTrust::Root {
    mbedtls_x509_crt chain;

    Root() { mbedtls_x509_crt_init(&chain); }
    ~Root();   // bere zamek komponenty - nevolat pod drzenym zamkem
    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
};

namespace detail {

#if defined(_WIN32) || defined(__APPLE__)
// Posoudi retez serveru ulozistem duvery systemu s politikou SSL pro dane jmeno. `chain[0]` je
// certifikat serveru, dalsi polozky jsou certifikaty, ktere server poslal (DER). Vola se BEZ zamku
// komponenty (smi trvat a sahat na sit: doplneni korenu, AIA).
// Chyba: VerificationFailed (retez nebo jmeno neprosly; text rika proc), Internal.
Status verifyChainWithSystem(const std::vector<ByteView>& chain, const std::string& server_name);
#else
// Svazek CA systemu: SSL_CERT_FILE / SSL_CERT_DIR, jinak bezne cesty distribuci (Android: slozka
// CA modulu Conscrypt, jinak /system/etc/security/cacerts). Vysledek se
// pamatuje po dobu procesu (zvlast pro kazdou dvojici hodnot promennych). Vola se BEZ zamku.
// Chyba: NotFound (zadny svazek nenalezen nebo v nem neni zadny citelny certifikat).
Result<std::shared_ptr<const TlsTrust::Root>> systemRoots();
#endif

#if !defined(_WIN32)
// Kolik certifikatu slozka dala: `parsed` = rozebranych (vcetne vypnutych), `added` = pridanych.
struct CaDirectoryCount {
    size_t parsed = 0;
    size_t added = 0;
};

// Prida do `chain` certifikaty ze slozky ve tvaru Androidu (soubory <hash>.<n>, PEM nebo DER) a vynecha
// certifikaty, ktere lezi i ve slozce `removed` (CA vypnute uzivatelem; pravidlo Conscrypt, viz
// ca_directory.cpp). Prazdne `removed` = nic se nevynechava. Necitelne soubory a slozky se preskoci.
// Vola se POD zamkem komponenty (PsaSession). Pouziva system_trust_files.cpp na Androidu.
CaDirectoryCount addCaDirectory(mbedtls_x509_crt& chain, const std::string& directory, const std::string& removed);
#endif

}  // namespace detail
}  // namespace ithaca::crypto
