// @component crypto
// @purpose   Linux, Android a ostatni Unixy: nacteni svazku CA systemu ze souboru (SSL_CERT_FILE, SSL_CERT_DIR, bezne cesty systemu).
// @depends   -
// @thread    any
//
// Kde se hleda (jako OpenSSL a nastroje nad nim):
//   1. SSL_CERT_FILE (soubor PEM) a SSL_CERT_DIR (slozky oddelene dvojteckou) - kdyz je aspon jedna
//      promenna nastavena, vychozi cesty se nectou;
//   2. Linux: prvni existujici soubor z beznych cest distribuci, jinak slozka /etc/ssl/certs;
//   3. Android: prvni slozka, ze ktere se nacte aspon jeden certifikat:
//      /apex/com.android.conscrypt/cacerts (Android 14+, CA aktualizovane modulem Conscrypt),
//      jinak /system/etc/security/cacerts (Android 13 a starsi). Slozky se NESLUCUJI: na Androidu 14+
//      plati jen APEX, stejne jako v Conscrypt (TrustedCertificateStore), aby se nevratily CA, ktere
//      aktualizace odebrala. Soubor v nich je PEM s textovym vypisem certifikatu; mbedTLS text mimo
//      blok PEM preskoci.
//      Na rozdil od Conscrypt se nekontroluje uroven API (APEX plati, kdykoli z ni jde cist).
//      CA, ktere uzivatel v Nastaveni vypnul (/data/misc/user/<n>/cacerts-removed), se vynechaji
//      (ca_directory.cpp, pravidlo Conscrypt). CA pridane uzivatelem se nectou: aplikace jim od
//      Androidu 7 ve vychozim stavu neveri ani v Jave.
// Certifikaty, ktere mbedTLS neumi precist (jiny algoritmus), se preskoci. Vysledek se pamatuje
// po dobu procesu pro kazdou dvojici hodnot promennych zvlast.
#include "psa_support.h"
#include "tls_internal.h"

#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <utility>

#include <sys/stat.h>
#include <unistd.h>

