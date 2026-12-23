// @component ap_connection-tests
// @purpose   Unit testy modulu dns_pin: rozbor DNS TXT v=ap1 (uvozovky, vice segmentu, SPF, nulovy klic, podvrzeny fp), isPublicDnsHostname, DoH JSON odpovedi a SkippedLocal.
// @depends   crypto, ap_codec, ap_secure, ap_transport, ap_connection
//
// Prevzato z WIP (audit-fixes, tests/ap/connection/test_dns_pin.cpp) beze zmeny vektoru; sit se nevola
// (lookupDnsServiceKeyPin jen ve vetvi SkippedLocal).
#include <doctest.h>

#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/connection/dns_pin.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/crypto/tls.h>

#include <fstream>
#include <iterator>
#include <chrono>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;

namespace {

crypto::X25519PublicKey sampleKey(uint8_t seed = 0x11) {
    crypto::X25519PublicKey key{};
    for (size_t i = 0; i < key.size(); ++i) {
        key[i] = static_cast<uint8_t>(seed + i * 7);
    }
    return key;
}

std::vector<uint8_t> readTlsFixture(const char* filename) {
    const std::string path = std::string(AP_TEST_FIXTURE_DIR) + "/tls/" + filename;
    std::ifstream file(path, std::ios::binary);
    REQUIRE_MESSAGE(file.good(), "cannot read " << path);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

}  // namespace

TEST_CASE("dns_pin: parseDnsTxtPinRecord rozebere neobalene, uvozovkovane i vicecastne zaznamy v=ap1") {
    const crypto::X25519PublicKey key = sampleKey(0x21);
    const std::string key_hex_lower = codec::toHexLower(key);
    const std::string key_hex_upper = codec::toHexUpper(key);
    const Result<secure::Fingerprint> fp = secure::serviceKeyFingerprint(key);
    REQUIRE(fp.ok());
    const std::string fp_hex_lower = codec::toHexLower(fp.value());
    const std::string fp_hex_upper = codec::toHexUpper(fp.value());

    // 1. Neobaleny zaznam (Google DoH tvar) s key i fp.
    {
        const std::string txt = "v=ap1; key=" + key_hex_lower + "; fp=" + fp_hex_lower;
        const auto parsed = connection::parseDnsTxtPinRecord(txt);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        REQUIRE(parsed.value().has_value());
        CHECK(parsed.value()->service_key == key);
        REQUIRE(parsed.value()->fingerprint.has_value());
        CHECK(*parsed.value()->fingerprint == fp.value());
    }

    // 2. Neobaleny zaznam jen s key (bez volitelneho fp, velka pismena a koncovy strednik).
    {
        const std::string txt = "  V=AP1 ; KEY=" + key_hex_upper + " ; ";
        const auto parsed = connection::parseDnsTxtPinRecord(txt);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        REQUIRE(parsed.value().has_value());
        CHECK(parsed.value()->service_key == key);
        CHECK_FALSE(parsed.value()->fingerprint.has_value());
    }

    // 3. Cloudflare DoH: cely zaznam v uvozovkach.
    {
        const std::string txt = "\"v=ap1; key=" + key_hex_lower + "; fp=" + fp_hex_upper + "\"";
        const auto parsed = connection::parseDnsTxtPinRecord(txt);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        REQUIRE(parsed.value().has_value());
        CHECK(parsed.value()->service_key == key);
        REQUIRE(parsed.value()->fingerprint.has_value());
        CHECK(*parsed.value()->fingerprint == fp.value());
    }

    // 4. Cloudflare DoH: vice TXT segmentu v jednom RR (vcetne rozdeleni uprostred hex klice).
    {
        const std::string txt = "\"v=ap1; \" \"key=" + key_hex_lower.substr(0, 32) + "\" \"" +
                                key_hex_lower.substr(32) + "; \" \"fp=" + fp_hex_lower + "\"";
        const auto parsed = connection::parseDnsTxtPinRecord(txt);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        REQUIRE(parsed.value().has_value());
        CHECK(parsed.value()->service_key == key);
        REQUIRE(parsed.value()->fingerprint.has_value());
        CHECK(*parsed.value()->fingerprint == fp.value());
    }
}

TEST_CASE("dns_pin: parseDnsTxtPinRecord ignoruje cizi TXT a odmita nulovy klic i podvrzeny fp") {
    const crypto::X25519PublicKey key = sampleKey(0x42);
    const std::string key_hex = codec::toHexLower(key);
    const Result<secure::Fingerprint> fp = secure::serviceKeyFingerprint(key);
    REQUIRE(fp.ok());
    secure::Fingerprint bad_fp = fp.value();
    bad_fp[31] ^= 0x01;

    // Cizi TXT zaznamy -> Ok(nullopt).
    for (const char* foreign : {
             "",
             "   ",
             "\"\"",
             "v=spf1 include:_spf.example.org ~all",
             "\"v=spf1 ip4:198.51.100.0/24 -all\"",
             "google-site-verification=AbCdEf0123456789",
             "v=DMARC1; p=reject; rua=mailto:dmarc@example.org",
             "v=ap2; key=1111111111111111111111111111111111111111111111111111111111111111",
         }) {
        CAPTURE(foreign);
        const auto parsed = connection::parseDnsTxtPinRecord(foreign);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        CHECK_FALSE(parsed.value().has_value());
    }

    // Vadny tvar v=ap1 -> ErrorCode::Format.
    const std::string zero_hex(64, '0');
    CHECK(connection::parseDnsTxtPinRecord("v=ap1; key=" + zero_hex).error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1").error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1;").error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1 key=" + key_hex).error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1; fp=" + codec::toHexLower(fp.value())).error().code ==
          ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1; key=1234").error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1; key=" + std::string(64, 'z')).error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1; key=" + key_hex + "; key=" + key_hex).error().code ==
          ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("v=ap1; key=" + key_hex + "; fp=1234").error().code == ErrorCode::Format);
    CHECK(connection::parseDnsTxtPinRecord("\"v=ap1; key=" + key_hex).error().code == ErrorCode::Format);

    // Zfalsovany fp -> ErrorCode::VerificationFailed!
    const std::string forged = "v=ap1; key=" + key_hex + "; fp=" + codec::toHexLower(bad_fp);
    const auto forged_res = connection::parseDnsTxtPinRecord(forged);
    REQUIRE_FALSE(forged_res.ok());
    CHECK(forged_res.error().code == ErrorCode::VerificationFailed);
}

