// @component ap_connection
// @purpose   Rozbor DNS TXT zaznamu v=ap1, rozliseni verejnych DNS jmen a HTTPS DoH dotaz na `_ap.<host>` (Cloudflare, pri nedostupnosti Google).
// @depends   crypto, ap_codec, ap_secure, ap_transport
// @thread    worker (lookup blokuje na siti; rozbor sam je bez I/O)
//
// Prevzato z WIP (audit-fixes, src/ap/connection/dns_pin.cpp) temer beze zmeny: rozbor a dotaz jsou
// stejne; dotaz pouziva transport::httpGet s hlavickou Accept: application/dns-json (Cloudflare jinou
// odmita stavem 400, Google ji prijima); WIP kvuli tomu menil signaturu httpGet, tady je to nova pretizena
// verze (add-only). Zaloha (Google) se
// zkousi jen pri Unavailable: NotFound i InvalidRecord od prvniho poskytovatele jsou konecne.
#include <ithaca/ap/connection/dns_pin.h>

#include "dns_pin_internal.h"

#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/transport/http_client.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/tls.h>

// nlohmann::json primo: ap_connection nesmi zaviset na io (docs/layers.json), io::Json je jen alias.
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ithaca::ap::connection {

namespace {

using Json = nlohmann::json;

constexpr int kMaxDohConnectTimeoutMs = 4000;
constexpr int kMaxDohOpenTimeoutMs = 5000;

bool isAsciiSpace(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool isAsciiDigit(char c) noexcept {
    return c >= '0' && c <= '9';
}

bool isAsciiHex(char c) noexcept {
    return isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

char toAsciiLowerChar(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

std::string toAsciiLower(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) out.push_back(toAsciiLowerChar(c));
    return out;
}

std::string_view trimAscii(std::string_view text) noexcept {
    while (!text.empty() && isAsciiSpace(text.front())) text.remove_prefix(1);
    while (!text.empty() && isAsciiSpace(text.back())) text.remove_suffix(1);
    return text;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (toAsciiLowerChar(a[i]) != toAsciiLowerChar(b[i])) return false;
    }
    return true;
}

// Zjisti, zda retezec (po orezani pripadnych uvozovek a mezer) zacina uvodnim tokenem `v=ap1`.
// Slouzi k fail-closed zachyceni poskozenych `v=ap1` zaznamu (napr. s neukoncenou uvozovkou).
bool looksLikeAp1Prefix(std::string_view raw) noexcept {
    raw = trimAscii(raw);
    while (!raw.empty() && (raw.front() == '"' || isAsciiSpace(raw.front()))) raw.remove_prefix(1);
    if (raw.size() < 5 || !equalsIgnoreCase(raw.substr(0, 5), "v=ap1")) return false;
    if (raw.size() == 5) return true;
    const char next = raw[5];
    return next == ';' || next == '"' || isAsciiSpace(next);
}

// Rozbali jeden nebo vice TXT segmentu v uvozovkach ("\"cast1\" \"cast2\"") podle RFC 1035.
bool unquoteTxtSegments(std::string_view trimmed, std::string& out) {
    out.clear();
    size_t pos = 0;
    while (pos < trimmed.size()) {
        while (pos < trimmed.size() && isAsciiSpace(trimmed[pos])) ++pos;
        if (pos >= trimmed.size()) break;
        if (trimmed[pos] != '"') return false;
        ++pos;
        bool closed = false;
        while (pos < trimmed.size()) {
            const char c = trimmed[pos++];
            if (c == '"') {
                closed = true;
                break;
            }
            if (c == '\\') {
                if (pos >= trimmed.size()) return false;
                if (pos + 2 < trimmed.size() && isAsciiDigit(trimmed[pos]) && isAsciiDigit(trimmed[pos + 1]) &&
                    isAsciiDigit(trimmed[pos + 2])) {
                    const int val =
                        (trimmed[pos] - '0') * 100 + (trimmed[pos + 1] - '0') * 10 + (trimmed[pos + 2] - '0');
                    if (val > 255) return false;
                    out.push_back(static_cast<char>(val));
                    pos += 3;
                    continue;
                }
                out.push_back(trimmed[pos++]);
            } else {
                out.push_back(c);
            }
        }
        if (!closed) return false;
    }
    return true;
}

bool isValidTagChars(std::string_view tag) noexcept {
    if (tag.empty()) return false;
    return std::all_of(tag.begin(), tag.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
               c == '.';
    });
}

bool isPrintableAscii(std::string_view value) noexcept {
    return std::all_of(value.begin(), value.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte >= 0x20 && byte < 0x7F;
    });
}

std::string normalizeHostLower(std::string_view host) {
    if (!host.empty() && host.back() == '.') host.remove_suffix(1);
    return toAsciiLower(host);
}

}  // namespace

