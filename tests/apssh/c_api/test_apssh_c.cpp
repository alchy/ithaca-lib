// @component apssh_c-tests
// @purpose   Test plocheho C API proti sdilene knihovne: verze, chyby misto vyjimek, NULL argumenty, uvolnovani pameti, kratky tok handshake a hello.
// @depends   apssh_c
#include <doctest.h>

#include <ithaca/apssh/apssh_c.h>

#include <cstring>
#include <string>
#include <vector>

extern "C" unsigned int apssh_c_header_check(void);

namespace {

std::string take(apssh_buffer& buffer) {
    std::string text(reinterpret_cast<const char*>(buffer.data), buffer.size);
    apssh_buffer_free(&buffer);
    return text;
}

std::string lastError() {
    apssh_buffer buffer{};
    REQUIRE(apssh_last_error(&buffer) == APSSH_OK);
    return take(buffer);
}

const uint8_t* bytes(const std::string& text) { return reinterpret_cast<const uint8_t*>(text.data()); }

std::string hex(const apssh_buffer& buffer) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (size_t index = 0; index < buffer.size; ++index) {
        out += digits[buffer.data[index] >> 4];
        out += digits[buffer.data[index] & 15];
    }
    return out;
}

}  // namespace

TEST_CASE("apssh_c: the header compiles as C and reports the version") {
    CHECK(apssh_c_header_check() == APSSH_API_VERSION);
    CHECK(apssh_api_version() == APSSH_API_VERSION);
    CHECK(std::string(apssh_error_name(APSSH_OK)) == "Ok");
    CHECK(std::string(apssh_error_name(APSSH_VERIFICATION_FAILED)) == "VerificationFailed");
    CHECK(std::string(apssh_error_name(-1)) == "Unknown");
    CHECK(std::string(apssh_error_name(1000)) == "Unknown");
}

TEST_CASE("apssh_c: NULL arguments are errors, free functions accept NULL") {
    apssh_buffer buffer{};
    CHECK(apssh_device_keys_generate(nullptr) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_device_keys_describe(nullptr, &buffer) == APSSH_INVALID_ARGUMENT);
    CHECK(buffer.data == nullptr);
    CHECK(apssh_client_take_events(nullptr, &buffer) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_server_take_commands(nullptr, &buffer) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_client_start_registration(nullptr, "tomas@firma.cz", 0) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_server_notify(nullptr, nullptr, 0) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_email_hint(nullptr, &buffer) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_email_hint("tomas@firma.cz", nullptr) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_fingerprint("device", nullptr, 0, &buffer) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_last_error(nullptr) == APSSH_INVALID_ARGUMENT);
    uint64_t wake = 0;
    CHECK(apssh_client_next_wake_ms(nullptr, &wake) == APSSH_INVALID_ARGUMENT);
    apssh_buffer_free(nullptr);
    apssh_buffer_free(&buffer);
    apssh_device_keys_free(nullptr);
    apssh_client_free(nullptr);
    apssh_server_free(nullptr);
}

TEST_CASE("apssh_c: an error leaves the text of the thread and no object") {
    const std::string config = R"({"realm":"apssh","colour":"red"})";
    apssh_device_keys* keys = nullptr;
    REQUIRE(apssh_device_keys_generate(&keys) == APSSH_OK);
    apssh_client* client = reinterpret_cast<apssh_client*>(&keys);
    CHECK(apssh_client_create(bytes(config), config.size(), keys, 0, &client) == APSSH_INVALID_ARGUMENT);
    CHECK(client == nullptr);
    CHECK(lastError().find("config") != std::string::npos);

    const std::string not_json = "{";
    apssh_server* server = nullptr;
    CHECK(apssh_server_create(bytes(not_json), not_json.size(), 0, &server) == APSSH_INVALID_ARGUMENT);
    CHECK(server == nullptr);

    // Uspesne volani text chyby smaze.
    apssh_buffer hint{};
    REQUIRE(apssh_email_hint("tomas@firma.cz", &hint) == APSSH_OK);
    CHECK(take(hint) == "t***@firma.cz");
    CHECK(lastError().empty());
    apssh_device_keys_free(keys);
}

