// @component crypto
// @purpose   Linux a ostatni Unixy: nacteni svazku CA systemu ze souboru (SSL_CERT_FILE, SSL_CERT_DIR, bezne cesty distribuci).
// @depends   -
// @thread    any
//
// Kde se hleda (jako OpenSSL a nastroje nad nim):
//   1. SSL_CERT_FILE (soubor PEM) a SSL_CERT_DIR (slozky oddelene dvojteckou) - kdyz je aspon jedna
//      promenna nastavena, vychozi cesty se nectou;
//   2. jinak prvni existujici soubor z beznych cest distribuci;
//   3. jinak slozka /etc/ssl/certs.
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

namespace ithaca::crypto::detail {

namespace {

const char* const kBundleFiles[] = {
    "/etc/ssl/certs/ca-certificates.crt",                  // Debian, Ubuntu, Arch, Alpine
    "/etc/pki/tls/certs/ca-bundle.crt",                    // Fedora, RHEL, CentOS
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",   // RHEL (novejsi)
    "/etc/ssl/ca-bundle.pem",                              // openSUSE
    "/var/lib/ca-certificates/ca-bundle.pem",              // openSUSE (novejsi)
    "/etc/ssl/cert.pem",                                   // Alpine, BSD
    "/usr/local/share/certs/ca-root-nss.crt",              // FreeBSD
};
const char* const kBundleDirectory = "/etc/ssl/certs";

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
            for (const char* candidate : kBundleFiles) {
                if (addFile(root->chain, candidate)) {
                    source = candidate;
                    break;
                }
            }
            if (source.empty() && addDirectory(root->chain, kBundleDirectory)) source = kBundleDirectory;
        }
        // Prazdny seznam mbedTLS ma verzi 0 (zadny rozebrany certifikat).
        usable = root->chain.version != 0;
    }
    if (!usable) {
        return makeError(ErrorCode::NotFound,
                         "no system CA bundle with a readable certificate was found" +
                             (source.empty() ? std::string() : " (" + source + ")") +
                             "; set SSL_CERT_FILE or install the ca-certificates package");
    }
    std::shared_ptr<const TlsTrust::Root> shared = std::move(root);
    cache.emplace(key, shared);
    return shared;
}

}  // namespace ithaca::crypto::detail