const char* dnsPinStatusName(DnsPinStatus status) noexcept {
    switch (status) {
        case DnsPinStatus::Found:         return "found";
        case DnsPinStatus::NotFound:      return "not_found";
        case DnsPinStatus::SkippedLocal:  return "skipped_local";
        case DnsPinStatus::Unavailable:   return "unavailable";
        case DnsPinStatus::InvalidRecord: return "invalid_record";
    }
    return "not_found";
}

Result<std::optional<DnsTxtPinRecord>> parseDnsTxtPinRecord(std::string_view txt_data) {
    const std::string_view trimmed = trimAscii(txt_data);
    if (trimmed.empty()) return std::optional<DnsTxtPinRecord>(std::nullopt);

    std::string      unquoted_storage;
    std::string_view content = trimmed;
    if (trimmed.front() == '"') {
        if (!unquoteTxtSegments(trimmed, unquoted_storage)) {
            if (looksLikeAp1Prefix(trimmed)) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 record has malformed quotes");
            }
            return std::optional<DnsTxtPinRecord>(std::nullopt);
        }
        content = trimAscii(unquoted_storage);
    }
    if (content.empty()) return std::optional<DnsTxtPinRecord>(std::nullopt);

    const size_t           first_semi = content.find(';');
    const std::string_view first_token = trimAscii(content.substr(0, first_semi));
    if (!equalsIgnoreCase(first_token, "v=ap1")) {
        // Zaznam zacina `v=ap1` bez stredniku (napr. `v=ap1 key=...`) -> fail-closed Format.
        if (first_token.size() > 5 && equalsIgnoreCase(first_token.substr(0, 5), "v=ap1") &&
            isAsciiSpace(first_token[5])) {
            return makeError(ErrorCode::Format, "DNS TXT v=ap1 record is missing semicolon after v=ap1");
        }
        return std::optional<DnsTxtPinRecord>(std::nullopt);
    }
    if (first_semi == std::string_view::npos) {
        return makeError(ErrorCode::Format, "DNS TXT v=ap1 record is missing key parameter");
    }

    DnsTxtPinRecord                    record;
    bool                               has_key = false;
    std::optional<secure::Fingerprint> parsed_fp;

    size_t pos = first_semi + 1;
    while (pos <= content.size()) {
        const size_t           next_semi = content.find(';', pos);
        const std::string_view raw_part =
            next_semi == std::string_view::npos ? content.substr(pos) : content.substr(pos, next_semi - pos);
        pos = next_semi == std::string_view::npos ? content.size() + 1 : next_semi + 1;

        const std::string_view part = trimAscii(raw_part);
        if (part.empty()) continue;

        const size_t eq = part.find('=');
        if (eq == std::string_view::npos) {
            return makeError(ErrorCode::Format, "DNS TXT v=ap1 parameter is missing '='");
        }
        const std::string_view tag = trimAscii(part.substr(0, eq));
        const std::string_view val = trimAscii(part.substr(eq + 1));
        if (!isValidTagChars(tag) || !isPrintableAscii(val)) {
            return makeError(ErrorCode::Format, "DNS TXT v=ap1 parameter contains invalid characters");
        }

        if (equalsIgnoreCase(tag, "v")) {
            return makeError(ErrorCode::Format, "DNS TXT v=ap1 record contains duplicate version tag");
        }
        if (equalsIgnoreCase(tag, "key")) {
            if (has_key) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 record contains duplicate key parameter");
            }
            if (val.size() != 64) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 key must be 64 hex characters");
            }
            const Result<std::vector<uint8_t>> key_bytes = codec::fromHex(val);
            if (!key_bytes.ok() || key_bytes.value().size() != record.service_key.size()) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 key is not valid hex");
            }
            std::memcpy(record.service_key.data(), key_bytes.value().data(), record.service_key.size());
            static constexpr crypto::X25519PublicKey kZeroKey{};
            if (crypto::constantTimeEqual(record.service_key, kZeroKey)) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 service key must not be all zeros");
            }
            has_key = true;
        } else if (equalsIgnoreCase(tag, "fp")) {
            if (parsed_fp.has_value()) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 record contains duplicate fp parameter");
            }
            if (val.size() != 64) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 fp must be 64 hex characters");
            }
            const Result<std::vector<uint8_t>> fp_bytes = codec::fromHex(val);
            secure::Fingerprint fp{};
            if (!fp_bytes.ok() || fp_bytes.value().size() != fp.size()) {
                return makeError(ErrorCode::Format, "DNS TXT v=ap1 fp is not valid hex");
            }
            std::memcpy(fp.data(), fp_bytes.value().data(), fp.size());
            parsed_fp = fp;
        }
    }

    if (!has_key) {
        return makeError(ErrorCode::Format, "DNS TXT v=ap1 record is missing key parameter");
    }
    if (parsed_fp.has_value()) {
        const Result<secure::Fingerprint> expected_fp = secure::serviceKeyFingerprint(record.service_key);
        if (!expected_fp.ok()) return expected_fp.error();
        if (!crypto::constantTimeEqual(*parsed_fp, expected_fp.value())) {
            return makeError(ErrorCode::VerificationFailed,
                             "DNS TXT v=ap1 fingerprint does not match service key");
        }
        record.fingerprint = *parsed_fp;
    }
    return std::optional<DnsTxtPinRecord>(record);
}

