// @component crypto
// @purpose   Klient TLS 1.3 / 1.2 nad cizim proudem bajtu: handshake se SNI, overeni certifikatu ulozistem duvery systemu, sifrovane cteni a zapis.
// @depends   core
// @thread    any
//
// TlsClient je motor TLS bez soketu: bajty pod sebou cte a pise portem ByteStream (soket dodava
// vrstva nad nim, komponenta crypto sit nezna). Vsechny operace jsou neblokujici - kdyz proud
// nema data nebo neprijima, vrati WantRead / WantWrite a volajici pocka na soketu.
//
//   crypto::TlsClient::Config config{"relay.example.org", crypto::TlsTrust::system(), &stream};
//   auto tls = crypto::TlsClient::create(config);
//   while (tls.value()->handshake() == crypto::TlsStatus::WantRead) { /* pockej na soket */ }
//
// Duvera (docs/ap/design.md, A3): certifikat serveru se VZDY overuje - jmeno, platnost a retez.
//   Windows  retez posoudi system (CertGetCertificateChain + CertVerifyCertificateChainPolicy,
//            politika SSL) - plati tedy i firemni CA pro inspekci TLS z uloziste systemu;
//   macOS    Security.framework (SecTrustEvaluateWithError s politikou SSL);
//   Linux    svazek CA systemu (SSL_CERT_FILE / SSL_CERT_DIR, jinak bezne cesty distribuci),
//            retez overi mbedTLS;
//   Android  CA systemu ze slozky (SSL_CERT_FILE / SSL_CERT_DIR, jinak
//            /apex/com.android.conscrypt/cacerts, jinak /system/etc/security/cacerts),
//            retez overi mbedTLS.
// Overeni nejde vypnout. Pro testy existuje jedina vyslovna volba TlsTrust::testRoot(): duverovat
// prave jednomu zadanemu koreni (a nicemu jinemu, ani ulozisti systemu).
//
// Vlakno: jedna instance patri jednomu vlaknu; ruzne instance smeji bezet na ruznych vlaknech
// (volani mbedTLS jdou pod zamkem komponenty crypto; overeni ulozistem systemu bezi mimo zamek).
// NENI RT-SAFE. Chyby: stav Failed + error() (kody Io, Format, VerificationFailed, Internal).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace ithaca::crypto {

// Vysledek neblokujici operace nad proudem bajtu pod TLS.
enum class StreamStatus : uint8_t {
    Ok,          // preneseno `bytes` bajtu (aspon 1)
    WouldBlock,  // ted to nejde
    Closed,      // protejsek zavrel (jen cteni)
    Failed,      // chyba proudu
};
struct StreamResult {
    StreamStatus status = StreamStatus::Failed;
    size_t       bytes = 0;
};

// Port: proud bajtu pod TLS (typicky soket TCP). Neblokujici; musi prezit TlsClient.
class ByteStream {
public:
    virtual ~ByteStream() = default;
    virtual StreamResult send(ByteView data) = 0;
    virtual StreamResult receive(std::span<uint8_t> buffer) = 0;
};

// Komu klient veri. Hodnota (levna kopie).
class TlsTrust {
public:
    // Uloziste duvery systemu (provoz). Na Linuxu a Androidu se CA nactou pri prvnim spojeni.
    static TlsTrust system();
    // JEN PRO TESTY: duverovat prave tomuto koreni (certifikat X.509 ve tvaru PEM nebo DER) a
    // nicemu jinemu. Jmeno a platnost certifikatu serveru se overuji dal.
    // Chyba: Format (neni to certifikat).
    static Result<TlsTrust> testRoot(ByteView certificate);

    bool isSystem() const noexcept { return root_ == nullptr; }

    struct Root;   // vnitrni (rozebrany certifikat)
    const std::shared_ptr<const Root>& root() const noexcept { return root_; }

private:
    std::shared_ptr<const Root> root_;
};

enum class TlsStatus : uint8_t {
    Ok,         // operace hotova (u read / write plati `bytes`)
    WantRead,   // pockej, az pujde cist z proudu, a volej znovu
    WantWrite,  // pockej, az pujde psat do proudu, a volej znovu
    Closed,     // protejsek radne ukoncil TLS (close_notify) nebo zavrel proud
    Failed,     // chyba; podrobnosti v failure() a error()
};
struct TlsResult {
    TlsStatus status = TlsStatus::Failed;
    size_t    bytes = 0;
};

// Proc TLS selhalo (hrube deleni pro log a pro rozhodnuti vrstvy nad nim).
enum class TlsFailure : uint8_t {
    None,
    Transport,     // proud pod TLS selhal nebo skoncil uprostred
    Protocol,      // chyba handshaku nebo zaznamu TLS (i odmitnuti protejskem)
    Certificate,   // certifikat serveru neprosel (jmeno, platnost, retez)
};

class TlsClient {
public:
    struct Config {
        std::string server_name;        // jmeno pro SNI a pro overeni certifikatu (DNS jmeno nebo adresa IP)
        TlsTrust    trust;              // vychozi: uloziste systemu
        ByteStream* stream = nullptr;   // proud pod TLS; musi prezit klienta
    };

    // Chyba: InvalidArgument (chybi jmeno nebo proud), NotFound (Linux, Android: zadna CA systemu),
    // Internal.
    static Result<std::unique_ptr<TlsClient>> create(const Config& config);
    ~TlsClient();
    TlsClient(const TlsClient&) = delete;
    TlsClient& operator=(const TlsClient&) = delete;

    // Krok handshaku; volat, dokud nevrati Ok nebo Failed. Certifikat se overuje uvnitr - Ok
    // znamena overeny server.
    TlsStatus handshake();
    // Desifrovana data. Ok s bytes > 0; Closed = konec proudu.
    TlsResult read(std::span<uint8_t> buffer);
    // Zasifruje a odesle; smi prijmout jen cast (bytes < data.size()). Po WantRead / WantWrite se
    // MUSI volat znovu se stejnymi daty.
    TlsResult write(ByteView data);
    // Posle close_notify (radny konec TLS). WantWrite = volat znovu.
    TlsStatus closeNotify();
    // true = v motoru cekaji uz desifrovana data (read() je vyda bez cekani na proud).
    bool hasBufferedData() const;

    TlsFailure   failure() const noexcept;
    const Error& error() const noexcept;
    // Po handshaku: "TLSv1.3" / "TLSv1.2" a jmeno sady sifer (pro log a diagnostiku).
    std::string protocolVersion() const;
    std::string cipherSuite() const;

private:
    struct Impl;
    explicit TlsClient(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::crypto