namespace ithaca::crypto::detail {

namespace {

#if defined(__ANDROID__)
// Android nema svazek v jednom souboru, jen slozky s jednim certifikatem na soubor (<hash>.0).
const char* const kBundleDirectories[] = {
    "/apex/com.android.conscrypt/cacerts",   // Android 14+ (modul Conscrypt, aktualizuje se mimo system)
    "/system/etc/security/cacerts",          // Android 13 a starsi
};
const char* const kMissingHint = "; set SSL_CERT_FILE or SSL_CERT_DIR";

// Slozka CA, ktere uzivatel v Nastaveni vypnul (Conscrypt: /data/misc/user/<uzivatel>/cacerts-removed;
// uzivatel Androidu = uid / 100000). Aplikace ji smi cist (skupina everybody, overeno na Androidu 15).
std::string removedDirectory() {
    return "/data/misc/user/" + std::to_string(getuid() / 100000) + "/cacerts-removed";
}
#else
const char* const kBundleFiles[] = {
    "/etc/ssl/certs/ca-certificates.crt",                  // Debian, Ubuntu, Arch, Alpine
    "/etc/pki/tls/certs/ca-bundle.crt",                    // Fedora, RHEL, CentOS
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",   // RHEL (novejsi)
    "/etc/ssl/ca-bundle.pem",                              // openSUSE
    "/var/lib/ca-certificates/ca-bundle.pem",              // openSUSE (novejsi)
    "/etc/ssl/cert.pem",                                   // Alpine, BSD
    "/usr/local/share/certs/ca-root-nss.crt",              // FreeBSD
};
const char* const kBundleDirectories[] = {"/etc/ssl/certs"};
const char* const kMissingHint = "; set SSL_CERT_FILE or install the ca-certificates package";
#endif

bool isFile(const std::string& path) {
    struct stat info {};
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}
bool isDirectory(const std::string& path) {
    struct stat info {};
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

std::string environment(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? value : "";
}

// Prida certifikaty ze souboru / slozky; vraci true, kdyz cteni probehlo (i s preskocenymi kusy).
bool addFile(mbedtls_x509_crt& chain, const std::string& path) {
    return isFile(path) && mbedtls_x509_crt_parse_file(&chain, path.c_str()) >= 0;
}
bool addDirectory(mbedtls_x509_crt& chain, const std::string& path) {
    return isDirectory(path) && mbedtls_x509_crt_parse_path(&chain, path.c_str()) >= 0;
}

}  // namespace

Result<std::shared_ptr<const TlsTrust::Root>> systemRoots() {
    static std::mutex                                                   cache_mutex;
    static std::map<std::string, std::shared_ptr<const TlsTrust::Root>> cache;

    const std::string file = environment("SSL_CERT_FILE");
    const std::string directories = environment("SSL_CERT_DIR");
    const std::string key = file + "\n" + directories;
    std::lock_guard<std::mutex> cache_lock(cache_mutex);
    if (const auto found = cache.find(key); found != cache.end()) return found->second;

    auto        root = std::make_shared<TlsTrust::Root>();
    std::string source;
    bool        usable = false;
    bool        all_disabled = false;   // Android: slozka CA nalezena, ale uzivatel vypnul vsechny
    {
        PsaSession session;
        if (!session.ok()) return session.error();
        if (!file.empty() || !directories.empty()) {
            source = "SSL_CERT_FILE / SSL_CERT_DIR";
            if (!file.empty()) (void)addFile(root->chain, file);
            size_t start = 0;
            while (start <= directories.size() && !directories.empty()) {
                const size_t end = directories.find(':', start);
                const std::string directory = directories.substr(start, end == std::string::npos ? std::string::npos : end - start);
                if (!directory.empty()) (void)addDirectory(root->chain, directory);
                if (end == std::string::npos) break;
                start = end + 1;
            }
        } else {
#if defined(__ANDROID__)
            // Plati prvni slozka, ze ktere jde rozebrat aspon jeden certifikat (i kdyz je uzivatel
            // vsechny vypnul) - dalsi se uz necte, aby se nesmichaly APEX a stara slozka systemu.
            // Prazdna nebo necitelna slozka APEX predava slovo dalsi slozce, jako v Conscrypt.
            const std::string removed = removedDirectory();
            for (const char* candidate : kBundleDirectories) {
                const CaDirectoryCount count = addCaDirectory(root->chain, candidate, removed);
                if (count.parsed != 0) {
                    source = candidate;
                    all_disabled = count.added == 0;
                    break;
                }
            }
#else
            for (const char* candidate : kBundleFiles) {
                if (addFile(root->chain, candidate)) {
                    source = candidate;
                    break;
                }
            }
            // Slozka plati, kdyz z ni prisel aspon jeden certifikat - i kdyz cteni slozky skoncilo
            // chybou v pulce (napr. EACCES u jednoho souboru).
            for (const char* candidate : kBundleDirectories) {
                if (!source.empty()) break;
                (void)addDirectory(root->chain, candidate);
                if (root->chain.version != 0) source = candidate;
            }
#endif
        }
        // Prazdny seznam mbedTLS ma verzi 0 (zadny rozebrany certifikat).
        usable = root->chain.version != 0;
    }
    if (!usable && all_disabled) {
        return makeError(ErrorCode::NotFound, "all system CAs (" + source + ") are disabled in Android settings");
    }
    if (!usable) {
        return makeError(ErrorCode::NotFound,
                         "no system CA bundle with a readable certificate was found" +
                             (source.empty() ? std::string() : " (" + source + ")") + kMissingHint);
    }
    std::shared_ptr<const TlsTrust::Root> shared = std::move(root);
    cache.emplace(key, shared);
    return shared;
}

}  // namespace ithaca::crypto::detail