bool isPublicDnsHostname(std::string_view host) noexcept {
    if (host.empty()) return false;
    if (host.find(':') != std::string_view::npos || host.find('[') != std::string_view::npos ||
        host.find(']') != std::string_view::npos) {
        return false;
    }
    if (host.back() == '.') {
        host.remove_suffix(1);
    }
    if (host.empty() || host.size() > 253) return false;
    if (host.front() == '.' || host.back() == '.') return false;

    size_t           label_count = 0;
    std::string_view last_label;
    bool             all_ipv4_like = true;
    size_t           pos = 0;

    while (pos <= host.size()) {
        const size_t dot = host.find('.', pos);
        const std::string_view label =
            dot == std::string_view::npos ? host.substr(pos) : host.substr(pos, dot - pos);
        if (label.empty() || label.size() > 63) return false;
        if (label.front() == '-' || label.back() == '-') return false;
        for (const char c : label) {
            const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            const bool digit = isAsciiDigit(c);
            if (!alpha && !digit && c != '-') return false;
        }
        // Detekce IPv4 literalu vcetne hex/oct tvaru (napr. 127.0.0.1 nebo 0x7f.0.0.1).
        const bool numeric_label = std::all_of(label.begin(), label.end(), isAsciiDigit);
        const bool hex_label = label.size() > 2 && label[0] == '0' && (label[1] == 'x' || label[1] == 'X') &&
                               std::all_of(label.begin() + 2, label.end(), isAsciiHex);
        if (!numeric_label && !hex_label) {
            all_ipv4_like = false;
        }
        last_label = label;
        ++label_count;
        if (dot == std::string_view::npos) break;
        pos = dot + 1;
    }

    if (label_count < 2 || all_ipv4_like) return false;
    // TLD nesmi byt ciste ciselne (RFC 1123 / RFC 3696).
    if (std::all_of(last_label.begin(), last_label.end(), isAsciiDigit)) return false;

    // Rezervovane TLD pripony podle RFC 2606 / RFC 6761.
    if (equalsIgnoreCase(last_label, "localhost") || equalsIgnoreCase(last_label, "local") ||
        equalsIgnoreCase(last_label, "test") || equalsIgnoreCase(last_label, "invalid") ||
        equalsIgnoreCase(last_label, "example")) {
        return false;
    }
    return true;
}

