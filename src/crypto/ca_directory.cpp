// @component crypto
// @purpose   Nacteni slozky CA ve tvaru Androidu (<hash>.<n>, jeden certifikat na soubor) s vynechanim CA, ktere uzivatel vypnul (slozka cacerts-removed).
// @depends   -
// @thread    any (volajici drzi zamek komponenty - PsaSession)
//
// Pravidlo vypnute CA je stejne jako v Conscrypt (TrustedCertificateStore.isDeletedSystemCertificate):
// certifikat ze slozky systemu je vypnuty, kdyz ve slozce `removed` lezi soubor <hash>.<i> (tentyz
// <hash>, i = 0, 1, ... dokud soubor existuje) se shodnym certifikatem (bajty DER). Jen shoda jmena
// nestaci. Necitelna nebo chybejici slozka `removed` = nic neni vypnute.
#include "tls_internal.h"

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <dirent.h>
#include <sys/stat.h>

namespace ithaca::crypto::detail {

namespace {

bool isRegularFile(const std::string& path) {
    struct stat info {};
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

// Rozebrane certifikaty jednoho souboru; prazdny seznam, kdyz soubor nejde precist.
class ParsedFile {
public:
    explicit ParsedFile(const std::string& path) {
        mbedtls_x509_crt_init(&chain_);
        (void)mbedtls_x509_crt_parse_file(&chain_, path.c_str());
    }
    ~ParsedFile() { mbedtls_x509_crt_free(&chain_); }
    ParsedFile(const ParsedFile&) = delete;
    ParsedFile& operator=(const ParsedFile&) = delete;

    // Prazdny seznam mbedTLS ma verzi 0 (zadny rozebrany certifikat).
    const mbedtls_x509_crt* first() const { return chain_.version != 0 ? &chain_ : nullptr; }

private:
    mbedtls_x509_crt chain_;
};

bool sameDer(const mbedtls_x509_crt& a, const mbedtls_x509_crt& b) {
    return a.raw.len == b.raw.len && std::memcmp(a.raw.p, b.raw.p, a.raw.len) == 0;
}

// Je certifikat vypnuty? Hleda <hash>.0, <hash>.1 ... ve slozce `removed`, dokud soubor existuje
// (mezera v cislovani = konec, necitelny soubor se preskoci - jako Conscrypt). <hash> se bere ze jmena
// souboru ve slozce systemu, ne z predmetu certifikatu: tam je jmeno podle predmetu uz z konstrukce.
bool isRemoved(const mbedtls_x509_crt& certificate, const std::string& file_name, const std::string& removed) {
    if (removed.empty()) return false;
    const size_t dot = file_name.rfind('.');
    if (dot == std::string::npos || dot == 0) return false;
    const std::string hash = file_name.substr(0, dot);
    // Strop jen proti zacykleni na podivne slozce; Android pouziva jednotky souboru na jeden hash.
    for (int index = 0; index < 1000; ++index) {
        const std::string candidate = removed + "/" + hash + "." + std::to_string(index);
        if (!isRegularFile(candidate)) return false;
        const ParsedFile parsed(candidate);
        for (const mbedtls_x509_crt* entry = parsed.first(); entry != nullptr; entry = entry->next) {
            if (entry->raw.len != 0 && sameDer(*entry, certificate)) return true;
        }
    }
    return false;
}

}  // namespace

CaDirectoryCount addCaDirectory(mbedtls_x509_crt& chain, const std::string& directory, const std::string& removed) {
    CaDirectoryCount count;
    std::vector<std::string> names;
    {
        const std::unique_ptr<DIR, int (*)(DIR*)> handle(opendir(directory.c_str()), &closedir);
        if (handle == nullptr) return count;
        while (const dirent* entry = readdir(handle.get())) {
            if (entry->d_name[0] == '.') continue;
            names.emplace_back(entry->d_name);
        }
    }

    for (const std::string& name : names) {
        const std::string path = directory + "/" + name;
        if (!isRegularFile(path)) continue;
        const ParsedFile parsed(path);
        for (const mbedtls_x509_crt* entry = parsed.first(); entry != nullptr; entry = entry->next) {
            if (entry->raw.len == 0) continue;
            ++count.parsed;
            if (isRemoved(*entry, name, removed)) continue;
            if (mbedtls_x509_crt_parse_der(&chain, entry->raw.p, entry->raw.len) == 0) ++count.added;
        }
    }
    return count;
}

}  // namespace ithaca::crypto::detail
