// @component ap_c-tests
// @purpose   Test plocheho C API proti sdilene knihovne: verze, chyby misto vyjimek, NULL argumenty, uvolnovani pameti, kratky tok handshake a hello, funkce nad siti proti zavrenemu portu.
// @depends   core, crypto, ap_c
#include <doctest.h>

#include <ithaca/ap/ap_c.h>
#include <ithaca/core/c_abi_guard.h>
#include <ithaca/core/c_buffer.h>           // poradi ap_c.h, pak c_buffer.h (opacne: header_order_check.c)
#include <ithaca/crypto/c_device_keys.h>    // poradi ap_c.h, pak c_device_keys.h (opacne: header_order_check.c)

#include <array>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

extern "C" unsigned int ap_c_header_check(void);
extern "C" int          ap_c_header_order_check(void);

namespace {

std::string take(ap_buffer& buffer) {
    std::string text(reinterpret_cast<const char*>(buffer.data), buffer.size);
    ap_buffer_free(&buffer);
    return text;
}

std::string lastError() {
    ap_buffer buffer{};
    REQUIRE(ap_last_error(&buffer) == AP_OK);
    return take(buffer);
}

const uint8_t* bytes(const std::string& text) { return reinterpret_cast<const uint8_t*>(text.data()); }

std::string hex(const ap_buffer& buffer) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (size_t index = 0; index < buffer.size; ++index) {
        out += digits[buffer.data[index] >> 4];
        out += digits[buffer.data[index] & 15];
    }
    return out;
}

}  // namespace

TEST_CASE("ap_c: the header compiles as C and reports the version") {
    CHECK(ap_c_header_check() == AP_API_VERSION);
    CHECK(ap_api_version() == AP_API_VERSION);
    CHECK(std::string(ap_error_name(AP_OK)) == "Ok");
    CHECK(std::string(ap_error_name(AP_VERIFICATION_FAILED)) == "VerificationFailed");
    CHECK(std::string(ap_error_name(-1)) == "Unknown");
    CHECK(std::string(ap_error_name(1000)) == "Unknown");
}

