// @component ap_connection
// @purpose   Zero-TOFU overeni verejneho klice sluzby relay z DNS TXT zaznamu `_ap.<host>` pres sifrovane DoH (v=ap1; key=<64hex>; fp=<64hex>).
// @depends   core, crypto, ap_secure, ap_transport
// @thread    any
//
// Pred pripnutim verejneho X25519 klice sluzby (`service_key` z `GET /ap/v1/compat`) overi fasada
// zaznam DNS TXT na jmenu `_ap.<host>` pres HTTPS DNS-over-HTTPS (primarne Cloudflare, fallback
// Google) se systemovym ulozistem duvery TLS. Pro lokalni jmena, IP literaly, rezervovane domeny
// (.localhost, .local, .test, .invalid, .example) nebo testovaci koren TLS se dotaz do verejneho
// DoH nikdy neposila (vrati se `DnsPinStatus::SkippedLocal`). NENI RT-SAFE.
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
    std::optional<secure::Fingerprint> fingerprint;
};

// Rozebere jeden DNS TXT zaznam (neobaleny retezec, retezec v uvozovkach i vice TXT segmentu).
// Cizi TXT zaznamy bez uvodniho tokenu `v=ap1` (napr. SPF, overeni domeny) ignoruje -> Ok(nullopt).
// Zaznam s `v=ap1` musi nest nenulovy `key=<64 hex>` (jinak Format); je-li pritomen i `fp=<64 hex>`,
// musi v konstantnim case odpovidat `secure::serviceKeyFingerprint(service_key)` (jinak VerificationFailed).
Result<std::optional<DnsTxtPinRecord>> parseDnsTxtPinRecord(std::string_view txt_data);

// Vraci true jen pro verejna viceslozkova DNS jmena; false pro prazdny retezec, IPv4/IPv6 literaly,
// jednoslozkova jmena bez tecky, "localhost" a rezervovane pripony .localhost, .local, .test,
// .invalid, .example (bez rozliseni velikosti pismen, vcetne pripadne koncove tecky). RT-SAFE.
bool isPublicDnsHostname(std::string_view host) noexcept;

enum class DnsPinStatus : uint8_t {
    Found,
    NotFound,
    SkippedLocal,
    Unavailable,
    InvalidRecord,
};

// "found", "not_found", "skipped_local", "unavailable", "invalid_record". RT-SAFE.
const char* dnsPinStatusName(DnsPinStatus status) noexcept;

struct DnsPinLookup {
    DnsPinStatus            status = DnsPinStatus::NotFound;
    std::string             fqdn;                   // "_ap." + lowercase_host
    crypto::X25519PublicKey service_key{};
    secure::Fingerprint     fingerprint{};
    bool                    dnssec_authenticated = false;
    std::string             source;                 // "cloudflare-dns.com", "dns.google", "custom", "local"
    std::string             detail;
};

using DnsPinResolver = std::function<DnsPinLookup(std::string_view host)>;

// Rozebere JSON odpoved DoH (`Status`, `AD`, `Answer` s `type == 16`). Fail-closed: vadny `v=ap1`
// zaznam nebo dva `v=ap1` zaznamy s ruznym `service_key` vrati `DnsPinStatus::InvalidRecord`.
DnsPinLookup parseDohPinResponse(std::string_view json_body, std::string_view fqdn, std::string_view source);

// Dotaze DNS TXT `_ap.<host>` pres sifrovane DoH (Cloudflare -> fallback Google).
// Pro neverejna jmena nebo nesystemovou TLS duveru okamzite vrati `SkippedLocal` bez sitoveho volani.
DnsPinLookup lookupDnsServiceKeyPin(std::string_view host, const transport::TransportOptions& options = {});

}  // namespace ithaca::ap::connection
