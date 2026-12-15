// @component apssh_local_web
// @purpose   Maly server HTTP/1.1 jen pro smycku 127.0.0.1: prisny rozbor pozadavku s mezemi (HttpRequestParser, bez I/O), odpovedi, proud udalosti (EventStream) a vlakno na spojeni (HttpServer).
// @depends   core
// @thread    any
//
// Server mistniho weboveho rozhrani aplikace (LocalUi). Neni to obecny webovy server: nasloucha VZDY jen
// na 127.0.0.1, neumi TLS, kodovani po castech (Transfer-Encoding) ani nahravani souboru a kazdy
// pozadavek ma tvrde meze (hlavicky 16 KiB, telo 64 KiB, cas na cely pozadavek).
//
//   auto server = HttpServer::start({.port = 0}, [](const HttpRequest& request) {
//       HttpResponse response;
//       response.content_type = "text/plain; charset=utf-8";
//       response.body = "ahoj " + request.path;
//       return response;
//   });
//   // http://127.0.0.1:<server.value()->port()>/
//   server.value()->stop();
//
// Rozbor (HttpRequestParser) je oddeleny od soketu, aby sel zkouset po bajtech: radek pozadavku
// "METODA cil HTTP/1.x", hlavicky "jmeno: hodnota" s konci CRLF, telo podle Content-Length. Cokoli
// jineho je chyba se stavem HTTP (400, 413, 431, 501) a spojeni se po odpovedi zavre.
//
// Vlakna: server ma vlakno prijimani a jedno vlakno na spojeni (nejvys Options::max_connections;
// dalsi spojeni dostane 503). Handler se vola z vlakna spojeni - soubezne z vice vlaken - a smi
// blokovat (dlouha akce zdrzi jen sve spojeni). Pomaly nebo mlcici klient drzi jen sve vlakno a
// nejdele Options::request_timeout_ms. EventStream::push() a close() smi volat libovolne vlakno.
// NENI RT-SAFE.
// Tajemstvi: telo pozadavku (muze nest heslo) server po zavolani handleru prepise nulami; nic
// z pozadavku neloguje.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ithaca::apssh::local_ui {

// ---- Pozadavek -----------------------------------------------------------------------------------------

struct HttpRequest {
    std::string method;                                           // jak prisla ("GET", "POST", ...)
    std::string target;                                           // cely cil z radku pozadavku
    std::string path;                                             // cil pred '?'
    std::string query;                                            // cil za '?' (bez nej)
    std::vector<std::pair<std::string, std::string>> headers;     // jmena malymi pismeny, hodnoty bez okrajovych mezer
    std::string body;
    bool        keep_alive = true;                                // HTTP/1.1 bez "Connection: close"

    // Hodnota hlavicky podle jmena malymi pismeny; nullptr = hlavicka neprisla.
    const std::string* header(std::string_view lower_name) const noexcept;
};

struct HttpLimits {
    size_t max_header_bytes = 16 * 1024;   // radek pozadavku + hlavicky
    size_t max_headers = 64;
    size_t max_target_bytes = 2048;
    size_t max_body_bytes = 64 * 1024;
};

// Rozbor pozadavku HTTP/1.x bez I/O. Bajty se podavaji po castech; co prijde za koncem pozadavku,
// zustava pro dalsi (take() + next()). Vlakno: jedno.
class HttpRequestParser {
public:
    enum class State : uint8_t { NeedMore, Complete, Failed };

    explicit HttpRequestParser(HttpLimits limits = {});

    // Prida bajty a vrati stav. Po Complete / Failed dalsi bajty jen uklada.
    State feed(std::span<const uint8_t> data);
    State state() const noexcept { return state_; }
    // true = od posledniho take() prisel aspon jeden bajt (pozadavek je rozdelany).
    bool  started() const noexcept { return !buffer_.empty(); }
    // Po Failed: stav HTTP odpovedi (400, 413, 431, 501, 505) a kratky duvod anglicky ("bad_request", ...).
    int         errorStatus() const noexcept { return error_status_; }
    const char* errorCode() const noexcept { return error_code_; }
    // Po Complete: vyda pozadavek a zacne rozebirat dalsi z bajtu, ktere uz prisly (vrati novy stav).
    HttpRequest take();
    State       next();

private:
    State fail(int status, const char* code) noexcept;
    State parse();
    bool  parseHead(std::string_view head);