TEST_CASE("dns_pin: isPublicDnsHostname odfiltruje lokalni, IP a rezervovane domeny") {
    for (const char* non_public : {
             "",
             ".",
             "..",
             "localhost",
             "LOCALHOST",
             "localhost.",
             "intranet",
             "fileserver.",
             "127.0.0.1",
             "203.0.113.7",
             "10.0.0.1.",
             "0x7f.0.0.1",
             "::1",
             "[::1]",
             "[2001:db8::1]",
             "relay.example.org:443",
             "ap.localhost",
             "ap.localhost.",
             "relay.local",
             "RELAY.LOCAL.",
             "relay.example.test",
             "RELAY.EXAMPLE.TEST.",
             "bad.invalid",
             "relay.example",
             "sub.relay.example.",
             "-bad.example.org",
             "bad-.example.org",
             "a..b.example.org",
         }) {
        CAPTURE(non_public);
        CHECK_FALSE(connection::isPublicDnsHostname(non_public));
    }

    CHECK(connection::isPublicDnsHostname("relay.example.org"));
    CHECK(connection::isPublicDnsHostname("Relay.Example.Org."));
    CHECK(connection::isPublicDnsHostname("eu-1.relay.example.org"));
}

TEST_CASE("dns_pin: parseDohPinResponse a lookupDnsServiceKeyPin (AD, konflikty, NXDOMAIN, SkippedLocal)") {
    CHECK(std::string(connection::dnsPinStatusName(connection::DnsPinStatus::Found)) == "found");
    CHECK(std::string(connection::dnsPinStatusName(connection::DnsPinStatus::NotFound)) == "not_found");
    CHECK(std::string(connection::dnsPinStatusName(connection::DnsPinStatus::SkippedLocal)) == "skipped_local");
    CHECK(std::string(connection::dnsPinStatusName(connection::DnsPinStatus::Unavailable)) == "unavailable");
    CHECK(std::string(connection::dnsPinStatusName(connection::DnsPinStatus::InvalidRecord)) == "invalid_record");

    const crypto::X25519PublicKey key1 = sampleKey(0x10);
    const crypto::X25519PublicKey key2 = sampleKey(0x90);
    const std::string key1_hex = codec::toHexLower(key1);
    const std::string key2_hex = codec::toHexLower(key2);
    const secure::Fingerprint fp1 = secure::serviceKeyFingerprint(key1).value();

    // 1. Cloudflare DoH odpoved: CNAME + SPF + vicecastny v=ap1 s AD=true -> Found + dnssec_authenticated.
    {
        const std::string body =
            R"({"Status":0,"AD":true,"Answer":[)"
            R"({"name":"_ap.relay.example.org","type":5,"TTL":300,"data":"pin.relay.example.org."},)"
            R"({"name":"pin.relay.example.org","type":16,"TTL":300,"data":"\"v=spf1 -all\""},)"
            R"({"name":"pin.relay.example.org","type":16,"TTL":300,"data":"\"v=ap1; \" \"key=)" +
            key1_hex + R"(\""}]})";
        const connection::DnsPinLookup res =
            connection::parseDohPinResponse(body, "_ap.relay.example.org", "cloudflare-dns.com");
        CHECK(res.status == connection::DnsPinStatus::Found);
        CHECK(res.fqdn == "_ap.relay.example.org");
        CHECK(res.source == "cloudflare-dns.com");
        CHECK(res.dnssec_authenticated);
        CHECK(res.service_key == key1);
        CHECK(res.fingerprint == fp1);
    }

    // 2. Dva shodne v=ap1 zaznamy se stejnym klicem -> Found (AD=false).
    {
        const std::string body =
            R"({"Status":0,"AD":false,"Answer":[)"
            R"({"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=)" +
            key1_hex + R"("},{"name":"_ap.relay.example.org","type":16,"data":"\"v=ap1; key=)" + key1_hex + R"(\""}]})";
        const connection::DnsPinLookup res =
            connection::parseDohPinResponse(body, "_ap.relay.example.org", "dns.google");
        CHECK(res.status == connection::DnsPinStatus::Found);
        CHECK_FALSE(res.dnssec_authenticated);
        CHECK(res.service_key == key1);
    }

    // 3. Dva v=ap1 zaznamy s RUZNYM service_key -> fail-closed InvalidRecord!
    {
        const std::string body =
            R"({"Status":0,"AD":true,"Answer":[)"
            R"({"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=)" +
            key1_hex + R"("},{"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=)" + key2_hex + R"("}]})";
        const connection::DnsPinLookup res =
            connection::parseDohPinResponse(body, "_ap.relay.example.org", "cloudflare-dns.com");
        CHECK(res.status == connection::DnsPinStatus::InvalidRecord);
    }

    // 4. Jeden platny v=ap1 a jeden poskozeny v=ap1 -> fail-closed InvalidRecord!
    {
        const std::string body =
            R"({"Status":0,"AD":false,"Answer":[)"
            R"({"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=)" +
            key1_hex + R"("},{"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=0000"}]})";
        const connection::DnsPinLookup res =
            connection::parseDohPinResponse(body, "_ap.relay.example.org", "cloudflare-dns.com");
        CHECK(res.status == connection::DnsPinStatus::InvalidRecord);
    }

    // 5. NXDOMAIN (Status == 3) a NODATA / pouze SPF -> NotFound.
    CHECK(connection::parseDohPinResponse(R"({"Status":3,"AD":true})", "_ap.relay.example.org", "cloudflare-dns.com")
              .status == connection::DnsPinStatus::NotFound);
    CHECK(connection::parseDohPinResponse(R"({"Status":0,"AD":false})", "_ap.relay.example.org", "cloudflare-dns.com")
              .status == connection::DnsPinStatus::NotFound);
    // Raw literal mimo CHECK: klasicky preprocesor MSVC ho v argumentu makra nezvladne (C3688/C2017).
    const std::string spf_only = R"({"Status":0,"Answer":[{"name":"_ap.relay.example.org","type":16,"data":"\"v=spf1 -all\""}]})";
    CHECK(connection::parseDohPinResponse(spf_only, "_ap.relay.example.org", "cloudflare-dns.com").status ==
          connection::DnsPinStatus::NotFound);

    // 6. SERVFAIL (Status == 2) nebo necitelny JSON -> Unavailable.
    CHECK(connection::parseDohPinResponse(R"({"Status":2})", "_ap.relay.example.org", "cloudflare-dns.com").status ==
          connection::DnsPinStatus::Unavailable);
    CHECK(connection::parseDohPinResponse("not json", "_ap.relay.example.org", "cloudflare-dns.com").status ==
          connection::DnsPinStatus::Unavailable);

    // 7. lookupDnsServiceKeyPin: okamzite SkippedLocal bez sitoveho volani pro lokalni jmena i testRoot.
    const connection::DnsPinLookup local_test = connection::lookupDnsServiceKeyPin("Relay.Example.Test");
    CHECK(local_test.status == connection::DnsPinStatus::SkippedLocal);
    CHECK(local_test.fqdn == "_ap.relay.example.test");
    CHECK(local_test.source == "local");

    const connection::DnsPinLookup loopback = connection::lookupDnsServiceKeyPin("127.0.0.1");
    CHECK(loopback.status == connection::DnsPinStatus::SkippedLocal);
    CHECK(loopback.source == "local");

    transport::TransportOptions test_opts;
    Result<crypto::TlsTrust> test_trust = crypto::TlsTrust::testRoot(readTlsFixture("test-root.pem"));
    REQUIRE(test_trust.ok());
    test_opts.trust = test_trust.take();
    const connection::DnsPinLookup non_sys = connection::lookupDnsServiceKeyPin("Relay.Example.Org", test_opts);
    CHECK(non_sys.status == connection::DnsPinStatus::SkippedLocal);
    CHECK(non_sys.fqdn == "_ap.relay.example.org");
    CHECK(non_sys.source == "local");
}