TEST_CASE("apssh_c: handshake and hello between the two automata") {
    apssh_buffer service_private{}, service_public{};
    REQUIRE(apssh_service_key_generate(&service_private) == APSSH_OK);
    REQUIRE(apssh_service_public_key(service_private.data, service_private.size, &service_public) == APSSH_OK);
    apssh_device_keys* keys = nullptr;
    REQUIRE(apssh_device_keys_generate(&keys) == APSSH_OK);

    const std::string client_config =
        R"({"service_key":")" + hex(service_public) + R"(","realm":"apssh","device_info":{"device_name":"PC-pracovna",)"
        R"("device_class":"computer","role":"both","os_account":"tomas","os_version":"Windows 11","apssh_version":"1.0.0"}})";
    const std::string server_config = R"({"service_private_key":")" + hex(service_private) +
                                      R"(","node":"1","client_address":"198.51.100.24"})";
    apssh_buffer_free(&service_private);
    apssh_buffer_free(&service_public);

    const uint64_t now = 1797120000000ULL;
    apssh_client* client = nullptr;
    apssh_server* server = nullptr;
    REQUIRE_MESSAGE(apssh_client_create(bytes(client_config), client_config.size(), keys, now, &client) == APSSH_OK, lastError());
    REQUIRE_MESSAGE(apssh_server_create(bytes(server_config), server_config.size(), now, &server) == APSSH_OK, lastError());

    std::vector<std::string> commands;
    for (int round = 0; round < 8; ++round) {
        apssh_buffer data{};
        REQUIRE(apssh_client_take_output(client, &data) == APSSH_OK);
        if (data.size != 0) REQUIRE_MESSAGE(apssh_server_receive(server, data.data, data.size, now) == APSSH_OK, lastError());
        apssh_buffer_free(&data);

        apssh_buffer json{};
        REQUIRE(apssh_server_take_commands(server, &json) == APSSH_OK);
        const std::string taken = take(json);
        if (taken != "[]") commands.push_back(taken);
        // Zarizeni relay nezna: prazdny vysledek "ok" (zadny ucet, nic nedokonceneho).
        const std::string ok = R"({"status":"ok"})";
        if (taken.find("\"lookup_device\"") != std::string::npos) {
            REQUIRE_MESSAGE(apssh_server_complete(server, 1, bytes(ok), ok.size(), now) == APSSH_OK, lastError());
        }
        if (taken.find("\"session_ready\"") != std::string::npos) {
            REQUIRE_MESSAGE(apssh_server_complete(server, 2, bytes(ok), ok.size(), now) == APSSH_OK, lastError());
        }

        REQUIRE(apssh_server_take_output(server, &data) == APSSH_OK);
        if (data.size != 0) REQUIRE_MESSAGE(apssh_client_receive(client, data.data, data.size, now) == APSSH_OK, lastError());
        apssh_buffer_free(&data);
    }
    REQUIRE(commands.size() == 2);
    CHECK(commands[0].find("\"awaits_result\":true") != std::string::npos);

    apssh_buffer json{};
    REQUIRE(apssh_client_take_events(client, &json) == APSSH_OK);
    const std::string events = take(json);
    CHECK(events.find("\"event\":\"hello_completed\"") != std::string::npos);
    CHECK(events.find("\"device_state\":\"unregistered\"") != std::string::npos);
    REQUIRE(apssh_client_state(client, &json) == APSSH_OK);
    CHECK(take(json).find("\"state\":\"ready\"") != std::string::npos);
    REQUIRE(apssh_server_state(server, &json) == APSSH_OK);
    CHECK(take(json).find("\"hello_done\":true") != std::string::npos);

    // Log obou stran lezi ve fronte sveho objektu; druhe cteni je prazdne.
    REQUIRE(apssh_server_take_log(server, &json) == APSSH_OK);
    const std::string server_log = take(json);
    CHECK(server_log.find("\\\"event\\\":\\\"connect\\\"") != std::string::npos);
    REQUIRE(apssh_server_take_log(server, &json) == APSSH_OK);
    CHECK(take(json) == "[]");
    REQUIRE(apssh_client_take_log(client, &json) == APSSH_OK);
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
    REQUIRE_MESSAGE(apssh_server_offer_notification(server, bytes(update), update.size(), &sent) == APSSH_OK, lastError());
    CHECK(sent == 0);
    CHECK(apssh_server_notify(server, bytes(update), update.size()) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_server_offer_notification(server, bytes(update), update.size(), nullptr) == APSSH_INVALID_ARGUMENT);
    const std::string not_a_notification = R"({"type":"nonsense"})";
    CHECK(apssh_server_offer_notification(server, bytes(not_a_notification), not_a_notification.size(), &sent) != APSSH_OK);

    // Udalost hello_completed nese id rozpracovane operace i samostatne ("" = zadna).
    CHECK(events.find("\"pending_id\":\"\"") != std::string::npos);
    CHECK(events.find("\"pending\":null") != std::string::npos);

    // Operace s casem zapisuji cas volani do logu; discard bez rozpracovaneho pridani je chyba stavu.
    CHECK(apssh_client_discard_device_add_at(client, now + 5000) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_client_discard_device_add(client) == APSSH_INVALID_ARGUMENT);

    // Operace ve spatnem stavu a nahoda bez fronty jsou chyby volajiciho.
    CHECK(apssh_client_confirm_registration(client, "492817", now) != APSSH_OK);
    CHECK_FALSE(lastError().empty());
    const uint8_t random[4] = {1, 2, 3, 4};
    CHECK(apssh_client_push_random(client, random, sizeof random) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_server_close(server, "nonsense") == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_server_transport_closed(server, "nonsense") == APSSH_INVALID_ARGUMENT);

    // Relace: neregistrovane zarizeni ji nezalozi; udalost musi byt connect_accepted / incoming_session_received.
    apssh_session* session = nullptr;
    const std::string accepted = R"({"event":"connect_accepted","target_device_id":")" + std::string(64, 'a') +
                                 R"(","session_id":")" + std::string(32, 'b') + R"(","session_token":")" +
                                 std::string(64, 'c') + R"(","leg_node":"1"})";
    CHECK(apssh_client_open_session(client, bytes(accepted), accepted.size(), now, &session) == APSSH_INVALID_ARGUMENT);
    CHECK(session == nullptr);
    CHECK(lastError().find("not registered") != std::string::npos);
    const std::string other_event = R"({"event":"hello_completed"})";
    CHECK(apssh_client_open_session(client, bytes(other_event), other_event.size(), now, &session) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_client_open_session(client, bytes(accepted), accepted.size(), now, nullptr) == APSSH_INVALID_ARGUMENT);
    const std::string no_account = R"({"role":"caller","session_id":")" + std::string(32, 'b') + R"(","session_token":")" +
                                   std::string(64, 'c') + R"(","peer_device_id":")" + std::string(64, 'a') + R"("})";
    CHECK(apssh_session_create(bytes(no_account), no_account.size(), keys, now, &session) == APSSH_INVALID_ARGUMENT);
    CHECK(session == nullptr);
    CHECK(apssh_session_receive(nullptr, random, sizeof random, now) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_session_send(nullptr, random, sizeof random) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_session_close(nullptr) == APSSH_INVALID_ARGUMENT);
    CHECK(apssh_session_transport_closed(nullptr, "peer") == APSSH_INVALID_ARGUMENT);
    apssh_session_free(nullptr);

    // Poruseni protokolu transportu (napr. textova zprava WebSocketu) ma vlastni duvod.
    CHECK(apssh_server_transport_closed(server, "protocol") == APSSH_OK);
    REQUIRE(apssh_server_state(server, &json) == APSSH_OK);
    CHECK(take(json).find("\"close_reason\":\"protocol_error\"") != std::string::npos);
    REQUIRE(apssh_server_take_log(server, &json) == APSSH_OK);
    CHECK(take(json).find("\\\"reason\\\":\\\"protocol_error\\\"") != std::string::npos);
    CHECK(apssh_client_transport_closed(client, "protocol") == APSSH_OK);
    REQUIRE(apssh_client_state(client, &json) == APSSH_OK);
    CHECK(take(json).find("\"close_reason\":\"protocol_error\"") != std::string::npos);

    apssh_client_free(client);
    apssh_server_free(server);
    apssh_device_keys_free(keys);
}
