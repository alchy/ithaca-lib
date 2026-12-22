// @component crypto-tests
// @purpose   Test vnitrni funkce addCaDirectory: slozka CA ve tvaru Androidu a vynechani CA vypnutych uzivatelem (cacerts-removed).
// @depends   crypto
//
// Vnitrni test (vklada src/crypto/tls_internal.h a mbedTLS), proto neni v globu test_*.cpp a preklada
// se jen mimo Windows (tests/crypto/CMakeLists.txt). Bezi na macOS, Linuxu i Androidu.
#include <doctest.h>

#include "psa_support.h"
#include "tls_internal.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include <stdlib.h>
#include <unistd.h>

using namespace ithaca::crypto;

namespace {

// TESTOVACI koreny (tests/fixtures/ap/tls/test-root.pem a other-root.pem, O=apssh TEST ONLY).
const char* const kTestRootPem =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIB+TCCAZ+gAwIBAgIUdphRiDs45dTZPPCEpfxpLBB6qzEwCgYIKoZIzj0EAwIw\n"
    "STEYMBYGA1UECgwPYXBzc2ggVEVTVCBPTkxZMS0wKwYDVQQDDCRhcHNzaCBURVNU\n"
    "IHJvb3QgLSBOT1QgRk9SIFBST0RVQ1RJT04wIBcNMjYxMjEzMDkwNzI2WhgPMjEy\n"
    "NjExMTkwOTA3MjZaMEkxGDAWBgNVBAoMD2Fwc3NoIFRFU1QgT05MWTEtMCsGA1UE\n"
    "AwwkYXBzc2ggVEVTVCByb290IC0gTk9UIEZPUiBQUk9EVUNUSU9OMFkwEwYHKoZI\n"
    "zj0CAQYIKoZIzj0DAQcDQgAEsi3AyVSXvnEYcvDnSJaU2F9e63uzI1Inf9Q5zMyT\n"
    "dFbxm3B+VGTmfiznlV9qxxzWjWydTRmWVKdrA4o0w8NZ/qNjMGEwHQYDVR0OBBYE\n"
    "FKf/99E3H4mgrjbtd7BOAc0INOlnMB8GA1UdIwQYMBaAFKf/99E3H4mgrjbtd7BO\n"
    "Ac0INOlnMA8GA1UdEwEB/wQFMAMBAf8wDgYDVR0PAQH/BAQDAgEGMAoGCCqGSM49\n"
    "BAMCA0gAMEUCICGqLEtbqMtAmNclr1Aop09PGzT7nX+b0CyOKXnINdwZAiEAgIzy\n"
    "qme2JErmjcrC7+9iUpo285LYs+paLr8Z5inI/Lo=\n"
    "-----END CERTIFICATE-----\n";
const char* const kOtherRootPem =
    "-----BEGIN CERTIFICATE-----\n"
    "MIICBDCCAaugAwIBAgIUSHsT3JVjnSXzwbt9Rlflh0nZiQkwCgYIKoZIzj0EAwIw\n"
    "TzEYMBYGA1UECgwPYXBzc2ggVEVTVCBPTkxZMTMwMQYDVQQDDCphcHNzaCBURVNU\n"
    "IG90aGVyIHJvb3QgLSBOT1QgRk9SIFBST0RVQ1RJT04wIBcNMjYxMjEzMDkwNzI2\n"
    "WhgPMjEyNjExMTkwOTA3MjZaME8xGDAWBgNVBAoMD2Fwc3NoIFRFU1QgT05MWTEz\n"
    "MDEGA1UEAwwqYXBzc2ggVEVTVCBvdGhlciByb290IC0gTk9UIEZPUiBQUk9EVUNU\n"
    "SU9OMFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEPRwYfN/5HgHGRvq8BLD8FZx0\n"
    "mlpU1hQIcw5Ex/+RQtCENB3Q8uWryfDhSV2sr5bKu5GDMbPmEtimD29cDcakjKNj\n"
    "MGEwHQYDVR0OBBYEFG3fMyX5v2rxAbEqs1aaUCbc/YP+MB8GA1UdIwQYMBaAFG3f\n"
    "MyX5v2rxAbEqs1aaUCbc/YP+MA8GA1UdEwEB/wQFMAMBAf8wDgYDVR0PAQH/BAQD\n"
    "AgEGMAoGCCqGSM49BAMCA0cAMEQCIQCv7ZSiOOYddeasXS6QO5JG8jISGxvo6RNi\n"
    "QOB2maUJXwIfJzv14Z303WbOXihX3/bu2/IXJ0WztjrWZdRVJAH94g==\n"
    "-----END CERTIFICATE-----\n";
const char* const kTextDump = "Certificate:\n    Data:\n        Version: 3 (0x2)\n";

// Docasna slozka se dvema podslozkami (system, removed); destruktor ji smaze i s obsahem.
class Fixture {
public:
    Fixture() {
        const char* base = std::getenv("TMPDIR");
        std::string pattern = std::string(base != nullptr && *base != '\0' ? base : "/tmp") + "/ithaca-cadir-XXXXXX";
        std::vector<char> buffer(pattern.begin(), pattern.end());
        buffer.push_back('\0');
        REQUIRE_MESSAGE(mkdtemp(buffer.data()) != nullptr, "mkdtemp failed under " << pattern);
        root_ = buffer.data();
        std::filesystem::create_directory(system());
        std::filesystem::create_directory(removed());
    }
    ~Fixture() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    std::string system() const { return root_ + "/system"; }
    std::string removed() const { return root_ + "/removed"; }