using namespace ithaca::ap::connection;

TEST_CASE("dns_pin: odpoved DoH se zaznamem bez ciselneho typu je Unavailable, ne NotFound") {
    const std::string body = R"({"Status":0,"AD":false,"Answer":[{"name":"_ap.relay.example.org.","data":"x"}]})";
    const DnsPinLookup lookup = parseDohPinResponse(body, "_ap.relay.example.org", "cloudflare-dns.com");
    CHECK(lookup.status == DnsPinStatus::Unavailable);
    CHECK(lookup.detail.find("type") != std::string::npos);
}

TEST_CASE("dns_pin: kdyz selzou oba resolvery, detail nese duvod obou (audit H-01, ztraceny duvod)") {
    transport::TransportOptions options;
    options.proxy = "http://127.0.0.1:1";   // port 1: spojeni odmitnuto hned, bez site
    options.connect_timeout_ms = 2000;
    const DnsPinLookup lookup = lookupDnsServiceKeyPin("relay.example.org", options);
    CHECK(lookup.status == DnsPinStatus::Unavailable);
    INFO(lookup.detail);
    CHECK(lookup.detail.find("cloudflare-dns.com") != std::string::npos);
    CHECK(lookup.detail.find("dns.google") != std::string::npos);
}

TEST_CASE("dns_pin: uriznuta odpoved (TC) je Unavailable a TXT se bere jen od vlastnika fqdn (NEON-11)") {
    const std::string key1_hex = codec::toHexLower(sampleKey(0x10));
    const std::string key2_hex = codec::toHexLower(sampleKey(0x90));
    const std::string fqdn = "_ap.relay.example.org";
    const auto txt = [](const std::string& name, const std::string& hex) {
        return R"({"name":")" + name + R"(","type":16,"data":"v=ap1; key=)" + hex + R"("})";
    };
    const auto parse = [&](const std::string& body) { return parseDohPinResponse(body, fqdn, "cloudflare-dns.com"); };

    // TC jako bool i cislo: Unavailable (dalsi resolver), i kdyz odpoved jinak obsahuje platny zaznam.
    const std::string tc_bool = R"({"Status":0,"TC":true,"Answer":[)" + txt(fqdn, key1_hex) + "]}";
    CHECK(parse(tc_bool).status == DnsPinStatus::Unavailable);
    CHECK(parse(tc_bool).detail.find("truncated") != std::string::npos);
    const std::string tc_int = R"({"Status":0,"TC":1,"Answer":[)" + txt(fqdn, key1_hex) + "]}";
    CHECK(parse(tc_int).status == DnsPinStatus::Unavailable);
    const std::string tc_false = R"({"Status":0,"TC":false,"Answer":[)" + txt(fqdn, key1_hex) + "]}";
    CHECK(parse(tc_false).status == DnsPinStatus::Found);

    // v=ap1 ciziho jmena se ignoruje: sam -> NotFound, vedle platneho nezpusobi konflikt.
    const std::string foreign_only = R"({"Status":0,"Answer":[)" + txt("_ap.evil.example.org", key2_hex) + "]}";
    CHECK(parse(foreign_only).status == DnsPinStatus::NotFound);
    const std::string mixed =
        R"({"Status":0,"Answer":[)" + txt(fqdn, key1_hex) + "," + txt("_ap.evil.example.org", key2_hex) + "]}";
    CHECK(parse(mixed).status == DnsPinStatus::Found);
    CHECK(parse(mixed).service_key == sampleKey(0x10));

    // Jmeno s velkymi pismeny a koncovou teckou je totez jmeno.
    const std::string dotted = R"({"Status":0,"Answer":[)" + txt("_AP.Relay.Example.ORG.", key1_hex) + "]}";
    CHECK(parse(dotted).status == DnsPinStatus::Found);

    // Retez CNAME o dvou krocich: TXT cile se prijme; TXT mimo retez ne.
    const std::string chain = R"({"Status":0,"Answer":[)"
                              R"({"name":"_ap.relay.example.org.","type":5,"data":"a.example.net."},)"
                              R"({"name":"a.example.net.","type":5,"data":"b.example.net."},)" +
                              txt("b.example.net.", key1_hex) + "]}";
    CHECK(parse(chain).status == DnsPinStatus::Found);
    const std::string broken_chain = R"({"Status":0,"Answer":[)"
                                     R"({"name":"other.example.org.","type":5,"data":"b.example.net."},)" +
                                     txt("b.example.net.", key1_hex) + "]}";
    CHECK(parse(broken_chain).status == DnsPinStatus::NotFound);

    // Dlouhy retez v opacnem poradi (posledni clanek prvni): projde a v linearnim case (Opus r1 M2:
    // drivejsi uzaver "dokud neco pribylo" byl kubicky - 1200 zaznamu ~25 s v Debug).
    std::string reversed = R"({"Status":0,"Answer":[)" + txt("n1500.example.net.", key1_hex);
    for (int index = 1500; index >= 1; --index) {
        const std::string from = index == 1 ? fqdn : "n" + std::to_string(index - 1) + ".example.net";
        reversed += R"(,{"name":")" + from + R"(","type":5,"data":"n)" + std::to_string(index) + R"(.example.net."})";
    }
    reversed += "]}";
    const auto started = std::chrono::steady_clock::now();
    CHECK(parse(reversed).status == DnsPinStatus::Found);
    CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(2));

    // Zaznam bez jmena = poskozena odpoved.
    const std::string nameless = R"({"Status":0,"Answer":[{"type":16,"data":"v=ap1; key=)" + key1_hex + R"("}]})";
    CHECK(parse(nameless).status == DnsPinStatus::Unavailable);
}