DnsPinLookup parseDohPinResponse(std::string_view json_body, std::string_view fqdn, std::string_view source) {
    DnsPinLookup out;
    out.fqdn = std::string(fqdn);
    out.source = std::string(source);

    const Json doc = Json::parse(json_body.begin(), json_body.end(), nullptr, false);
    if (!doc.is_object()) {
        out.status = DnsPinStatus::Unavailable;
        out.detail = "DoH response is not a JSON object";
        return out;
    }
    const auto status_it = doc.find("Status");
    if (status_it == doc.end() || !status_it->is_number_integer()) {
        out.status = DnsPinStatus::Unavailable;
        out.detail = "DoH response is missing integer Status";
        return out;
    }
    const int rcode = status_it->get<int>();

    // TC (Truncated): uriznuta odpoved muze vynechat konfliktni nebo jediny v=ap1 zaznam. Unavailable,
    // ne NotFound, aby lookupDnsServiceKeyPin zkusil dalsi resolver.
    const auto tc_it = doc.find("TC");
    if (tc_it != doc.end() && ((tc_it->is_boolean() && tc_it->get<bool>()) ||
                               (tc_it->is_number_integer() && tc_it->get<int>() != 0))) {
        out.status = DnsPinStatus::Unavailable;
        out.detail = "DoH response is truncated (TC)";
        return out;
    }

    const auto ad_it = doc.find("AD");
    if (ad_it != doc.end()) {
        if (ad_it->is_boolean()) {
            out.dnssec_authenticated = ad_it->get<bool>();
        } else if (ad_it->is_number_integer()) {
            out.dnssec_authenticated = ad_it->get<int>() == 1;
        }
    }

    if (rcode == 3) {
        out.status = DnsPinStatus::NotFound;
        out.detail = "NXDOMAIN";
        return out;
    }
    if (rcode != 0) {
        out.status = DnsPinStatus::Unavailable;
        out.detail = "DNS RCODE " + std::to_string(rcode);
        return out;
    }

    const auto answer_it = doc.find("Answer");
    if (answer_it == doc.end() || answer_it->is_null()) {
        out.status = DnsPinStatus::NotFound;
        out.detail = "no TXT answer";
        return out;
    }
    if (!answer_it->is_array()) {
        out.status = DnsPinStatus::Unavailable;
        out.detail = "DoH Answer field is not an array";
        return out;
    }

    // Kazdy zaznam musi mit objekt, ciselny typ a jmeno (vlastnika); jinak je odpoved resolveru poskozena
    // (Unavailable, ne "zaznam neni").
    for (const Json& rr : *answer_it) {
        if (!rr.is_object()) {
            out.status = DnsPinStatus::Unavailable;
            out.detail = "DoH Answer item is not an object";
            return out;
        }
        const auto type_it = rr.find("type");
        if (type_it == rr.end() || !type_it->is_number_integer()) {
            out.status = DnsPinStatus::Unavailable;
            out.detail = "DoH Answer item has no integer type";
            return out;
        }
        const auto name_it = rr.find("name");
        if (name_it == rr.end() || !name_it->is_string()) {
            out.status = DnsPinStatus::Unavailable;
            out.detail = "DoH Answer item has no string name";
            return out;
        }
    }

    // Jmena, pro ktera se TXT prijme: fqdn a cile retezu CNAME (typ 5) od fqdn. TXT jineho
    // vlastnika v Answer se ignoruje. Porovnani bez velikosti pismen a koncove tecky.
    // Linearne: mapa jmeno -> cile CNAME, pak pruchod do sirky od fqdn; poradi zaznamu
    // ani delka retezu nezpusobi kvadraticky / kubicky cas.
    std::unordered_map<std::string, std::vector<std::string>> cname_targets;
    for (const Json& rr : *answer_it) {
        if (rr.at("type").get<int>() != 5) continue;   // 5 = DNS CNAME
        const auto data_it = rr.find("data");
        if (data_it == rr.end() || !data_it->is_string()) continue;
        cname_targets[normalizeHostLower(rr.at("name").get_ref<const std::string&>())].push_back(
            normalizeHostLower(data_it->get_ref<const std::string&>()));
    }
    std::unordered_set<std::string> owners{normalizeHostLower(fqdn)};
    std::vector<std::string> pending(owners.begin(), owners.end());
    while (!pending.empty()) {
        const std::string name = std::move(pending.back());
        pending.pop_back();
        const auto found = cname_targets.find(name);
        if (found == cname_targets.end()) continue;
        for (const std::string& target : found->second) {
            if (owners.insert(target).second) pending.push_back(target);
        }
    }

    std::optional<crypto::X25519PublicKey> matched_key;
    for (const Json& rr : *answer_it) {
        if (rr.at("type").get<int>() != 16) continue;   // 16 = DNS TXT
        const std::string owner = normalizeHostLower(rr.at("name").get_ref<const std::string&>());
        if (owners.count(owner) == 0) continue;   // cizi jmeno

        const auto data_it = rr.find("data");
        if (data_it == rr.end() || !data_it->is_string()) {
            out.status = DnsPinStatus::InvalidRecord;
            out.detail = "DNS TXT answer is missing string data";
            return out;
        }
        const Result<std::optional<DnsTxtPinRecord>> parsed =
            parseDnsTxtPinRecord(data_it->get_ref<const std::string&>());
        if (!parsed.ok()) {
            out.status = DnsPinStatus::InvalidRecord;
            out.detail = parsed.error().message;
            return out;
        }
        if (!parsed.value().has_value()) continue;

        if (matched_key.has_value()) {
            if (!crypto::constantTimeEqual(*matched_key, parsed.value()->service_key)) {
                out.status = DnsPinStatus::InvalidRecord;
                out.detail = "conflicting v=ap1 service keys in DNS TXT";
                return out;
            }
        } else {
            matched_key = parsed.value()->service_key;
        }
    }

    if (!matched_key.has_value()) {
        out.status = DnsPinStatus::NotFound;
        out.detail = "no v=ap1 TXT record";
        return out;
    }

    const Result<secure::Fingerprint> fp = secure::serviceKeyFingerprint(*matched_key);
    if (!fp.ok()) {
        out.status = DnsPinStatus::Unavailable;
        out.detail = fp.error().message;
        return out;
    }

    out.status = DnsPinStatus::Found;
    out.service_key = *matched_key;
    out.fingerprint = fp.value();
    out.detail = out.dnssec_authenticated ? "verified via DoH (DNSSEC)" : "verified via DoH";
    return out;
}

