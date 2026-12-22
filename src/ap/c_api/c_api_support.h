// @component ap_c
// @purpose   Spolecne pomucky zdrojovych souboru C API: zaznam logu a jeho fronty, sdileny logger, prevod chyb a bufferu, cteni konfigurace automatu zarizeni.
// @depends   core, log, ap_secure, ap_control, ap_connection
// @thread    any
//
// Vnitrni hlavicka (neni v include/). Implementace je v ap_c.cpp; pouziva ji i
// ap_c_connection.cpp (funkce nad siti).
#pragma once

#include <ithaca/ap/ap_c.h>

#include "json_values.h"

#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::c_api {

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

// Zapamatuje text chyby pro ap_last_error a vrati kod.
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
            return AP_INTERNAL;
        }
    } catch (...) {
        return AP_INTERNAL;
    }
}

// Naplni buffer kopii dat (uvolnuje ap_buffer_free). Chyba: InvalidArgument (NULL), Internal.
Status giveBytes(ap_buffer* out, crypto::ByteView bytes);
Status giveText(ap_buffer* out, std::string_view text);
Status giveJson(ap_buffer* out, const Json& value);
void   resetBuffer(ap_buffer* out) noexcept;
Result<crypto::ByteView> viewOf(const uint8_t* data, size_t size);

// Vytvori C++ adapter crypto::DeviceKeys nad C callback vtable (zatim neozbrojeny: destroy se zavola
// az po vyvolani `out_arm()` pri uspesnem dokonceni otevirani); pri uspechu vyplni out_key_store_name.
Result<std::shared_ptr<crypto::DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks,
                                                                   std::string& out_key_store_name,
                                                                   std::function<void()>& out_arm);

// Konfigurace automatu zarizeni z JSON (klice jako u ap_client_create); `random` dostane frontu
// nahody, je-li v konfiguraci. Logger = coreLogger(). reader.finish() vola volajici.
Status readClientConfig(ObjectReader& reader, const ap_device_keys* keys, control::ControlClient::Config& config,
                        std::unique_ptr<secure::QueuedRandomSource>& random);

// ---- Spolecne funkcim nad siti (implementace v ap_c_connection.cpp) ----
// Volby transportu z JSON: {"test_root": hex (jen testy), "connect_timeout_ms", "open_timeout_ms"}.
Status readTransport(const Json& value, transport::TransportOptions& options);
// Opakovani pokusu z JSON: {"enabled","first_delay_ms","max_delay_ms"}.
Status readReconnect(const Json& value, transport::ReconnectPolicy& policy);
const char* linkPhaseName(connection::ControlConnection::LinkPhase phase) noexcept;
const char* sessionStateName(control::DeviceSession::State state) noexcept;

// Relace, ktere smi budit libovolne vlakno (ap_device_session_wake, ap_session_connection_wake)
// i soubezne s *_free. Handle se registruje po vytvoreni; *_free ho nejdriv odregistruje (pod
// zamkem, takze pocka na rozbehnute probuzeni) a teprve pak smaze. Wake na neregistrovany handle
// nic nedereferencuje a vrati false (relace uz je uvolnena).
void registerWakeTarget(const void* handle);
void unregisterWakeTarget(const void* handle);
bool wakeIfLive(const void* handle, const std::function<void()>& wake);

// ---- Doplnky S19 body 17-20 (implementace v ap_c_platform.cpp) ----
// Jmeno sluzby v ulozisti OS pro klice zarizeni fasady (ap_device_open s "key_store": "platform").
inline constexpr const char* kDevicePlatformKeyService = "ithaca.ap";
struct PlatformKeysOpened {
    std::shared_ptr<crypto::DeviceKeys> keys;
    std::string                         store_kind;
    std::string                         storage;           // deviceKeyStorageName
    std::string                         fallback_reason;   // PlatformDeviceKeys::fallbackReason
    bool                                created = false;
};
// crypto::PlatformDeviceKeys::open; prazdny `account` = profileIdFromDirectory(metadata_dir).
Result<PlatformKeysOpened> openPlatformDeviceKeys(const std::string& service, std::string account,
                                                  const std::string& metadata_dir, bool create, bool use_hardware);
// Totez s volbou allow_software_file (doplnek add/linux-keys; varianta vyse = true).
Result<PlatformKeysOpened> openPlatformDeviceKeys(const std::string& service, std::string account,
                                                  const std::string& metadata_dir, bool create, bool use_hardware,
                                                  bool allow_software_file);

}  // namespace ithaca::ap::c_api
