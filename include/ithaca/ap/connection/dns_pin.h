// @component ap_connection
// @purpose   Zero-TOFU pin klice relay z DNS TXT `_ap.<domena>` (v=ap1; key=<64 hex>; fp=<64 hex>) pres sifrovane DNS-over-HTTPS.
// @depends   core, crypto, ap_secure, ap_transport
// @thread    worker (lookupDnsServiceKeyPin blokuje az 2 x 5 s - ne z GUI; rozbor je bez I/O)
// Nezname znacky v zaznamu v=ap1 (napr. foo=bar) se preskoci zamerne: novejsi relay muze pridat pole
// a stary klient musi pin dal precist. Bezpecnost nesou jen key a fp, ty se kontroluji vzdy.
//
// Doplnek S19 bod 20 (nalez auditu H-01: bez pinu se pri prvnim spojeni pripnul klic z odpovedi
// relay = TOFU). Provozovatel relay zverejni verejny klic X25519 sluzby (`service_key` z GET
// /ap/v1/compat) v zaznamu TXT na jmenu `_ap.<domena relay>`:
//
//   _ap.relay.example.org. TXT "v=ap1; key=<64 hex service_key>; fp=<64 hex otisk>"
//
// `fp` je volitelny; kdyz je, musi byt roven secure::serviceKeyFingerprint(key). Ostatni TXT zaznamy
// na jmenu (bez uvodniho `v=ap1`) se ignoruji. Dotaz jde pres DoH (Cloudflare, pri nedostupnosti
// Google) se systemovym ulozistem duvery TLS; pro lokalni a rezervovana jmena ani s testovacim
// korenem TLS se nic neposila. Zaznam sam nastavuje Device::Options::verify_dns_pin (ap/device/device.h).
// Neni RT-safe (sit, alokace), krome isPublicDnsHostname a dnsPinStatusName.
#pragma once

#include <ithaca/ap/secure/types.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/x25519.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace ithaca::ap::connection {

struct DnsTxtPinRecord {
    crypto::X25519PublicKey            service_key{};
    std::optional<secure::Fingerprint> fingerprint;   // jen kdyz zaznam nesl `fp`
};

// Rozebere text jednoho zaznamu TXT (holy text, text v uvozovkach i vic segmentu "a" "b" podle RFC 1035).
// Ok(nullopt) = cizi zaznam (nezacina `v=ap1`). Zaznam s `v=ap1` musi mit prave jeden nenulovy
// `key=<64 hex>`, nejvys jeden `fp=<64 hex>`, oddelovac `;` a jen tisknutelne ASCII.
// Chyba: Format (poruseny `v=ap1` zaznam), VerificationFailed (`fp` nesedi ke `key`).
Result<std::optional<DnsTxtPinRecord>> parseDnsTxtPinRecord(std::string_view txt_data);

// true jen pro verejna jmena s aspon dvema castmi; false pro prazdny text, IPv4/IPv6 literaly, jmena bez
// tecky, "localhost" a pripony .localhost, .local, .test, .invalid, .example (bez ohledu na velikost
// pismen, i s koncovou teckou). Chybu nehlasi. RT-safe.
bool isPublicDnsHostname(std::string_view host) noexcept;

enum class DnsPinStatus : uint8_t {
    Found,           // platny zaznam v=ap1 (service_key, fingerprint vyplnene)
    NotFound,        // jmeno nebo zaznam v=ap1 neexistuje (NXDOMAIN, zadna odpoved TXT)
    SkippedLocal,    // jmeno neni verejne nebo duvera TLS neni systemova: dotaz se neposlal
    Unavailable,     // DoH neodpovedel (sit, HTTP, vadny JSON) ani u zalozniho poskytovatele
    InvalidRecord,   // zaznam v=ap1 je poruseny nebo jsou dva s ruznym klicem (fail-closed)
};

// "found", "not_found", "skipped_local", "unavailable", "invalid_record". Chybu nehlasi. RT-safe.
const char* dnsPinStatusName(DnsPinStatus status) noexcept;

struct DnsPinLookup {
    DnsPinStatus            status = DnsPinStatus::NotFound;
    std::string             fqdn;                          // "_ap." + jmeno malymi pismeny
    crypto::X25519PublicKey service_key{};                 // jen u Found
    secure::Fingerprint     fingerprint{};                 // jen u Found
    bool                    dnssec_authenticated = false;  // DoH vratil AD = true (resolver overil DNSSEC)
    std::string             source;                        // "cloudflare-dns.com", "dns.google", "local" nebo jmeno resolveru
    std::string             detail;                        // anglicky duvod pro log (bez tajemstvi)
};

// Vymenitelny dotaz (testy, vlastni resolver aplikace). Volat se smi z libovolneho vlakna.
using DnsPinResolver = std::function<DnsPinLookup(std::string_view host)>;

// Rozebere JSON odpoved DoH (pole `Status`, `TC`, `AD`, `Answer` se zaznamy `name`, `type`, `data`).
// Chybu nehlasi: vysledek je ve `status`:
//   Unavailable   vadny JSON, zaznam bez ciselneho `type` nebo textoveho `name`, uriznuta odpoved
//                 (`TC` true nebo nenulove - lookupDnsServiceKeyPin pak zkusi dalsi resolver)
//   InvalidRecord poruseny nebo rozporny v=ap1
// TXT (typ 16) se bere jen od vlastnika `fqdn` nebo cile retezu CNAME (typ 5) od `fqdn`; jmena se
// porovnavaji bez velikosti pismen a koncove tecky. TXT ciziho jmena se ignoruje.
DnsPinLookup parseDohPinResponse(std::string_view json_body, std::string_view fqdn, std::string_view source);

// Dotaz na TXT `_ap.<host>` pres DoH. Z `options` pouzije proxy, User-Agent a casove meze (nejvys 4 s
// na TCP a 5 s na cele otevreni); duvera TLS je vzdy systemova. Blokuje (sit). Chybu nehlasi: vysledek
// je ve `status`. Na DoH odchazi jen jmeno `_ap.<host>`, nic jineho.
DnsPinLookup lookupDnsServiceKeyPin(std::string_view host, const transport::TransportOptions& options = {});

}  // namespace ithaca::ap::connection