TEST_CASE("ap_c: NULL arguments are errors, free functions accept NULL") {
    ap_buffer buffer{};
    CHECK(ap_device_keys_generate(nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_device_keys_describe(nullptr, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(buffer.data == nullptr);
    CHECK(ap_client_take_events(nullptr, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_server_take_commands(nullptr, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_start_registration(nullptr, "tomas@firma.cz", 0) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_set_own_device_name(nullptr, "PC", 0) == AP_INVALID_ARGUMENT);
    CHECK(ap_connection_set_own_device_name(nullptr, "PC") == AP_INVALID_ARGUMENT);
    CHECK(ap_device_set_own_device_name(nullptr, "PC") == AP_INVALID_ARGUMENT);
    CHECK(ap_server_notify(nullptr, nullptr, 0) == AP_INVALID_ARGUMENT);
    CHECK(ap_email_hint(nullptr, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_email_hint("tomas@firma.cz", nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_fingerprint("device", nullptr, 0, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_last_error(nullptr) == AP_INVALID_ARGUMENT);
    uint64_t wake = 0;
    CHECK(ap_client_next_wake_ms(nullptr, &wake) == AP_INVALID_ARGUMENT);
    ap_buffer_free(nullptr);
    ap_buffer_free(&buffer);
    ap_device_keys_free(nullptr);
    ap_client_free(nullptr);
    ap_server_free(nullptr);
}

TEST_CASE("ap_c: an error leaves the text of the thread and no object") {
    const std::string config = R"({"realm":"ap","colour":"red"})";
    ap_device_keys* keys = nullptr;
    REQUIRE(ap_device_keys_generate(&keys) == AP_OK);
    ap_client* client = reinterpret_cast<ap_client*>(&keys);
    CHECK(ap_client_create(bytes(config), config.size(), keys, 0, &client) == AP_INVALID_ARGUMENT);
    CHECK(client == nullptr);
    CHECK(lastError().find("config") != std::string::npos);

    const std::string not_json = "{";
    ap_server* server = nullptr;
    CHECK(ap_server_create(bytes(not_json), not_json.size(), 0, &server) == AP_INVALID_ARGUMENT);
    CHECK(server == nullptr);

    // Uspesne volani text chyby smaze.
    ap_buffer hint{};
    REQUIRE(ap_email_hint("tomas@firma.cz", &hint) == AP_OK);
    CHECK(take(hint) == "t***@firma.cz");
    CHECK(lastError().empty());
    ap_device_keys_free(keys);
}

TEST_CASE("ap_c: handshake and hello between the two automata") {
    ap_buffer service_private{}, service_public{};
    REQUIRE(ap_service_key_generate(&service_private) == AP_OK);
    REQUIRE(ap_service_public_key(service_private.data, service_private.size, &service_public) == AP_OK);
    ap_device_keys* keys = nullptr;
    REQUIRE(ap_device_keys_generate(&keys) == AP_OK);

    const std::string client_config =
        R"({"service_key":")" + hex(service_public) + R"(","realm":"ap","device_info":{"device_name":"PC-pracovna",)"
        R"("device_class":"computer","role":"both","os_account":"tomas","os_version":"Windows 11","ap_version":"1.0.0"}})";
    const std::string server_config = R"({"service_private_key":")" + hex(service_private) +
                                      R"(","node":"1","client_address":"198.51.100.24"})";
    // timing.max_unanswered_pings se z JSON cte (neznamy klic by byl AP_INVALID_ARGUMENT).
    const std::string timed_config = R"({"service_private_key":")" + hex(service_private) +
                                     R"(","node":"1","client_address":"198.51.100.24","timing":{"max_unanswered_pings":0}})";
    {
        ap_server* timed = nullptr;
        CHECK_MESSAGE(ap_server_create(bytes(timed_config), timed_config.size(), 1797120000000ULL, &timed) == AP_OK, lastError());
        ap_server_free(timed);
    }
    ap_buffer_free(&service_private);
    ap_buffer_free(&service_public);

    const uint64_t now = 1797120000000ULL;
    ap_client* client = nullptr;
    ap_server* server = nullptr;
    REQUIRE_MESSAGE(ap_client_create(bytes(client_config), client_config.size(), keys, now, &client) == AP_OK, lastError());
    REQUIRE_MESSAGE(ap_server_create(bytes(server_config), server_config.size(), now, &server) == AP_OK, lastError());

    std::vector<std::string> commands;
    for (int round = 0; round < 8; ++round) {
        ap_buffer data{};
        REQUIRE(ap_client_take_output(client, &data) == AP_OK);
        if (data.size != 0) REQUIRE_MESSAGE(ap_server_receive(server, data.data, data.size, now) == AP_OK, lastError());
        ap_buffer_free(&data);

        ap_buffer json{};
        REQUIRE(ap_server_take_commands(server, &json) == AP_OK);
        const std::string taken = take(json);
        if (taken != "[]") commands.push_back(taken);
        // Zarizeni relay nezna: prazdny vysledek "ok" (zadny ucet, nic nedokonceneho).
        const std::string ok = R"({"status":"ok"})";
        if (taken.find("\"lookup_device\"") != std::string::npos) {
            REQUIRE_MESSAGE(ap_server_complete(server, 1, bytes(ok), ok.size(), now) == AP_OK, lastError());
        }
        if (taken.find("\"session_ready\"") != std::string::npos) {
            REQUIRE_MESSAGE(ap_server_complete(server, 2, bytes(ok), ok.size(), now) == AP_OK, lastError());
        }

        REQUIRE(ap_server_take_output(server, &data) == AP_OK);
        if (data.size != 0) REQUIRE_MESSAGE(ap_client_receive(client, data.data, data.size, now) == AP_OK, lastError());
        ap_buffer_free(&data);
    }
    REQUIRE(commands.size() == 2);
    CHECK(commands[0].find("\"awaits_result\":true") != std::string::npos);

    ap_buffer json{};
    // GD2-15: NULL vystup frontu nevybere (udalosti se neztrati).
    CHECK(ap_client_take_events(client, nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_server_take_commands(server, nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_take_log(client, nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_take_output(client, nullptr) == AP_INVALID_ARGUMENT);
    // Jmeno pred registraci (od 10500): NULL jmeno a neplatne jmeno jsou chyby.
    CHECK(ap_client_set_own_device_name(client, nullptr, now) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_set_own_device_name(client, "", now) == AP_INVALID_ARGUMENT);
    REQUIRE(ap_client_take_events(client, &json) == AP_OK);
    const std::string events = take(json);
    CHECK(events.find("\"event\":\"hello_completed\"") != std::string::npos);
    CHECK(events.find("\"device_state\":\"unregistered\"") != std::string::npos);
    REQUIRE(ap_client_state(client, &json) == AP_OK);
    CHECK(take(json).find("\"state\":\"ready\"") != std::string::npos);
    REQUIRE(ap_server_state(server, &json) == AP_OK);
    CHECK(take(json).find("\"hello_done\":true") != std::string::npos);

    // Log obou stran lezi ve fronte sveho objektu; druhe cteni je prazdne.
    REQUIRE(ap_server_take_log(server, &json) == AP_OK);
    const std::string server_log = take(json);
    CHECK(server_log.find("\\\"event\\\":\\\"connect\\\"") != std::string::npos);
    REQUIRE(ap_server_take_log(server, &json) == AP_OK);
    CHECK(take(json) == "[]");
    REQUIRE(ap_client_take_log(client, &json) == AP_OK);
    const std::string client_log = take(json);
    CHECK(client_log != "[]");
    // Cas zaznamu je cas predany volanim (now_ms * 1000), ne systemove hodiny: kazdy zaznam ho nese.
    const auto all_at = [](const std::string& log, const std::string& stamp) {
        size_t records = 0, stamped = 0;
        for (size_t at = log.find("\"timestamp_us\":"); at != std::string::npos; at = log.find("\"timestamp_us\":", at + 1)) {
            ++records;
            if (log.compare(at, stamp.size(), stamp) == 0) ++stamped;
        }
        return records != 0 && records == stamped;
    };
    CHECK(all_at(server_log, "\"timestamp_us\":1797120000000000}"));
    CHECK(all_at(client_log, "\"timestamp_us\":1797120000000000}"));

    // Oznameni, ktere stavu zarizeni nepatri, neni u offer_notification chyba (u notify ano).
    const std::string update = R"({"type":"device_add_resolved","pairing_id":")" + std::string(32, '0') + R"(","outcome":"expired"})";
    int32_t sent = 7;
    REQUIRE_MESSAGE(ap_server_offer_notification(server, bytes(update), update.size(), &sent) == AP_OK, lastError());
    CHECK(sent == 0);
    CHECK(ap_server_notify(server, bytes(update), update.size()) == AP_INVALID_ARGUMENT);
    CHECK(ap_server_offer_notification(server, bytes(update), update.size(), nullptr) == AP_INVALID_ARGUMENT);
    const std::string not_a_notification = R"({"type":"nonsense"})";
    CHECK(ap_server_offer_notification(server, bytes(not_a_notification), not_a_notification.size(), &sent) != AP_OK);

    // Udalost hello_completed nese id rozpracovane operace i samostatne ("" = zadna).
    CHECK(events.find("\"pending_id\":\"\"") != std::string::npos);
    CHECK(events.find("\"pending\":null") != std::string::npos);

    // Operace s casem zapisuji cas volani do logu; discard bez rozpracovaneho pridani je chyba stavu.
    CHECK(ap_client_discard_device_add_at(client, now + 5000) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_discard_device_add(client) == AP_INVALID_ARGUMENT);

    // Operace ve spatnem stavu a nahoda bez fronty jsou chyby volajiciho.
    CHECK(ap_client_confirm_registration(client, "492817", now) != AP_OK);
    CHECK_FALSE(lastError().empty());
    const uint8_t random[4] = {1, 2, 3, 4};
    CHECK(ap_client_push_random(client, random, sizeof random) == AP_INVALID_ARGUMENT);
    CHECK(ap_server_close(server, "nonsense") == AP_INVALID_ARGUMENT);
    CHECK(ap_server_transport_closed(server, "nonsense") == AP_INVALID_ARGUMENT);

    // Relace: neregistrovane zarizeni ji nezalozi; udalost musi byt connect_accepted / incoming_session_received.
    ap_session* session = nullptr;
    const std::string accepted = R"({"event":"connect_accepted","target_device_id":")" + std::string(64, 'a') +
                                 R"(","session_id":")" + std::string(32, 'b') + R"(","session_token":")" +
                                 std::string(64, 'c') + R"(","leg_node":"1"})";
    CHECK(ap_client_open_session(client, bytes(accepted), accepted.size(), now, &session) == AP_INVALID_ARGUMENT);
    CHECK(session == nullptr);
    CHECK(lastError().find("not registered") != std::string::npos);
    const std::string other_event = R"({"event":"hello_completed"})";
    CHECK(ap_client_open_session(client, bytes(other_event), other_event.size(), now, &session) == AP_INVALID_ARGUMENT);
    CHECK(ap_client_open_session(client, bytes(accepted), accepted.size(), now, nullptr) == AP_INVALID_ARGUMENT);
    const std::string no_account = R"({"role":"caller","session_id":")" + std::string(32, 'b') + R"(","session_token":")" +
                                   std::string(64, 'c') + R"(","peer_device_id":")" + std::string(64, 'a') + R"("})";
    CHECK(ap_session_create(bytes(no_account), no_account.size(), keys, now, &session) == AP_INVALID_ARGUMENT);
    CHECK(session == nullptr);
    CHECK(ap_session_receive(nullptr, random, sizeof random, now) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_send(nullptr, random, sizeof random) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_close(nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_transport_closed(nullptr, "peer") == AP_INVALID_ARGUMENT);
    ap_session_free(nullptr);

    // Poruseni protokolu transportu (napr. textova zprava WebSocketu) ma vlastni duvod.
    CHECK(ap_server_transport_closed(server, "protocol") == AP_OK);
    REQUIRE(ap_server_state(server, &json) == AP_OK);
    CHECK(take(json).find("\"close_reason\":\"protocol_error\"") != std::string::npos);
    REQUIRE(ap_server_take_log(server, &json) == AP_OK);
    CHECK(take(json).find("\\\"reason\\\":\\\"protocol_error\\\"") != std::string::npos);
    CHECK(ap_client_transport_closed(client, "protocol") == AP_OK);
    REQUIRE(ap_client_state(client, &json) == AP_OK);
    CHECK(take(json).find("\"close_reason\":\"protocol_error\"") != std::string::npos);

    ap_client_free(client);
    ap_server_free(server);
    ap_device_keys_free(keys);
}

