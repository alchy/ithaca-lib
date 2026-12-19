// @component ap_transport
// @purpose   Kodek WebSocketu (RFC 6455) pro klienta bez I/O: klic a odpoved handshaku, skladani maskovanych ramcu, prisny rozbor prijatych ramcu.
// @depends   core
// @thread    any
//
// Maly a prisny: jen to, co protokol ap potrebuje. Zadna rozsireni (permessage-deflate se
// nenabizi, bity RSV musi byt nula), zadne podprotokoly. Klient posila jen binarni zpravy v jednom
// ramci; prijima binarni zpravy i po fragmentech, ping, pong a zaviraci ramec. Textova zprava je
// poruseni protokolu (kod 1003). Bez soketu: bajty dovnitr feed(), udalosti ven next().
#pragma once

#include <ithaca/core/result.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::transport {

enum class WebSocketOpcode : uint8_t { Continuation = 0x0, Text = 0x1, Binary = 0x2, Close = 0x8, Ping = 0x9, Pong = 0xA };

// Nejvetsi telo ridiciho ramce (RFC 6455, 5.5).
inline constexpr size_t kWebSocketControlMax = 125;

// Hodnota Sec-WebSocket-Key z 16 nahodnych bajtu (base64).
std::string webSocketKey(std::span<const uint8_t, 16> random);
// Ocekavana hodnota Sec-WebSocket-Accept pro dany klic (base64(SHA-1(klic + GUID))).
std::string webSocketAccept(std::string_view key);

// Prida do `out` jeden maskovany ramec klienta (FIN = 1). Ridici ramec smi nest nejvys 125 B.
void appendWebSocketFrame(std::vector<uint8_t>& out, WebSocketOpcode opcode, std::span<const uint8_t> payload,
                          std::array<uint8_t, 4> mask);
// Telo zaviraciho ramce: kod a duvod (duvod se zkrati na 123 B).
std::vector<uint8_t> webSocketClosePayload(uint16_t code, std::string_view reason);

struct WebSocketEvent {
    enum class Kind : uint8_t {
        Binary,     // cela binarni zprava (slozena z fragmentu)
        Ping,       // `payload` vratit v pongu
        Pong,
        Close,      // `code` (1005 = bez kodu) a `reason`
        Violation,  // protejsek porusil protokol: zavrit s `code`, `reason` do logu; rozbor konci
    };
    Kind                 kind = Kind::Binary;
    std::vector<uint8_t> payload;
    uint16_t             code = 0;
    std::string          reason;
};

// Rozbor ramcu od serveru. Po udalosti Close nebo Violation uz nic nevydava.
class WebSocketParser {
public:
    explicit WebSocketParser(size_t max_message_size) : max_message_size_(max_message_size) {}

    void feed(std::span<const uint8_t> bytes);
    static constexpr size_t kMaxFragments = 256;

    // Dalsi udalost; false = je treba vic bajtu (nebo rozbor skoncil).
    bool next(WebSocketEvent& event);
    bool finished() const noexcept { return finished_; }

private:
    bool violation(WebSocketEvent& event, uint16_t code, const char* reason);

    size_t               max_message_size_;
    std::vector<uint8_t> buffer_;
    size_t               offset_ = 0;
    std::vector<uint8_t> message_;          // rozpracovana fragmentovana zprava
    size_t               fragment_count_ = 0;
    bool                 in_message_ = false;
    bool                 finished_ = false;
};

// Hlavicka odpovedi HTTP/1.1 (stavovy radek a hlavicky; jmena malymi pismeny, opakovane hlavicky
// spojene carkou).
struct HttpHead {
    int         status = 0;
    std::vector<std::pair<std::string, std::string>> headers;

    // Hodnota hlavicky (jmeno malymi pismeny) nebo prazdny text.
    std::string_view header(std::string_view name) const noexcept;
    bool             has(std::string_view name) const noexcept;
};
// Rozebere hlavicku odpovedi (text az po prazdny radek, bez nej). Chyba: Format.
Result<HttpHead> parseHttpHead(std::string_view text);
// Je `token` (malymi pismeny) v seznamu oddelenem carkami (bez ohledu na velikost pismen)?
bool httpListHasToken(std::string_view list, std::string_view token) noexcept;

// Zadost klienta o prechod na WebSocket (cela hlavicka vcetne prazdneho radku).
// Prazdny retezec, pokud `user_agent` obsahuje ridici znaky (< 0x20 nebo 0x7F).
std::string webSocketRequest(std::string_view host_header, std::string_view path, std::string_view key,
                             std::string_view user_agent);
// Zkontroluje odpoved serveru na zadost s danym klicem: stav 101, Upgrade: websocket,
// Connection: upgrade, spravne Sec-WebSocket-Accept, zadne rozsireni ani podprotokol.
// Chyba: Format (text rika, co nesedi; u jineho stavu "HTTP status <n>").
Status checkWebSocketResponse(const HttpHead& head, std::string_view key);

}  // namespace ithaca::ap::transport
