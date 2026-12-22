// @component crypto-tests
// @purpose   Test uloziste duvery systemu pro TLS: soubory CA ve tvaru Androidu, cteni slozky z SSL_CERT_DIR, na Androidu slozka CA systemu.
// @depends   crypto, core
//
// Na Androidu se test pousti rucne na emulatoru (sestaveni pres NDK, adb push, TMPDIR=/data/local/tmp,
// postup v docs/api/crypto.md); pripad "Android najde slozku CA systemu" tam overuje slozku CA systemu
// (Android 14+ APEX Conscrypt, jinak /system/etc/security/cacerts). Kladne overeni skutecneho retezu
// zustava na zkousce ziveho relay.
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/tls.h>

#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

#if !defined(_WIN32) && !defined(__APPLE__)
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <system_error>
#endif

using namespace ithaca;

namespace {

// TESTOVACI koren (tests/fixtures/ap/tls/test-root.pem, O=apssh TEST ONLY). Je primo tady, aby test
// bezel i na zarizeni, kde slozka fixtures neni.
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

// Textovy vypis certifikatu, jaky stoji v souborech CA Androidu (openssl x509 -text) vedle bloku PEM.
const char* const kTextDump =
    "Certificate:\n"
    "    Data:\n"
    "        Version: 3 (0x2)\n"
    "        Subject: O=apssh TEST ONLY, CN=apssh TEST root - NOT FOR PRODUCTION\n"
    "SHA1 Fingerprint=00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00\n";

std::vector<uint8_t> bytesOf(const std::string& text) { return {text.begin(), text.end()}; }

}  // namespace

TEST_CASE("system trust: soubor CA ve tvaru Androidu (PEM a textovy vypis) mbedTLS precte") {
    // Text za blokem PEM i pred nim; mbedTLS hleda zacatek bloku a zbytek preskoci.
    const auto after = crypto::TlsTrust::testRoot(bytesOf(std::string(kTestRootPem) + kTextDump));
    CHECK(after.ok());
    const auto before = crypto::TlsTrust::testRoot(bytesOf(std::string(kTextDump) + kTestRootPem));
    CHECK(before.ok());
    // Kontrola testu: samotny text certifikat neni.
    const auto text_only = crypto::TlsTrust::testRoot(bytesOf(kTextDump));
    CHECK_FALSE(text_only.ok());
}

#if !defined(_WIN32) && !defined(__APPLE__)
namespace {

// Proud, ktery nic neprenese: TlsClient::create na proud nesaha, potrebuje jen ukazatel.
class SilentStream final : public crypto::ByteStream {
public:
    crypto::StreamResult send(crypto::ByteView) override { return {crypto::StreamStatus::WouldBlock, 0}; }
    crypto::StreamResult receive(std::span<uint8_t>) override { return {crypto::StreamStatus::WouldBlock, 0}; }
};

Status createWithSystemTrust() {
    SilentStream stream;
    crypto::TlsClient::Config config{"relay.example.org", crypto::TlsTrust::system(), &stream};
    auto client = crypto::TlsClient::create(config);
    if (!client.ok()) return client.error();
    return okStatus();
}

// Docasna slozka; destruktor ji smaze i s obsahem (i kdyz REQUIRE uprostred testu vyhodi).
class TempDirectory {
public:
    TempDirectory() {
        const char* base = std::getenv("TMPDIR");
        std::string pattern = std::string(base != nullptr && *base != '\0' ? base : "/tmp") + "/ithaca-ca-XXXXXX";
        std::vector<char> buffer(pattern.begin(), pattern.end());
        buffer.push_back('\0');
        REQUIRE_MESSAGE(mkdtemp(buffer.data()) != nullptr, "mkdtemp failed under " << pattern);
        path_ = buffer.data();
    }
    ~TempDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;
    const std::string& path() const { return path_; }

private:
    std::string path_;
};

// Nastavi promennou na dobu rozsahu a pak vrati puvodni hodnotu.
class ScopedEnvironment {
public:
    ScopedEnvironment(const char* name, const char* value) : name_(name) {
        const char* old = std::getenv(name);
        had_ = old != nullptr;
        if (had_) old_ = old;
        if (value != nullptr) setenv(name, value, 1);
        else unsetenv(name);
    }
    ~ScopedEnvironment() {
        if (had_) setenv(name_, old_.c_str(), 1);
        else unsetenv(name_);
    }
    ScopedEnvironment(const ScopedEnvironment&) = delete;
    ScopedEnvironment& operator=(const ScopedEnvironment&) = delete;

private:
    const char* name_;
    bool        had_ = false;
    std::string old_;
};

}  // namespace

#if defined(__ANDROID__)
// Bez promennych SSL_CERT_* se musi najit slozka CA systemu (APEX Conscrypt nebo
// /system/etc/security/cacerts); pred opravou zde TlsClient::create vracel NotFound.
TEST_CASE("system trust: Android najde slozku CA systemu") {
    ScopedEnvironment no_file("SSL_CERT_FILE", nullptr);
    ScopedEnvironment no_directory("SSL_CERT_DIR", nullptr);
    const Status created = createWithSystemTrust();
    CHECK_MESSAGE(created.ok(), errorText(created));
}
#endif

#if defined(__linux__) && !defined(__ANDROID__)
// Linux: vychozi cesty distribuci. Bez balicku ca-certificates (napr. holy kontejner) se pripad
// jen ohlasi a preskoci - to neni chyba knihovny.
TEST_CASE("system trust: Linux najde svazek CA distribuce (kdyz je nainstalovany)") {
    // Jen soubory svazku: holy obraz s openssl bez ca-certificates ma prazdnou slozku /etc/ssl/certs.
    const char* const bundles[] = {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
                                   "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem", "/etc/ssl/ca-bundle.pem",
                                   "/var/lib/ca-certificates/ca-bundle.pem", "/etc/ssl/cert.pem"};
    bool installed = false;
    for (const char* path : bundles) {
        std::error_code ignored;
        if (std::filesystem::exists(path, ignored)) installed = true;
    }
    if (!installed) {
        MESSAGE("no CA bundle installed on this machine - case skipped");
        return;
    }
    ScopedEnvironment no_file("SSL_CERT_FILE", nullptr);
    ScopedEnvironment no_directory("SSL_CERT_DIR", nullptr);
    const Status created = createWithSystemTrust();
    CHECK_MESSAGE(created.ok(), errorText(created));
}
#endif

TEST_CASE("system trust: slozka CA ve tvaru Androidu z SSL_CERT_DIR") {
    const TempDirectory with_ca;
    const TempDirectory empty;
    {
        // jmeno jako na Androidu (<hash>.0)
        std::ofstream out(with_ca.path() + "/5ad8a5d6.0", std::ios::binary);
        out << kTestRootPem << kTextDump;
        REQUIRE(out.good());
    }
    ScopedEnvironment no_file("SSL_CERT_FILE", nullptr);

    SUBCASE("slozka s certifikatem: uloziste se nacte") {
        ScopedEnvironment directory("SSL_CERT_DIR", with_ca.path().c_str());
        const Status created = createWithSystemTrust();
        CHECK_MESSAGE(created.ok(), errorText(created));
    }
    SUBCASE("prazdna slozka: NotFound (promenna ma prednost pred slozkami systemu)") {
        ScopedEnvironment directory("SSL_CERT_DIR", empty.path().c_str());
        const Status created = createWithSystemTrust();
        REQUIRE_FALSE(created.ok());
        CHECK(created.code == ErrorCode::NotFound);
    }
}
#endif