TEST_CASE("ap_c: network functions - arguments, a connection to a closed port, close and free") {
    ap_buffer buffer{};
    ap_buffer data{};
    ap_connection* connection = nullptr;
    ap_session_connection* session = nullptr;

    // NULL a spatne argumenty.
    CHECK(ap_relay_compat(nullptr, "0.1.0", nullptr, 0, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_relay_compat("https://relay.example.org", "0.1.0", nullptr, 0, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_relay_compat("relay.example.org", "not-a-version", nullptr, 0, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(buffer.data == nullptr);
    const std::string no_verify = R"({"verify":false})";   // overeni certifikatu vypnout nejde
    CHECK(ap_relay_compat("relay.example.org", "0.1.0", bytes(no_verify), no_verify.size(), &buffer) == AP_INVALID_ARGUMENT);
    CHECK(lastError().find("verify") != std::string::npos);
    CHECK(ap_connection_open(nullptr, 0, nullptr, &connection) == AP_INVALID_ARGUMENT);
    CHECK(ap_connection_wait_events(nullptr, 0, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_connection_state(nullptr, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_connection_start_registration(nullptr, "tomas@firma.cz") == AP_INVALID_ARGUMENT);
    CHECK(ap_connection_open_session(nullptr, nullptr, 0, &session) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_connection_wait(nullptr, 0, &buffer, &data) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_connection_send(nullptr, nullptr, 0) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_connection_close(nullptr) == AP_INVALID_ARGUMENT);
    ap_connection_free(nullptr);
    ap_session_connection_free(nullptr);

    ap_buffer service_public{};
    {
        ap_buffer service_private{};
        REQUIRE(ap_service_key_generate(&service_private) == AP_OK);
        REQUIRE(ap_service_public_key(service_private.data, service_private.size, &service_public) == AP_OK);
        ap_buffer_free(&service_private);
    }
    ap_device_keys* keys = nullptr;
    REQUIRE(ap_device_keys_generate(&keys) == AP_OK);
    const std::string device =
        R"("service_key":")" + hex(service_public) + R"(","realm":"ap","device_info":{"device_name":"PC-pracovna",)"
        R"("device_class":"computer","role":"both","os_account":"tomas","os_version":"Windows 11","ap_version":"1.0.0"})";
    ap_buffer_free(&service_public);

    // Chybi relay; fronta nahody ke spojeni nepatri.
    const std::string no_relay = "{" + device + "}";
    CHECK(ap_connection_open(bytes(no_relay), no_relay.size(), keys, &connection) == AP_INVALID_ARGUMENT);
    CHECK(connection == nullptr);
    const std::string with_random = R"({"relay":"127.0.0.1:1","random":"00",)" + device + "}";
    CHECK(ap_connection_open(bytes(with_random), with_random.size(), keys, &connection) == AP_INVALID_ARGUMENT);

    // Na portu 1 smycky nikdo neposloucha: spojeni se otevre (vlakno bezi), pokus selze, zavreni je hned.
    const std::string config = R"({"relay":"127.0.0.1:1","transport":{"connect_timeout_ms":5000},)" + device + "}";
    REQUIRE_MESSAGE(ap_connection_open(bytes(config), config.size(), keys, &connection) == AP_OK, lastError());
    REQUIRE(connection != nullptr);
    std::string events;
    for (int round = 0; round < 100 && events.find("link_connect_failed") == std::string::npos; ++round) {
        REQUIRE(ap_connection_wait_events(connection, 200, &buffer) == AP_OK);
        events += take(buffer);
    }
    CHECK(events.find(R"("event":"link_connecting")") != std::string::npos);
    CHECK(events.find(R"("event":"link_connect_failed")") != std::string::npos);
    CHECK(events.find(R"("reason":"tcp")") != std::string::npos);
    // Linka neni otevrena: operace selze hned chybou IO.
    CHECK(ap_connection_start_registration(connection, "tomas@firma.cz") == AP_IO);
    CHECK(ap_connection_send_hello(connection) == AP_IO);
    CHECK(ap_connection_reconnect_now(connection) == AP_OK);
    REQUIRE(ap_connection_state(connection, &buffer) == AP_OK);
    const std::string state = take(buffer);
    CHECK(state.find(R"("relay":"127.0.0.1:1")") != std::string::npos);
    CHECK(state.find(R"("state":"closed")") != std::string::npos);
    REQUIRE(ap_connection_take_log(connection, &buffer) == AP_OK);
    CHECK(take(buffer).find("control_connect_failed") != std::string::npos);

    CHECK(ap_connection_close(connection) == AP_OK);
    CHECK(ap_connection_close(connection) == AP_OK);
    REQUIRE(ap_connection_wait_events(connection, 0, &buffer) == AP_OK);
    CHECK(take(buffer).find("connection_stopped") != std::string::npos);
    REQUIRE(ap_connection_state(connection, &buffer) == AP_OK);
    CHECK(take(buffer).find(R"("link":"stopped")") != std::string::npos);
    ap_connection_free(connection);
    ap_device_keys_free(keys);
}

TEST_CASE("ap_c: ap_same_device_name - pravidlo nahrazeni seznamu, chybne argumenty (od 10600)") {
    CHECK(ap_api_version() >= 10600u);
    int32_t same = -1;
    REQUIRE(ap_same_device_name("Office-PC", "office-pc", &same) == AP_OK);
    CHECK(same == 1);
    REQUIRE(ap_same_device_name("\xC4\x8Cte\xC4\x8Dka", "\xC4\x8DTE\xC4\x8C" "KA", &same) == AP_OK);
    CHECK(same == 1);
    REQUIRE(ap_same_device_name("PC", "PC2", &same) == AP_OK);
    CHECK(same == 0);
    REQUIRE(ap_same_device_name("\xCE\xA9", "\xCF\x89", &same) == AP_OK);
    CHECK(same == 0);
    same = -1;
    CHECK(ap_same_device_name(nullptr, "a", &same) == AP_INVALID_ARGUMENT);
    CHECK(same == 0);
    CHECK(ap_same_device_name("a", nullptr, &same) == AP_INVALID_ARGUMENT);
    CHECK(ap_same_device_name("a", "a", nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_same_device_name("\xC3", "a", &same) == AP_INVALID_ARGUMENT);   // neuplne UTF-8
}

TEST_CASE("c_api: NULL buffer s nenulovou delkou vraci AP_INVALID_ARGUMENT") {
    ap_device_keys* keys = nullptr;
    ap_buffer       buffer{};
    CHECK(ap_device_keys_from_serialized(nullptr, 16, &keys) == AP_INVALID_ARGUMENT);
    CHECK(keys == nullptr);
    CHECK(ap_service_public_key(nullptr, 32, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_device_list_describe(nullptr, 10, &buffer) == AP_INVALID_ARGUMENT);
    CHECK(ap_event_encode("e2e_closed", nullptr, 5, &buffer) == AP_INVALID_ARGUMENT);

    REQUIRE(ap_device_keys_generate(&keys) == AP_OK);
    ap_client* client = nullptr;
    CHECK(ap_client_create(nullptr, 10, keys, 0, &client) == AP_INVALID_ARGUMENT);
    ap_session* session = nullptr;
    CHECK(ap_session_create(nullptr, 10, keys, 0, &session) == AP_INVALID_ARGUMENT);
    ap_server* server = nullptr;
    CHECK(ap_server_create(nullptr, 10, 0, &server) == AP_INVALID_ARGUMENT);
    ap_connection* connection = nullptr;
    CHECK(ap_connection_open(nullptr, 10, keys, &connection) == AP_INVALID_ARGUMENT);
    ap_device_keys_free(keys);
}

TEST_CASE("c_api: ap_device_keys_callbacks, ap_device_open_with_keys and ap_device_set_primary_pin") {
    auto fromHex = [](const std::string& s) {
        std::vector<uint8_t> out;
        auto nib = [](char c) -> uint8_t {
            if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
            return static_cast<uint8_t>(c - 'a' + 10);
        };
        for (size_t i = 0; i + 1 < s.size(); i += 2) {
            out.push_back(static_cast<uint8_t>((nib(s[i]) << 4) | nib(s[i + 1])));
        }
        return out;
    };
    auto extractField = [](const std::string& json, const std::string& key) {
        const std::string needle = "\"" + key + "\":\"";
        const size_t pos = json.find(needle);
        REQUIRE(pos != std::string::npos);
        const size_t start = pos + needle.size();
        const size_t end = json.find('"', start);
        REQUIRE(end != std::string::npos);
        return json.substr(start, end - start);
    };

    // Obtain valid P-256 uncompressed public keys (65 B SEC1) via ap_device_keys_generate.
    ap_device_keys* sw_keys = nullptr;
    REQUIRE(ap_device_keys_generate(&sw_keys) == AP_OK);
    ap_buffer sw_desc{};
    REQUIRE(ap_device_keys_describe(sw_keys, &sw_desc) == AP_OK);
    const std::string desc_json = take(sw_desc);
    const std::vector<uint8_t> pub_sign = fromHex(extractField(desc_json, "signing_key"));
    const std::vector<uint8_t> pub_agree = fromHex(extractField(desc_json, "key_agreement_key"));
    const std::string expected_device_id = extractField(desc_json, "device_id");
    REQUIRE(pub_sign.size() == 65);
    REQUIRE(pub_agree.size() == 65);
    ap_device_keys_free(sw_keys);

    struct MockHsm {
        std::vector<uint8_t> sign_pub;
        std::vector<uint8_t> agree_pub;
        int                  sign_calls = 0;
        int                  agree_calls = 0;
        int*                 destroy_counter = nullptr;
        bool                 fail_sign = false;
    };

    auto makeCallbacks = [&](MockHsm* ctx) {
        ap_device_keys_callbacks cb{};
        cb.signing_public_key = [](void* ud, uint8_t* out, size_t cap) -> int32_t {
            auto* m = static_cast<MockHsm*>(ud);
            if (out == nullptr || cap < 65) return AP_INVALID_ARGUMENT;
            std::memcpy(out, m->sign_pub.data(), 65);
            return AP_OK;
        };
        cb.agreement_public_key = [](void* ud, uint8_t* out, size_t cap) -> int32_t {
            auto* m = static_cast<MockHsm*>(ud);
            if (out == nullptr || cap < 65) return AP_INVALID_ARGUMENT;
            std::memcpy(out, m->agree_pub.data(), 65);
            return AP_OK;
        };
        cb.sign = [](void* ud, const uint8_t* msg, size_t msg_len, uint8_t* out, size_t cap) -> int32_t {
            auto* m = static_cast<MockHsm*>(ud);
            if (msg == nullptr || out == nullptr || cap < 64) return AP_INVALID_ARGUMENT;
            (void)msg_len;
            ++m->sign_calls;
            if (m->fail_sign) return AP_DEVICE;
            std::memset(out, 0x5A, 64);
            return AP_OK;
        };
        cb.agree = [](void* ud, const uint8_t* peer, size_t peer_len, uint8_t* out, size_t cap) -> int32_t {
            auto* m = static_cast<MockHsm*>(ud);
            if (peer == nullptr || peer_len != 65 || out == nullptr || cap < 32) return AP_INVALID_ARGUMENT;
            ++m->agree_calls;
            std::memset(out, 0x7B, 32);
            return AP_OK;
        };
        cb.key_store_name = [](void*) -> const char* { return "mock_hsm"; };
        cb.user_data = ctx;
        cb.destroy = [](void* ud) {
            auto* m = static_cast<MockHsm*>(ud);
            if (m->destroy_counter != nullptr) ++(*m->destroy_counter);
            delete m;
        };
        return cb;
    };

    // Null / invalid callbacks are rejected cleanly without invoking destroy.
    ap_device_keys* hw_keys = nullptr;
    CHECK(ap_device_keys_from_callbacks(nullptr, &hw_keys) == AP_INVALID_ARGUMENT);
    ap_device_keys_callbacks incomplete{};
    CHECK(ap_device_keys_from_callbacks(&incomplete, &hw_keys) == AP_INVALID_ARGUMENT);

    // Valid HW callbacks: describe works, serialize_for_tests returns AP_UNSUPPORTED, free calls destroy.
    int destroyed = 0;
    auto* ctx1 = new MockHsm{pub_sign, pub_agree, 0, 0, &destroyed, false};
    ap_device_keys_callbacks cb1 = makeCallbacks(ctx1);
    REQUIRE_MESSAGE(ap_device_keys_from_callbacks(&cb1, &hw_keys) == AP_OK, lastError());
    REQUIRE(hw_keys != nullptr);

    ap_buffer buf{};
    CHECK(ap_device_keys_serialize_for_tests(hw_keys, &buf) == AP_UNSUPPORTED);
    REQUIRE_MESSAGE(ap_device_keys_describe(hw_keys, &buf) == AP_OK, lastError());
    const std::string hw_desc = take(buf);
    CHECK(extractField(hw_desc, "device_id") == expected_device_id);
    // Od 10800 describe nepodepisuje (podpis bez uctu uz neplati); podpis da az describe_for_account.
    CHECK(hw_desc.find("key_agreement_signature") == std::string::npos);
    CHECK(ctx1->sign_calls == 0);
    REQUIRE_MESSAGE(ap_device_keys_describe_for_account(hw_keys, "ap", "u_0123456789abcdef0123456789abcdef", &buf) == AP_OK,
                    lastError());
    (void)take(buf);
    CHECK(ctx1->sign_calls == 1);
    ap_device_keys_free(hw_keys);
    CHECK(destroyed == 1);

    // ap_device_open_with_keys + ap_device_set_primary_pin.
    const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "ithaca_test_ap_c_hw_keys";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    const std::string opts = std::string(R"({"profile":")") + tmp.generic_string() + R"(","log":false})";

    int dev_destroyed = 0;
    auto* ctx2 = new MockHsm{pub_sign, pub_agree, 0, 0, &dev_destroyed, false};
    ap_device_keys_callbacks cb2 = makeCallbacks(ctx2);
    ap_device* dev = nullptr;
    REQUIRE_MESSAGE(ap_device_open_with_keys(bytes(opts), opts.size(), &cb2, &dev) == AP_OK, lastError());
    REQUIRE(dev != nullptr);

    REQUIRE_MESSAGE(ap_device_status(dev, &buf) == AP_OK, lastError());
    const std::string status_json = take(buf);
    CHECK(extractField(status_json, "key_store") == "mock_hsm");
    CHECK(extractField(status_json, "device_id") == expected_device_id);

    // Zero-TOFU primary pin C API checks.
    uint8_t zero_pin[32]{};
    uint8_t good_pin[32]{};
    std::memset(good_pin, 0x3C, sizeof(good_pin));
    CHECK(ap_device_set_primary_pin(dev, zero_pin, 32) == AP_INVALID_ARGUMENT);
    CHECK(ap_device_set_primary_pin(dev, good_pin, 16) == AP_INVALID_ARGUMENT);
    CHECK(ap_device_set_primary_pin(dev, good_pin, 32) == AP_OK);
    CHECK(ap_device_set_primary_pin(dev, nullptr, 0) == AP_OK);

    // REV-HIGH-01: pri selhani ap_device_open_with_keys (profil je uz zamceny -> AP_BUSY) se destroy NEVOLA!
    int busy_destroyed = 0;
    auto* ctx_busy = new MockHsm{pub_sign, pub_agree, 0, 0, &busy_destroyed, false};
    ap_device_keys_callbacks cb_busy = makeCallbacks(ctx_busy);
    ap_device* dev_busy = nullptr;
    CHECK(ap_device_open_with_keys(bytes(opts), opts.size(), &cb_busy, &dev_busy) == AP_BUSY);
    CHECK(dev_busy == nullptr);
    CHECK(busy_destroyed == 0);
    delete ctx_busy;

    // Strukturovana diagnostika posledni chyby po AP_BUSY.
    REQUIRE(ap_last_error_json(&buf) == AP_OK);
    const std::string err_json = take(buf);
    CHECK(extractField(err_json, "error_name") == "Busy");
    CHECK(extractField(err_json, "category") == "transient");

    // U softwarovych klicu nebo NULL delete_keys vraci mazani AP_UNSUPPORTED.
    CHECK(ap_device_delete_hardware_keys(dev) == AP_UNSUPPORTED);

    ap_device_free(dev);
    CHECK(dev_destroyed == 1);

    // Callback delete_keys + Low-S normalizace v CallbackDeviceKeys::sign + ap_p256_der_to_raw64.
    static int s_deleted_count = 0;
    s_deleted_count = 0;
    static std::vector<uint8_t> s_high_s_sig;
    s_high_s_sig = fromHex(
        "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
        "f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8");
    int del_destroyed = 0;
    auto* ctx3 = new MockHsm{pub_sign, pub_agree, 0, 0, &del_destroyed, false};
    ap_device_keys_callbacks cb3 = makeCallbacks(ctx3);
    cb3.sign = [](void*, const uint8_t*, size_t, uint8_t* out, size_t cap) -> int32_t {
        if (out == nullptr || cap < 64) return AP_INVALID_ARGUMENT;
        // Vratime High-S podpis z RFC 6979 A.2.5 ("sample"); C API ho musi znormalizovat na Low-S.
        std::memcpy(out, s_high_s_sig.data(), 64);
        return AP_OK;
    };
    cb3.delete_keys = [](void*) -> int32_t {
        ++s_deleted_count;
        return AP_OK;
    };

    ap_device_keys* hw3 = nullptr;
    REQUIRE_MESSAGE(ap_device_keys_from_callbacks(&cb3, &hw3) == AP_OK, lastError());
    REQUIRE(ap_device_keys_describe_for_account(hw3, "ap", "u_0123456789abcdef0123456789abcdef", &buf) == AP_OK);
    const std::string desc3 = take(buf);
    CHECK(extractField(desc3, "key_agreement_signature") ==
          "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
          "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9");
    CHECK(ap_device_keys_delete_hardware(hw3) == AP_OK);
    CHECK(s_deleted_count == 1);
    ap_device_keys_free(hw3);
    CHECK(del_destroyed == 1);

    // ap_device_delete_hardware_keys s nastavenym delete_keys callbackem.
    int dev4_destroyed = 0;
    auto* ctx4 = new MockHsm{pub_sign, pub_agree, 0, 0, &dev4_destroyed, false};
    ap_device_keys_callbacks cb4 = makeCallbacks(ctx4);
    cb4.delete_keys = [](void*) -> int32_t {
        ++s_deleted_count;
        return AP_OK;
    };
    ap_device* dev4 = nullptr;
    REQUIRE_MESSAGE(ap_device_open_with_keys(bytes(opts), opts.size(), &cb4, &dev4) == AP_OK, lastError());
    CHECK(ap_device_delete_hardware_keys(dev4) == AP_OK);
    CHECK(s_deleted_count == 2);
    CHECK(ap_device_set_invisible(dev4, 1) == AP_OK);
    uint8_t sec_pin[32]{};
    std::memset(sec_pin, 0x4D, sizeof(sec_pin));
    CHECK(ap_device_set_secondary_relay(dev4, "backup.example.org:443", sec_pin, sizeof(sec_pin)) == AP_OK);
    CHECK(ap_device_set_secondary_relay(dev4, nullptr, nullptr, 0) == AP_OK);
    ap_device_free(dev4);
    CHECK(dev4_destroyed == 1);

    // ap_p256_der_to_raw64: platny High-S DER -> 64B Low-S, neplatny DER -> AP_FORMAT.
    const std::vector<uint8_t> der_sig = fromHex(
        "3046022100efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
        "022100f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8");
    REQUIRE(ap_p256_der_to_raw64(der_sig.data(), der_sig.size(), &buf) == AP_OK);
    CHECK(buf.size == 64);
    const std::vector<uint8_t> expected_raw = fromHex(
        "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
        "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9");
    CHECK(std::memcmp(buf.data, expected_raw.data(), 64) == 0);
    ap_buffer_free(&buf);
    const uint8_t bad_der[] = {0x30, 0x06, 0x02, 0x01, 0x80, 0x02, 0x01, 0x01};
    CHECK(ap_p256_der_to_raw64(bad_der, sizeof(bad_der), &buf) == AP_FORMAT);

    std::filesystem::remove_all(tmp, ec);
}

TEST_CASE("ap_c: c_buffer.h a ap_c.h v jednom prekladu v obou poradich; ap_device_session_wake s NULL") {
    CHECK(ap_c_header_order_check() == 1);
    // Jeden typ: buffer deklarovany pres c_buffer.h plni i uvolnuje libap.
    ap_buffer name{};
    REQUIRE(ap_last_error(&name) == AP_OK);
    ap_buffer_free(&name);
    CHECK(name.data == nullptr);
    CHECK(ithaca::cResultCode(ithaca::ErrorCode::Timeout) == AP_TIMEOUT);
    CHECK(ap_api_version() == AP_API_VERSION);
    CHECK(ap_api_version() >= 10100u);
    CHECK(ap_device_session_wake(nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_session_connection_wake(nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_api_version() >= 10200u);
    const uint8_t id[16] = {};
    CHECK(ap_client_confirm_pairing_sas(nullptr, id, sizeof(id), 0) == AP_INVALID_ARGUMENT);
    CHECK(ap_device_confirm_pairing_sas(nullptr, id, sizeof(id)) == AP_INVALID_ARGUMENT);
    CHECK(ap_connection_confirm_pairing_sas(nullptr, id, sizeof(id)) == AP_INVALID_ARGUMENT);
}

TEST_CASE("ap_c: ap_device_self_user_key a ap_device_profile_created (od 10300)") {
    CHECK(ap_api_version() >= 10500u);
    ap_buffer key{};
    int32_t   created = 7;
    CHECK(ap_device_self_user_key(nullptr, &key) == AP_INVALID_ARGUMENT);
    CHECK(key.data == nullptr);
    CHECK(ap_device_profile_created(nullptr, &created) == AP_INVALID_ARGUMENT);
    CHECK(created == 0);

    const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "ithaca_test_ap_c_self_user_key";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    const std::string opts = std::string(R"({"profile":")") + tmp.generic_string() + R"(","log":false})";
    for (int run = 0; run < 2; ++run) {
        ap_device* device = nullptr;
        REQUIRE_MESSAGE(ap_device_open(bytes(opts), opts.size(), &device) == AP_OK, lastError());
        created = 7;
        REQUIRE(ap_device_profile_created(device, &created) == AP_OK);
        CHECK(created == (run == 0 ? 1 : 0));   // prvni otevreni profil zalozi, druhe ho nacte
        CHECK(ap_device_profile_created(device, nullptr) == AP_INVALID_ARGUMENT);
        // Profil bez uctu: chyba, ne prazdny buffer.
        CHECK(ap_device_self_user_key(device, &key) == AP_NOT_FOUND);
        CHECK(key.data == nullptr);
        CHECK(key.size == 0u);
        CHECK(ap_device_self_user_key(device, nullptr) == AP_INVALID_ARGUMENT);
        // Od 10400: seznam zarizeni jen s uctem; stav nese pairing_id (null) a volbu user_disconnected.
        ap_buffer list{};
        CHECK(ap_device_signed_device_list(device, &list) == AP_NOT_FOUND);
        CHECK(list.data == nullptr);
        CHECK(ap_device_signed_device_list(device, nullptr) == AP_INVALID_ARGUMENT);
        CHECK(ap_device_signed_device_list(nullptr, &list) == AP_INVALID_ARGUMENT);
        ap_buffer status{};
        REQUIRE(ap_device_status(device, &status) == AP_OK);
        const std::string status_json = take(status);
        CHECK(status_json.find("\"pairing_id\":null") != std::string::npos);
        CHECK(status_json.find("\"connection.user_disconnected\":false") != std::string::npos);
        // Od 10500: box vysledku pozvanky 1..256 B (kontrola pred spojenim), NULL = chyba.
        const uint8_t handle[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        const std::vector<uint8_t> big(257, 1);
        CHECK(ap_device_invite_done_box(device, handle, sizeof handle, nullptr, 4) == AP_INVALID_ARGUMENT);
        CHECK(ap_device_invite_done_box(device, handle, sizeof handle, big.data(), 0) == AP_INVALID_ARGUMENT);
        CHECK(ap_device_invite_done_box(device, handle, sizeof handle, big.data(), big.size()) == AP_INVALID_ARGUMENT);
        CHECK(ap_device_invite_done_box(device, handle, 7, big.data(), 16) == AP_INVALID_ARGUMENT);
        CHECK(ap_device_invite_done_box(nullptr, handle, sizeof handle, big.data(), 16) == AP_INVALID_ARGUMENT);
        CHECK(ap_device_invite_done_box(device, handle, sizeof handle, big.data(), 16) != AP_OK);   // bez spojeni
        ap_device_free(device);
    }
    std::filesystem::remove_all(tmp, ec);
}

TEST_CASE("ap_c: ap_device_connect_to_retry_after - argumenty a odmitnuti bez spojeni (od 10900)") {
    CHECK(ap_api_version() >= 10900u);
    const uint8_t       target[32] = {7};
    ap_device_session*  session = nullptr;
    int32_t             failure = -1;
    uint32_t            retry_after = 99;
    CHECK(ap_device_connect_to_retry_after(nullptr, target, sizeof target, "chat", 0, &session, &failure, &retry_after) ==
          AP_INVALID_ARGUMENT);
    CHECK(failure == 9);   // other
    CHECK(retry_after == 0u);

    const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "ithaca_test_ap_c_connect_retry_after";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    const std::string opts = std::string(R"({"profile":")") + tmp.generic_string() + R"(","log":false})";
    ap_device* device = nullptr;
    REQUIRE_MESSAGE(ap_device_open(bytes(opts), opts.size(), &device) == AP_OK, lastError());
    CHECK(ap_device_connect_to_retry_after(device, target, sizeof target, "chat", 0, &session, &failure, nullptr) ==
          AP_INVALID_ARGUMENT);
    CHECK(ap_device_connect_to_retry_after(device, target, 31, "chat", 0, &session, &failure, &retry_after) ==
          AP_INVALID_ARGUMENT);
    CHECK(failure == 2);   // invalid
    retry_after = 99;
    CHECK(ap_device_connect_to_retry_after(device, target, sizeof target, "chat", 0, &session, &failure, &retry_after) ==
          AP_IO);   // bez spojeni s relay
    CHECK(failure == 1);   // not_connected
    CHECK(retry_after == 0u);
    CHECK(session == nullptr);
    ap_device_free(device);
    std::filesystem::remove_all(tmp, ec);
}

namespace {

// Hodnota pole "name" (hex) z JSON describe, prevedena na bajty.
std::vector<uint8_t> hexField(const std::string& json, const std::string& name) {
    const std::string key = "\"" + name + "\":\"";
    const size_t start = json.find(key);
    REQUIRE(start != std::string::npos);
    const size_t from = start + key.size();
    const std::string hex_text = json.substr(from, json.find('"', from) - from);
    std::vector<uint8_t> out;
    for (size_t index = 0; index + 1 < hex_text.size(); index += 2) {
        out.push_back(static_cast<uint8_t>(std::stoi(hex_text.substr(index, 2), nullptr, 16)));
    }
    return out;
}

}  // namespace

TEST_CASE("ap_c: ap-ka/2 a ap-add-account/1 - describe_for_account, overeni pro ucet, podpis uctu (od 10700)") {
    constexpr const char* kRealm = "ap";
    constexpr const char* kUserId = "u_0123456789abcdef0123456789abcdef";
    constexpr const char* kOtherUserId = "u_fedcba9876543210fedcba9876543210";
    ap_device_keys* keys = nullptr;
    REQUIRE(ap_device_keys_generate(&keys) == AP_OK);
    ap_buffer described{};
    REQUIRE(ap_device_keys_describe_for_account(keys, kRealm, kUserId, &described) == AP_OK);
    const std::string json = take(described);
    const std::vector<uint8_t> signing = hexField(json, "signing_key");
    const std::vector<uint8_t> agreement = hexField(json, "key_agreement_key");
    const std::vector<uint8_t> signature = hexField(json, "key_agreement_signature");
    REQUIRE(signing.size() == 65);
    REQUIRE(signature.size() == 64);

    CHECK(ap_verify_key_agreement_signature_for_account(signing.data(), signing.size(), agreement.data(), agreement.size(),
                                                        kRealm, kUserId, signature.data(), signature.size()) == AP_OK);
    CHECK(ap_verify_key_agreement_signature_for_account(signing.data(), signing.size(), agreement.data(), agreement.size(),
                                                        kRealm, kOtherUserId, signature.data(),
                                                        signature.size()) == AP_VERIFICATION_FAILED);
    // ap_device_keys_describe podpis bez uctu (ap-ka/1) nevraci; podpis pro ucet vraci *_for_account.
    REQUIRE(ap_device_keys_describe(keys, &described) == AP_OK);
    CHECK(take(described).find("key_agreement_signature") == std::string::npos);
    CHECK(ap_device_keys_describe_for_account(keys, "Ap", kUserId, &described) == AP_INVALID_ARGUMENT);
    CHECK(described.data == nullptr);
    CHECK(ap_device_keys_describe_for_account(keys, kRealm, nullptr, &described) == AP_INVALID_ARGUMENT);
    CHECK(ap_verify_key_agreement_signature_for_account(signing.data(), signing.size(), agreement.data(), agreement.size(),
                                                        nullptr, kUserId, signature.data(),
                                                        signature.size()) == AP_INVALID_ARGUMENT);

    // ap-add-account/1: uzivatelsky klic z ap_device_keys_serialize_for_tests (prvni skalar = soukromy klic P-256).
    ap_buffer serialized{};
    REQUIRE(ap_device_keys_serialize_for_tests(keys, &serialized) == AP_OK);
    const std::vector<uint8_t> user_private(serialized.data, serialized.data + 32);
    ap_buffer_free(&serialized);
    const std::vector<uint8_t>& user_public = signing;   // verejny klic k prvnimu skalaru
    const std::vector<uint8_t> pairing_id(16, 0x11);
    const std::vector<uint8_t> nonce_a(32, 0x22);
    std::vector<uint8_t> nonce_b(32, 0x33);
    ap_buffer sig{};
    REQUIRE(ap_sign_add_account(user_private.data(), user_private.size(), pairing_id.data(), pairing_id.size(),
                                nonce_a.data(), nonce_a.size(), nonce_b.data(), nonce_b.size(), signing.data(),
                                signing.size(), agreement.data(), agreement.size(), kRealm, kUserId, &sig) == AP_OK);
    REQUIRE(sig.size == 64);
    const std::vector<uint8_t> add(sig.data, sig.data + sig.size);
    ap_buffer_free(&sig);
    auto verify = [&](const std::vector<uint8_t>& b, const char* user_id, size_t pairing_size) {
        return ap_verify_add_account(user_public.data(), user_public.size(), pairing_id.data(), pairing_size,
                                     nonce_a.data(), nonce_a.size(), b.data(), b.size(), signing.data(), signing.size(),
                                     agreement.data(), agreement.size(), kRealm, user_id, add.data(), add.size());
    };
    CHECK(verify(nonce_b, kUserId, 16) == AP_OK);
    CHECK(verify(nonce_b, kOtherUserId, 16) == AP_VERIFICATION_FAILED);
    nonce_b[0] ^= 1;
    CHECK(verify(nonce_b, kUserId, 16) == AP_VERIFICATION_FAILED);
    CHECK(verify(nonce_b, kUserId, 15) == AP_INVALID_ARGUMENT);
    CHECK(ap_sign_add_account(user_private.data(), user_private.size(), pairing_id.data(), pairing_id.size(),
                              nonce_a.data(), nonce_a.size(), nonce_b.data(), nonce_b.size(), signing.data(),
                              signing.size(), agreement.data(), agreement.size(), kRealm, kUserId,
                              nullptr) == AP_INVALID_ARGUMENT);
    ap_device_keys_free(keys);
}

TEST_CASE("ap_c: ap_pbkdf2_hmac_sha256 a ap_pbkdf2_hmac_sha512") {
    CHECK(ap_api_version() == 11500u);
    CHECK(AP_API_VERSION == 11500);
    CHECK(ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED == 1);

    const std::string pwd = "password";
    const std::string salt = "salt";
    ap_buffer out{};

    REQUIRE(ap_pbkdf2_hmac_sha256(bytes(pwd), pwd.size(), bytes(salt), salt.size(), 1, 32, &out) == AP_OK);
    REQUIRE(out.size == 32);
    std::array<uint8_t, 32> expected256{};
    REQUIRE(ithaca::core::parseHexFixed("120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b", expected256));
    CHECK(std::memcmp(out.data, expected256.data(), 32) == 0);
    ap_buffer_free(&out);

    REQUIRE(ap_pbkdf2_hmac_sha512(bytes(pwd), pwd.size(), bytes(salt), salt.size(), 1, 32, &out) == AP_OK);
    REQUIRE(out.size == 32);
    std::array<uint8_t, 32> expected512{};
    REQUIRE(ithaca::core::parseHexFixed("867f70cf1ade02cff3752599a3a53dc4af34c7a669815ae5d513554e1c8cf252", expected512));
    CHECK(std::memcmp(out.data, expected512.data(), 32) == 0);
    ap_buffer_free(&out);

    // Prazdne heslo a sul (NULL, 0) jsou dovolene; chyby argumentu -> AP_INVALID_ARGUMENT.
    REQUIRE(ap_pbkdf2_hmac_sha256(nullptr, 0, nullptr, 0, 1, 32, &out) == AP_OK);
    CHECK(out.size == 32);
    ap_buffer_free(&out);

    CHECK(ap_pbkdf2_hmac_sha256(bytes(pwd), pwd.size(), bytes(salt), salt.size(), 0, 32, &out) == AP_INVALID_ARGUMENT);
    CHECK(ap_pbkdf2_hmac_sha256(bytes(pwd), pwd.size(), bytes(salt), salt.size(), 1, 0, &out) == AP_INVALID_ARGUMENT);
    CHECK(ap_pbkdf2_hmac_sha256(bytes(pwd), pwd.size(), bytes(salt), salt.size(), 1, 32, nullptr) == AP_INVALID_ARGUMENT);
    CHECK(ap_pbkdf2_hmac_sha512(nullptr, 4, bytes(salt), salt.size(), 1, 32, &out) == AP_INVALID_ARGUMENT);
}

TEST_CASE("ap_c: Crockford bitovy proud, STRICT_CI, SHA-256, HMAC-SHA256, UTF-8/NFC a sanitize_filename") {
    ap_buffer out{};

    // Crockford STRICT_CI: prijme mala pismena a pomlcky, ale prisne odmitne I, L, O, U.
    const std::string encoded = "91jp-rv3f";
    REQUIRE(ap_crockford_decode(encoded.data(), encoded.size(), AP_CROCKFORD_STRICT_CI, &out) == AP_OK);
    CHECK(take(out) == "Hello");
    const std::string with_i = "91jp-rv3i";
    CHECK(ap_crockford_decode(with_i.data(), with_i.size(), AP_CROCKFORD_STRICT_CI, &out) == AP_FORMAT);
    CHECK(ap_crockford_decode(encoded.data(), encoded.size(), 99, &out) == AP_INVALID_ARGUMENT);

    // Bitovy Crockford Base32 (MSB-first, 20 bitu = 4 znaky po 2; dolni 4 bity 3. bajtu se nuluji).
    const std::array<uint8_t, 3> bits = {0xAB, 0xCD, 0xEF};
    REQUIRE(ap_crockford_encode_bits(bits.data(), bits.size(), 4, 2, &out) == AP_OK);
    const std::string grouped = take(out);
    CHECK(grouped.size() == 5);   // "XX-XX"
    CHECK(grouped[2] == '-');
    const std::string spaced = " " + grouped + "\n";
    REQUIRE(ap_crockford_decode_bits(spaced.data(), spaced.size(), 4, AP_CROCKFORD_STRICT_CI, 1, &out) == AP_OK);
    REQUIRE(out.size == 3);
    CHECK(out.data[0] == 0xAB);
    CHECK(out.data[1] == 0xCD);
    CHECK(out.data[2] == 0xE0);   // 4 * 5 = 20 bitu -> horni 4 bity (0xE0) zachovany, dolni 4 bity = 0
    ap_buffer_free(&out);
    CHECK(ap_crockford_decode_bits(spaced.data(), spaced.size(), 4, AP_CROCKFORD_STRICT_CI, 0, &out) == AP_FORMAT);
    CHECK(ap_crockford_decode_bits(grouped.data(), grouped.size(), 5, AP_CROCKFORD_CANONICAL, 0, &out) == AP_FORMAT);
    CHECK(ap_crockford_encode_bits(bits.data(), 1, 4, 0, &out) == AP_INVALID_ARGUMENT);

    // Jednorazovy SHA-256 a HMAC-SHA256.
    const std::string abc = "abc";
    REQUIRE(ap_sha256(bytes(abc), abc.size(), &out) == AP_OK);
    REQUIRE(out.size == 32);
    std::array<uint8_t, 32> sha256_abc{};
    REQUIRE(ithaca::core::parseHexFixed("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", sha256_abc));
    CHECK(std::memcmp(out.data, sha256_abc.data(), 32) == 0);
    ap_buffer_free(&out);
    CHECK(ap_sha256(nullptr, 1, &out) == AP_INVALID_ARGUMENT);
    CHECK(ap_sha256(bytes(abc), abc.size(), nullptr) == AP_INVALID_ARGUMENT);

    const std::string key = "Jefe";
    const std::string msg = "what do ya want for nothing?";
    REQUIRE(ap_hmac_sha256(bytes(key), key.size(), bytes(msg), msg.size(), &out) == AP_OK);
    REQUIRE(out.size == 32);
    std::array<uint8_t, 32> hmac_expected{};
    REQUIRE(ithaca::core::parseHexFixed("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", hmac_expected));
    CHECK(std::memcmp(out.data, hmac_expected.data(), 32) == 0);
    ap_buffer_free(&out);
    CHECK(ap_hmac_sha256(nullptr, 1, bytes(msg), msg.size(), &out) == AP_INVALID_ARGUMENT);

    // UTF-8 validace a NFC normalizace (e + U+0301 -> U+00E9).
    const std::string nfd = "caf\x65\xCC\x81";
    const std::string nfc = "caf\xC3\xA9";
    int32_t valid = 0;
    REQUIRE(ap_utf8_is_valid(bytes(nfd), nfd.size(), &valid) == AP_OK);
    CHECK(valid == 1);
    const std::array<uint8_t, 2> bad_utf8 = {0xC0, 0xAF};
    REQUIRE(ap_utf8_is_valid(bad_utf8.data(), bad_utf8.size(), &valid) == AP_OK);
    CHECK(valid == 0);
    CHECK(ap_utf8_is_valid(bytes(nfd), nfd.size(), nullptr) == AP_INVALID_ARGUMENT);

    REQUIRE(ap_utf8_normalize_nfc(bytes(nfd), nfd.size(), &out) == AP_OK);
    CHECK(take(out) == nfc);
    CHECK(ap_utf8_normalize_nfc(bad_utf8.data(), bad_utf8.size(), &out) == AP_FORMAT);
    CHECK(out.data == nullptr);

    // Sanitizace nazvu souboru (traversal, BiDi RLO U+202E, Windows CON).
    const std::string malicious = "../tajny\xE2\x80\xAEgpj.exe";
    REQUIRE(ap_sanitize_filename(bytes(malicious), malicious.size(), 64, "fallback", 8, &out) == AP_OK);
    const std::string safe = take(out);
    CHECK(safe.find('/') == std::string::npos);
    CHECK(safe.find("..") == std::string::npos);
    CHECK(safe.find("\xE2\x80\xAE") == std::string::npos);
    CHECK_FALSE(safe.empty());

    const std::string dots = "...";
    REQUIRE(ap_sanitize_filename(bytes(dots), dots.size(), 0, "vychozi", 7, &out) == AP_OK);
    CHECK(take(out) == "vychozi");
    const std::string con = "CON.txt";
    REQUIRE(ap_sanitize_filename(bytes(con), con.size(), 0, nullptr, 0, &out) == AP_OK);
    CHECK(take(out) != "CON.txt");
}

TEST_CASE("ap_c: strankove a chunkovane AEAD (AES-256-GCM i ChaCha20-Poly1305)") {
    const std::array<uint8_t, 32> master = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
    const std::string domain = "ithaca.test.page";

    ap_buffer subkey_buf{};
    REQUIRE(ap_aead_derive_subkey(master.data(), master.size(), domain.data(), domain.size(), &subkey_buf) == AP_OK);
    REQUIRE(subkey_buf.size == 32);
    const std::vector<uint8_t> subkey(subkey_buf.data, subkey_buf.data + subkey_buf.size);
    ap_buffer_free(&subkey_buf);
    CHECK(ap_aead_derive_subkey(nullptr, 0, domain.data(), domain.size(), &subkey_buf) == AP_INVALID_ARGUMENT);
    CHECK(ap_aead_derive_subkey(master.data(), master.size(), "", 0, &subkey_buf) == AP_INVALID_ARGUMENT);

    const std::string plain = "stranka tajnych dat 12345";
    for (const int32_t alg : {AP_AEAD_AES_256_GCM, AP_AEAD_CHACHA20_POLY1305}) {
        // Strankove AEAD
        ap_buffer record_buf{};
        REQUIRE(ap_aead_seal_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 2, 42,
                                  bytes(plain), plain.size(), alg, &record_buf) == AP_OK);
        REQUIRE(record_buf.size == plain.size() + 28);
        std::vector<uint8_t> record(record_buf.data, record_buf.data + record_buf.size);
        ap_buffer_free(&record_buf);

        ap_buffer opened{};
        REQUIRE(ap_aead_open_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 2, 42,
                                  record.data(), record.size(), alg, &opened) == AP_OK);
        CHECK(take(opened) == plain);

        // Nesoulad AAD (role, page_index, domain) a poruseny tag -> AP_VERIFICATION_FAILED.
        CHECK(ap_aead_open_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 3, 42,
                                record.data(), record.size(), alg, &opened) == AP_VERIFICATION_FAILED);
        CHECK(ap_aead_open_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 2, 43,
                                record.data(), record.size(), alg, &opened) == AP_VERIFICATION_FAILED);
        CHECK(ap_aead_open_page(subkey.data(), subkey.size(), "other.domain", 12, 2, 42,
                                record.data(), record.size(), alg, &opened) == AP_VERIFICATION_FAILED);
        std::vector<uint8_t> tampered = record;
        tampered.back() ^= 0x01;
        CHECK(ap_aead_open_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 2, 42,
                                tampered.data(), tampered.size(), alg, &opened) == AP_VERIFICATION_FAILED);
        CHECK(ap_aead_open_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 2, 42,
                                record.data(), 10, alg, &opened) == AP_INVALID_ARGUMENT);

        // Chunkovane AEAD: vlozeny nahodny nonce (nonce == NULL, size == 0)
        const std::string ctx = "blob-ctx-1";
        ap_buffer chunk_buf{};
        REQUIRE(ap_aead_seal_chunk(subkey.data(), subkey.size(), nullptr, 0, domain.data(), domain.size(),
                                   bytes(ctx), ctx.size(), 7, 1, bytes(plain), plain.size(), alg, &chunk_buf) == AP_OK);
        REQUIRE(chunk_buf.size == plain.size() + 28);
        const std::vector<uint8_t> embedded(chunk_buf.data, chunk_buf.data + chunk_buf.size);
        ap_buffer_free(&chunk_buf);
        REQUIRE(ap_aead_open_chunk(subkey.data(), subkey.size(), nullptr, 0, domain.data(), domain.size(),
                                   bytes(ctx), ctx.size(), 7, 1, embedded.data(), embedded.size(), alg, &opened) == AP_OK);
        CHECK(take(opened) == plain);
        CHECK(ap_aead_open_chunk(subkey.data(), subkey.size(), nullptr, 0, domain.data(), domain.size(),
                                 bytes(ctx), ctx.size(), 7, 0, embedded.data(), embedded.size(), alg, &opened) ==
              AP_VERIFICATION_FAILED);

        // Chunkovane AEAD: deterministicky externi nonce (nonce != NULL, 12 B)
        const std::array<uint8_t, 12> base_nonce = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
        ap_buffer derived_buf{};
        REQUIRE(ap_aead_derive_chunk_nonce(base_nonce.data(), base_nonce.size(), 7, &derived_buf) == AP_OK);
        REQUIRE(derived_buf.size == 12);
        const std::vector<uint8_t> derived(derived_buf.data, derived_buf.data + derived_buf.size);
        ap_buffer_free(&derived_buf);
        CHECK(derived[11] == static_cast<uint8_t>(12u ^ 7u));

        REQUIRE(ap_aead_seal_chunk(subkey.data(), subkey.size(), derived.data(), derived.size(),
                                   domain.data(), domain.size(), bytes(ctx), ctx.size(), 7, 0,
                                   bytes(plain), plain.size(), alg, &chunk_buf) == AP_OK);
        REQUIRE(chunk_buf.size == plain.size() + 16);
        std::vector<uint8_t> ext_ct(chunk_buf.data, chunk_buf.data + chunk_buf.size);
        ap_buffer_free(&chunk_buf);
        REQUIRE(ap_aead_open_chunk(subkey.data(), subkey.size(), derived.data(), derived.size(),
                                   domain.data(), domain.size(), bytes(ctx), ctx.size(), 7, 0,
                                   ext_ct.data(), ext_ct.size(), alg, &opened) == AP_OK);
        CHECK(take(opened) == plain);
        ext_ct.back() ^= 0x80;
        CHECK(ap_aead_open_chunk(subkey.data(), subkey.size(), derived.data(), derived.size(),
                                 domain.data(), domain.size(), bytes(ctx), ctx.size(), 7, 0,
                                 ext_ct.data(), ext_ct.size(), alg, &opened) == AP_VERIFICATION_FAILED);
    }

    // Neplatny algoritmus a neplatny base_nonce.
    ap_buffer bad_out{};
    CHECK(ap_aead_seal_page(subkey.data(), subkey.size(), domain.data(), domain.size(), 0, 0,
                            bytes(plain), plain.size(), 42, &bad_out) == AP_INVALID_ARGUMENT);
    CHECK(ap_aead_derive_chunk_nonce(subkey.data(), 11, 0, &bad_out) == AP_INVALID_ARGUMENT);
}