    HttpLimits  limits_;
    std::string buffer_;
    HttpRequest request_;
    size_t      body_start_ = 0;
    size_t      body_size_ = 0;
    bool        head_done_ = false;
    State       state_ = State::NeedMore;
    int         error_status_ = 0;
    const char* error_code_ = "";
};

// ---- Odpoved -------------------------------------------------------------------------------------------

// Proud udalosti text/event-stream: fronta zprav (nejvys 4, nejstarsi se zahazuje), kterou vlakno
// spojeni odesila jako "data: <zprava>\n\n". Zprava nesmi obsahovat konec radku.
class EventStream {
public:
    // Prida zpravu k odeslani. Po close() nic nedela.
    void push(std::string data);
    // Ukonci proud (spojeni se zavre). Opakovane volani je dovolene.
    void close();
    // true = proud skoncil (close(), klient se odpojil, nebo server konci).
    bool closed() const;

private:
    friend class HttpServer;
    static constexpr size_t kMaxQueued = 4;
    mutable std::mutex      mutex_;
    std::deque<std::string> queue_;
    bool                    closed_ = false;
    std::function<void()>   wake_;   // probudi vlakno spojeni (nastavuje server)
};

struct HttpResponse {
    int         status = 200;
    std::string content_type;                                     // prazdne = bez Content-Type
    std::string body;
    std::vector<std::pair<std::string, std::string>> headers;     // navic k Options::common_headers
    // Neprazdne = odpoved je proud udalosti: hlavicky, pak zpravy z fronty az do konce proudu; `body`
    // se neposila. Spojeni po proudu konci.
    std::shared_ptr<EventStream> stream;
};

// Text stavu ("OK", "Not Found", ...); neznamy kod = "Status".
const char* httpStatusText(int status) noexcept;

// ---- Server --------------------------------------------------------------------------------------------

class HttpServer {
public:
    struct Options {
        uint16_t   port = 0;                     // 0 = vybere system (port())
        size_t     max_connections = 32;         // soubezna spojeni; dalsi dostane 503
        HttpLimits limits;
        int        request_timeout_ms = 10000;   // od prvniho bajtu pozadavku po jeho konec (jinak 408)
        int        idle_timeout_ms = 30000;      // cekani na dalsi pozadavek na otevrenem spojeni
        int        write_timeout_ms = 10000;     // klient necte odpoved -> spojeni se zavre
        int        stream_keepalive_ms = 15000;  // komentar ": keepalive" v tichem proudu udalosti
        // Hlavicky kazde odpovedi (i chybovych odpovedi rozboru).
        std::vector<std::pair<std::string, std::string>> common_headers;
        // Telo chybove odpovedi rozboru a serveru (stav, kod "bad_request" | "body_too_large" |
        // "headers_too_large" | "not_implemented" | "version_unsupported" | "request_timeout" | "busy").
        // Prazdne = prosty text.
        std::function<HttpResponse(int status, const char* code)> error_response;
    };
    using Handler = std::function<HttpResponse(const HttpRequest&)>;

    // Zacne naslouchat na 127.0.0.1 a spusti vlakno prijimani. Chyba: InvalidArgument (chybi
    // handler), Io (port je obsazeny, system nedal soket).
    static Result<std::unique_ptr<HttpServer>> start(Options options, Handler handler);
    // stop().
    ~HttpServer();
    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    uint16_t port() const noexcept;
    // Prestane prijimat, ukonci proudy udalosti, pocka na rozdelane handlery a zavre spojeni.
    // Opakovane volani je dovolene.
    void stop();

private:
    struct Impl;
    explicit HttpServer(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::apssh::local_ui
