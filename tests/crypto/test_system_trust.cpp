// @component crypto-tests
// @purpose   Test uloziste duvery systemu pro TLS: uloziste existuje, soubory CA ve tvaru Androidu, cteni slozky z SSL_CERT_DIR.
// @depends   crypto, core
//
// Na Androidu se test pousti rucne na emulatoru (sestaveni pres NDK, adb push, TMPDIR=/data/local/tmp);
// prvni pripad tam overuje, ze se najde slozka CA systemu (Android 14+ APEX Conscrypt, jinak
// /system/etc/security/cacerts). Kladne overeni skutecneho retezu zustava na zkousce ziveho relay.
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/tls.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string>
#include <vector>

#if !defined(_WIN32) && !defined(__APPLE__)
#include <unistd.h>

#include <fstream>
#endif

using namespace ithaca;

namespace {

// TESTOVACI koren (tests/fixtures/ap/tls/test-root.pem, O=ap TEST ONLY). Je primo tady, aby test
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
    "        Subject: O=ap TEST ONLY, CN=ap TEST root - NOT FOR PRODUCTION\n"
    "SHA1 Fingerprint=00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00\n";

std::vector<uint8_t> bytesOf(const std::string& text) { return {text.begin(), text.end()}; }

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

}  // namespace

// Na Linuxu zavisi na balicku ca-certificates (stroj testu ho mit nemusi), proto jen jinde.
#if !defined(__linux__) || defined(__ANDROID__)
TEST_CASE("system trust: uloziste systemu existuje (macOS, Windows, Android)") {
    const Status created = createWithSystemTrust();
    CHECK_MESSAGE(created.ok(), errorText(created));
}
#endif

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

std::string makeTempDirectory() {
    const char* base = std::getenv("TMPDIR");
    std::string pattern = std::string(base != nullptr && *base != '\0' ? base : "/tmp") + "/ithaca-ca-XXXXXX";
    std::vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');
    REQUIRE_MESSAGE(mkdtemp(buffer.data()) != nullptr, "mkdtemp failed under " << pattern);
    return buffer.data();
}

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

TEST_CASE("system trust: slozka CA ve tvaru Androidu z SSL_CERT_DIR") {
    const std::string with_ca = makeTempDirectory();
    const std::string empty = makeTempDirectory();
    const std::string ca_file = with_ca + "/5ad8a5d6.0";   // jmeno jako na Androidu (<hash>.0)
    {
        std::ofstream out(ca_file, std::ios::binary);
        out << kTestRootPem << kTextDump;
        REQUIRE(out.good());
    }
    ScopedEnvironment no_file("SSL_CERT_FILE", nullptr);

    SUBCASE("slozka s certifikatem: uloziste se nacte") {
        ScopedEnvironment directory("SSL_CERT_DIR", with_ca.c_str());
        const Status created = createWithSystemTrust();
        CHECK_MESSAGE(created.ok(), errorText(created));
    }
    SUBCASE("prazdna slozka: NotFound (promenna ma prednost pred slozkami systemu)") {
        ScopedEnvironment directory("SSL_CERT_DIR", empty.c_str());
        const Status created = createWithSystemTrust();
        REQUIRE_FALSE(created.ok());
        CHECK(created.code == ErrorCode::NotFound);
    }

    std::remove(ca_file.c_str());
    rmdir(with_ca.c_str());
    rmdir(empty.c_str());
}
#endif