    static void write(const std::string& path, const std::string& text) {
        std::ofstream out(path, std::ios::binary);
        out << text;
        REQUIRE(out.good());
    }

private:
    std::string root_;
};

// Vysledek nacteni: pocty a zda retez obsahuje danou CA (podle bajtu DER).
struct Loaded {
    detail::CaDirectoryCount count;
    bool                     has_test_root = false;
    bool                     has_other_root = false;
};

bool chainHas(const mbedtls_x509_crt& chain, const char* pem) {
    mbedtls_x509_crt wanted;
    mbedtls_x509_crt_init(&wanted);
    const int parsed = mbedtls_x509_crt_parse(&wanted, reinterpret_cast<const unsigned char*>(pem), std::strlen(pem) + 1);
    bool found = false;
    if (parsed == 0) {
        for (const mbedtls_x509_crt* entry = &chain; entry != nullptr && entry->version != 0; entry = entry->next) {
            if (entry->raw.len == wanted.raw.len && std::memcmp(entry->raw.p, wanted.raw.p, entry->raw.len) == 0) found = true;
        }
    }
    mbedtls_x509_crt_free(&wanted);
    return found;
}

Loaded load(const std::string& directory, const std::string& removed) {
    detail::PsaSession session;
    REQUIRE(session.ok());
    mbedtls_x509_crt chain;
    mbedtls_x509_crt_init(&chain);
    Loaded result;
    result.count = detail::addCaDirectory(chain, directory, removed);
    result.has_test_root = chainHas(chain, kTestRootPem);
    result.has_other_root = chainHas(chain, kOtherRootPem);
    mbedtls_x509_crt_free(&chain);
    return result;
}

}  // namespace

TEST_CASE("addCaDirectory: slozka ve tvaru Androidu bez vypnutych CA") {
    Fixture fixture;
    Fixture::write(fixture.system() + "/aaaaaaaa.0", std::string(kTestRootPem) + kTextDump);
    Fixture::write(fixture.system() + "/bbbbbbbb.0", std::string(kTextDump) + kOtherRootPem);
    Fixture::write(fixture.system() + "/cccccccc.0", "neni certifikat\n");

    SUBCASE("prazdna slozka removed") {
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.parsed == 2);
        CHECK(loaded.count.added == 2);
        CHECK(loaded.has_test_root);
        CHECK(loaded.has_other_root);
    }
    SUBCASE("bez slozky removed (prazdna cesta i neexistujici slozka)") {
        CHECK(load(fixture.system(), "").count.added == 2);
        CHECK(load(fixture.system(), fixture.removed() + "/neni").count.added == 2);
    }
    SUBCASE("neexistujici slozka systemu: nic") {
        const Loaded loaded = load(fixture.system() + "/neni", fixture.removed());
        CHECK(loaded.count.parsed == 0);
        CHECK(loaded.count.added == 0);
    }
}

TEST_CASE("addCaDirectory: CA vypnuta uzivatelem se vynecha (shoda obsahu, ne jen jmena)") {
    Fixture fixture;
    Fixture::write(fixture.system() + "/aaaaaaaa.0", std::string(kTestRootPem) + kTextDump);
    Fixture::write(fixture.system() + "/bbbbbbbb.0", std::string(kOtherRootPem) + kTextDump);

    SUBCASE("vypnuta CA pod stejnym jmenem") {
        Fixture::write(fixture.removed() + "/aaaaaaaa.0", kTestRootPem);
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.parsed == 2);
        CHECK(loaded.count.added == 1);
        CHECK_FALSE(loaded.has_test_root);
        CHECK(loaded.has_other_root);
    }
    SUBCASE("stejne jmeno, jiny certifikat: nevynechava se") {
        Fixture::write(fixture.removed() + "/aaaaaaaa.0", kOtherRootPem);
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.added == 2);
        CHECK(loaded.has_test_root);
    }
    SUBCASE("vypnuta CA pod dalsim indexem tehoz hashe (<hash>.1)") {
        Fixture::write(fixture.removed() + "/aaaaaaaa.0", kOtherRootPem);
        Fixture::write(fixture.removed() + "/aaaaaaaa.1", kTestRootPem);
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.added == 1);
        CHECK_FALSE(loaded.has_test_root);
        CHECK(loaded.has_other_root);
    }
    SUBCASE("mezera v cislovani: jen <hash>.1 bez <hash>.0 se nehleda (jako Conscrypt)") {
        Fixture::write(fixture.removed() + "/aaaaaaaa.1", kTestRootPem);
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.added == 2);
        CHECK(loaded.has_test_root);
    }
    SUBCASE("necitelny <hash>.0 se preskoci a hleda se dal (<hash>.1)") {
        Fixture::write(fixture.removed() + "/aaaaaaaa.0", "neni certifikat\n");
        Fixture::write(fixture.removed() + "/aaaaaaaa.1", kTestRootPem);
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.added == 1);
        CHECK_FALSE(loaded.has_test_root);
    }
    SUBCASE("vsechny CA vypnute: rozebrane 2, pridane 0") {
        Fixture::write(fixture.removed() + "/aaaaaaaa.0", kTestRootPem);
        Fixture::write(fixture.removed() + "/bbbbbbbb.0", kOtherRootPem);
        const Loaded loaded = load(fixture.system(), fixture.removed());
        CHECK(loaded.count.parsed == 2);
        CHECK(loaded.count.added == 0);
    }
}