DnsPinLookup lookupDnsServiceKeyPin(std::string_view host, const transport::TransportOptions& options) {
    const std::string lower_host = normalizeHostLower(host);
    const std::string fqdn = lower_host.empty() ? std::string() : ("_ap." + lower_host);

    if (!isPublicDnsHostname(host) || !options.trust.isSystem()) {
        DnsPinLookup skipped;
        skipped.status = DnsPinStatus::SkippedLocal;
        skipped.fqdn = fqdn;
        skipped.source = "local";
        skipped.detail = !isPublicDnsHostname(host) ? "non-public hostname" : "non-system TLS trust";
        return skipped;
    }

    transport::TransportOptions doh_options;
    doh_options.trust = crypto::TlsTrust::system();
    doh_options.connect_timeout_ms =
        options.connect_timeout_ms > 0 ? std::min(options.connect_timeout_ms, kMaxDohConnectTimeoutMs)
                                       : kMaxDohConnectTimeoutMs;
    doh_options.open_timeout_ms =
        options.open_timeout_ms > 0 ? std::min(options.open_timeout_ms, kMaxDohOpenTimeoutMs) : kMaxDohOpenTimeoutMs;
    doh_options.max_http_body_size = options.max_http_body_size > 0 ? options.max_http_body_size : (64u << 10);
    doh_options.user_agent = options.user_agent;
    doh_options.proxy = options.proxy;
    doh_options.proxy_password = options.proxy_password;

    // Jmeno uz proslo isPublicDnsHostname (jen pismena, cislice, pomlcka, tecka): do URL bez escapovani.
    // Nejdriv prime IP literaly (0 UDP DNS, AI_NUMERICHOST; TLS SNI/Host zustava domena resolveru),
    // pak zaloha podle jmena pro ciste IPv6 / NAT64+DNS64 site, kde IPv4 literaly selzou hned ENETUNREACH.
    static const detail::DohEndpoint kEndpoints[4] = {
        {transport::RelayAddress{"cloudflare-dns.com", 443}, "/dns-query?name=", "1.1.1.1"},
        {transport::RelayAddress{"dns.google", 443}, "/resolve?name=", "8.8.8.8"},
        {transport::RelayAddress{"cloudflare-dns.com", 443}, "/dns-query?name=", ""},
        {transport::RelayAddress{"dns.google", 443}, "/resolve?name=", ""},
    };
    return detail::lookupDnsPinVia(fqdn, doh_options, kEndpoints);
}

