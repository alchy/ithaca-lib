// @component apssh_c
// @purpose   Spolecne pomucky zdrojovych souboru C API: zaznam logu a jeho fronty, sdileny logger, prevod chyb a bufferu, cteni konfigurace automatu zarizeni.
// @depends   core, log, apssh_secure, apssh_control, apssh_connection
// @thread    any
//
// Vnitrni hlavicka (neni v include/). Implementace je v apssh_c.cpp; pouziva ji i
// apssh_c_connection.cpp (funkce nad siti).
#pragma once

#include <ithaca/apssh/apssh_c.h>

#include "json_values.h"

#include <ithaca/apssh/connection/control_connection.h>
#include <ithaca/apssh/control/control_client.h>
#include <ithaca/apssh/secure/random_source.h>
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::apssh::c_api {

struct LogRecord {
    long long   timestamp_us = 0;
    std::string channel;
    std::string level;
    std::string message;
};

// Fronta logu, do ktere pise vlakno spojeni a ze ktere cte aplikace (pod zamkem).
struct ThreadLog {
    std::mutex             mutex;
    std::vector<LogRecord> records;
};

// Sdileny logger procesu, do ktereho pise jadro (bez konzole a souboru).
log::Logger& coreLogger();
// Zaznamy logu vznikle na TOMTO vlakne mimo volani C API pujdou do `log` (nullptr = zahazovat).
// Vola vlakno spojeni pri startu a konci.
void setThreadLog(ThreadLog* log) noexcept;
// Zaznamy jako JSON pole [{"timestamp_us","channel","level","message"}]; frontu vyprazdni.
Json takeLogJson(std::vector<LogRecord>& records);

// Zapamatuje text chyby pro apssh_last_error a vrati kod.
int32_t finishCall(const Status& status);
// Spusti telo funkce C API; zadna vyjimka neprojde pres hranici.
template <typename Body>
int32_t guardedCall(Body&& body) noexcept {
    try {
        return finishCall(body());
    } catch (const std::exception& error) {
        try {
            return finishCall(makeError(ErrorCode::Internal, std::string("unexpected exception: ") + error.what()));
        } catch (...) {
            return APSSH_INTERNAL;
        }
    } catch (...) {
        return APSSH_INTERNAL;
    }
}

// Naplni buffer kopii dat (uvolnuje apssh_buffer_free). Chyba: InvalidArgument (NULL), Internal.
Status giveBytes(apssh_buffer* out, crypto::ByteView bytes);
Status giveText(apssh_buffer* out, std::string_view text);
Status giveJson(apssh_buffer* out, const Json& value);
void   resetBuffer(apssh_buffer* out) noexcept;
crypto::ByteView viewOf(const uint8_t* data, size_t size) noexcept;

// Konfigurace automatu zarizeni z JSON (klice jako u apssh_client_create); `random` dostane frontu
// nahody, je-li v konfiguraci. Logger = coreLogger(). reader.finish() vola volajici.
Status readClientConfig(ObjectReader& reader, const apssh_device_keys* keys, control::ControlClient::Config& config,
                        std::unique_ptr<secure::QueuedRandomSource>& random);

// ---- Spolecne funkcim nad siti (implementace v apssh_c_connection.cpp) ----
// Volby transportu z JSON: {"test_root": hex (jen testy), "connect_timeout_ms", "open_timeout_ms"}.
Status readTransport(const Json& value, transport::TransportOptions& options);
// Opakovani pokusu z JSON: {"enabled","first_delay_ms","max_delay_ms"}.
Status readReconnect(const Json& value, transport::ReconnectPolicy& policy);
const char* linkPhaseName(connection::ControlConnection::LinkPhase phase) noexcept;
const char* sessionStateName(control::DeviceSession::State state) noexcept;

}  // namespace ithaca::apssh::c_api