namespace detail {

DnsPinLookup lookupDnsPinVia(const std::string& fqdn, const transport::TransportOptions& doh_options,
                             std::span<const DohEndpoint> endpoints) {
    std::string last_error;
    std::string last_source = endpoints.empty() ? std::string() : endpoints.front().address.host;
    for (const DohEndpoint& ep : endpoints) {
        last_source = ep.address.host;
        const std::string path = ep.path_before_name + fqdn + "&type=TXT";
        // Cloudflare JSON API odmita jine Accept stavem 400; Google prijima i tuto hodnotu.
        transport::ConnectFailure             failure = transport::ConnectFailure::None;
        const Result<transport::HttpResponse> response =
            transport::httpGet(ep.address, path, kDohAccept, ep.connect_host, doh_options, &failure);
        if (!response.ok()) {
            // Druh selhani (dns/tcp/tls/certificate/timeout) jde do textu: aplikace ho zobrazi bez rozboru zpravy.
            last_error += (last_error.empty() ? "" : "; ") + ep.address.host + " [" + transport::connectFailureName(failure) +
                          "]: " + response.error().message;
            continue;
        }
        if (response.value().head.status != 200) {
            last_error += (last_error.empty() ? "" : "; ") + ep.address.host + ": HTTP status " +
                          std::to_string(response.value().head.status);
            continue;
        }
        DnsPinLookup parsed = parseDohPinResponse(response.value().body, fqdn, ep.address.host);
        if (parsed.status == DnsPinStatus::Unavailable) {
            last_error += (last_error.empty() ? "" : "; ") + ep.address.host + ": " + parsed.detail;
            continue;
        }
        // Zalozni resolver odpovedel: duvod selhani prvniho se nezahodi, zustane v detailu.
        if (!last_error.empty()) parsed.detail += " (earlier: " + last_error + ")";
        return parsed;
    }

    DnsPinLookup unavailable;
    unavailable.status = DnsPinStatus::Unavailable;
    unavailable.fqdn = fqdn;
    unavailable.source = last_source;
    unavailable.detail = last_error.empty() ? "DoH lookup failed" : last_error;
    return unavailable;
}

}  // namespace detail

}  // namespace ithaca::ap::connection
