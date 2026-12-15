// @component apssh_local_web
// @purpose   Implementace weboveho rozhrani: ochrana pozadavku (Host, Origin, Sec-Fetch-Site, token), smerovani na stranku / snimek / proud / akce, rozesilani snimku do proudu udalosti.
// @depends   crypto, util
// @thread    any
#include <ithaca/apssh/local_ui/local_ui.h>

#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/util/utf8_path.h>

#if !defined(_WIN32)
#  include <fcntl.h>
#  include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <thread>
#include <utility>
#include <vector>

namespace ithaca::apssh::local_ui {

namespace {

constexpr const char* kCsp =
    "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self' data:; "
    "base-uri 'none'; form-action 'none'; frame-ancestors 'none'";

std::vector<std::pair<std::string, std::string>> securityHeaders() {
    return {{"Content-Security-Policy", kCsp},
            {"X-Content-Type-Options", "nosniff"},
            {"X-Frame-Options", "DENY"},
            {"Referrer-Policy", "no-referrer"},
            {"Cache-Control", "no-store"},
            {"Cross-Origin-Opener-Policy", "same-origin"},
            {"Cross-Origin-Resource-Policy", "same-origin"}};
}

std::string lowered(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return out;
}

std::string_view trimmed(std::string_view text) noexcept {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    return text;
}

HttpResponse jsonResponse(int status, std::string body) {
    HttpResponse response;
    response.status = status;
    response.content_type = "application/json; charset=utf-8";
    response.body = std::move(body);
    return response;
}

const char* errorText(const char* code) {
    const std::string_view name = code;
    if (name == "bad_request") return "Bad request.";
    if (name == "body_too_large") return "The body is too large.";
    if (name == "headers_too_large") return "The request headers are too large.";
    if (name == "target_too_long") return "The address is too long.";
    if (name == "not_implemented") return "Not supported by this server.";
    if (name == "version_unsupported") return "Unsupported HTTP version.";
    if (name == "request_timeout") return "The request took too long.";
    if (name == "busy") return "Too many connections.";
    return "Request refused.";
}

HttpResponse refuse(int status, const char* code, const char* text) {
    return jsonResponse(status, errorBody(code, text));
}

// Jmeno akce za /api/: [a-z/-]+ (jako cesta v predloze).
bool actionName(std::string_view name) noexcept {
    if (name.empty()) return false;
    return std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'a' && c <= 'z') || c == '/' || c == '-'; });
}

bool tokenText(std::string_view token) noexcept {
    return token.size() >= 16 && token.size() <= 256 && std::all_of(token.begin(), token.end(), [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
           });
}

std::string base64Url(std::span<const uint8_t> bytes) {
    static const char* const kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    uint32_t    buffer = 0;
    int         bits = 0;
    for (const uint8_t byte : bytes) {
        buffer = (buffer << 8) | byte;
        bits += 8;
        while (bits >= 6) {
            bits -= 6;
            out += kAlphabet[(buffer >> bits) & 63];
        }
    }
    if (bits > 0) out += kAlphabet[(buffer << (6 - bits)) & 63];
    return out;
}

}  // namespace

std::string errorBody(std::string_view code, std::string_view text) {
    return nlohmann::json{{"error", std::string(code)}, {"text", std::string(text)}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

Status writeLauncher(const std::string& path, std::string_view url) {
    constexpr std::string_view kPrefix = "http://127.0.0.1:";
    const bool safe = url.substr(0, kPrefix.size()) == kPrefix && url.find("/#token=") != std::string_view::npos &&
                      std::all_of(url.begin(), url.end(), [](char c) {
                          return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ':' || c == '/' ||
                                 c == '.' || c == '#' || c == '=' || c == '_' || c == '-';
                      });
    if (!safe) return makeError(ErrorCode::InvalidArgument, "the launcher takes only a LocalUi link");
    const std::string page = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"referrer\" content=\"no-referrer\">"
                             "<meta http-equiv=\"refresh\" content=\"0;url=" + std::string(url) + "\"><title>…</title></head>"
                             "<body><a href=\"" + std::string(url) + "\">open</a></body></html>\n";
    const std::filesystem::path file = util::u8path(path);
    std::error_code             ignored;
    std::filesystem::remove(file, ignored);   // stary soubor (i odkaz) pryc; novy jen pro vlastnika
#if defined(_WIN32)
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) return makeError(ErrorCode::Io, "the launcher cannot be written");
    out.write(page.data(), static_cast<std::streamsize>(page.size()));
    out.close();
    if (!out) return makeError(ErrorCode::Io, "the launcher cannot be written");
#else
    const int fd = ::open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) return makeError(ErrorCode::Io, "the launcher cannot be created");
    size_t written = 0;
    while (written < page.size()) {
        const ssize_t count = ::write(fd, page.data() + written, page.size() - written);
        if (count <= 0) {
            ::close(fd);
            return makeError(ErrorCode::Io, "the launcher cannot be written");
        }
        written += static_cast<size_t>(count);
    }
    if (::close(fd) != 0) return makeError(ErrorCode::Io, "the launcher cannot be written");
#endif
    return okStatus();
}

bool bearerMatches(std::string_view authorization, std::string_view token) noexcept {
    constexpr std::string_view kPrefix = "Bearer ";
    if (token.empty() || authorization.substr(0, kPrefix.size()) != kPrefix) return false;
    const std::string_view given = trimmed(authorization.substr(kPrefix.size()));
    // Cas zavisi jen na delce zadane hodnoty, ne na tom, kolik znaku souhlasi.
    unsigned char difference = given.size() == token.size() ? 0 : 1;
    for (size_t index = 0; index < given.size(); ++index) {
        difference |= static_cast<unsigned char>(given[index] ^ token[index % token.size()]);
    }
    return difference == 0;
}

// ---- Impl ----------------------------------------------------------------------------------------------

struct LocalUi::Impl {
    UiBackend&                  service;
    Options                     options;
    std::unique_ptr<HttpServer> server;
    // Port, na kterem server nasloucha; 0 = jeste neni znamy. Vlakna serveru mohou volat handle()
    // driv, nez start() port zapise - do te doby se kazdy pozadavek odmitne (421).
    std::atomic<uint16_t>       ready_port{0};

    // Prihlaseni heslem (jen s options.password_check).
    std::string                                session_key;
    std::mutex                                 login_mutex;       // login_failures, login_blocked_until
    int                                        login_failures = 0;
    std::chrono::steady_clock::time_point      login_blocked_until{};

    std::mutex                                 mutex;   // streams, dirty, stopping
    std::condition_variable                    wake;
    std::vector<std::shared_ptr<EventStream>> streams;
    bool                                       dirty = false;
    bool                                       stopping = false;
    std::thread                                hub;
    std::atomic<bool>                          stopped{false};

    Impl(UiBackend& target, Options chosen) : service(target), options(std::move(chosen)) {}

    const Asset* asset(std::string_view path) const noexcept {
        for (size_t index = 0; index < options.asset_count; ++index) {
            if (path == options.assets[index].path) return &options.assets[index];
        }
        return nullptr;
    }

    void notify() {
        {
            const std::lock_guard<std::mutex> lock(mutex);
            dirty = true;
        }
        wake.notify_one();
    }

    // Rozesila snimek otevrenym proudum: po zmene (nejvys 10x za sekundu) a kazdych refresh_ms.
    void runHub() {
        std::unique_lock<std::mutex> lock(mutex);
        while (!stopping) {
            wake.wait_for(lock, std::chrono::milliseconds(options.refresh_ms), [&] { return dirty || stopping; });
            if (stopping) break;
            lock.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            lock.lock();
            dirty = false;
            streams.erase(std::remove_if(streams.begin(), streams.end(), [](const std::shared_ptr<EventStream>& stream) { return stream->closed(); }),
                          streams.end());
            if (streams.empty() || stopping) continue;
            const std::vector<std::shared_ptr<EventStream>> targets = streams;
            lock.unlock();
            const std::optional<std::string> state = snapshotOf();
            if (state.has_value()) {
                for (const std::shared_ptr<EventStream>& stream : targets) stream->push(*state);
            }
            lock.lock();
        }
    }

    // Povolene hodnoty Host (malymi pismeny); prazdne, dokud start() nezna port.
    std::vector<std::string> allowedHosts() const {
        const uint16_t port = ready_port.load();
        if (port == 0) return {};
        const std::string text = std::to_string(port);
        return {"127.0.0.1:" + text, "localhost:" + text, "[::1]:" + text};
    }

    bool hostAllowed(std::string_view host) const {
        const std::string value = lowered(host);
        const std::vector<std::string> hosts = allowedHosts();
        return std::find(hosts.begin(), hosts.end(), value) != hosts.end();
    }

    bool originAllowed(std::string_view origin) const {
        const std::string value = lowered(origin);
        const std::vector<std::string> hosts = allowedHosts();
        return std::any_of(hosts.begin(), hosts.end(), [&](const std::string& host) { return value == "http://" + host; });
    }

    // Prechod prohlizece na stranku (GET "/", Sec-Fetch-Mode navigate, Sec-Fetch-Dest document): smi prijit
    // odjinud - spoustec (writeLauncher) je soubor file://. Stranka je staticka a bez tokenu nic neukaze;
    // ramec (frame-ancestors 'none'), podzdroje a /api/ zustavaji jen same-origin.
    static bool pageNavigation(const HttpRequest& request) {
        const std::string* mode = request.header("sec-fetch-mode");
        const std::string* dest = request.header("sec-fetch-dest");
        return request.method == "GET" && request.path == "/" && mode != nullptr && *mode == "navigate" && dest != nullptr &&
               *dest == "document";
    }

    HttpResponse handle(const HttpRequest& request) {
        const std::string* host = request.header("host");
        if (host == nullptr || !hostAllowed(*host)) return refuse(421, "host_not_allowed", "Host not allowed.");
        if (const std::string* origin = request.header("origin"); origin != nullptr && !originAllowed(*origin)) {
            return refuse(403, "origin_not_allowed", "Foreign Origin.");
        }
        if (const std::string* site = request.header("sec-fetch-site"); site != nullptr && *site != "same-origin" && *site != "none" &&
                                                                         !pageNavigation(request)) {
            return refuse(403, "cross_site", "Request from a foreign site.");
        }
        const std::string_view path = request.path;
        if (path.rfind("/api/", 0) == 0) return api(request, path.substr(5));
        if (const Asset* asset = this->asset(path)) {
            if (request.method != "GET") return refuse(405, "method_not_allowed", "Method not allowed.");
            HttpResponse response;
            response.content_type = asset->content_type;
            response.body.assign(reinterpret_cast<const char*>(asset->data), asset->size);
            return response;
        }
        return refuse(404, "not_found", "Not found.");
    }

    HttpResponse login(const HttpRequest& request) {
        const std::lock_guard<std::mutex> lock(login_mutex);   // pokusy po jednom
        const auto now = std::chrono::steady_clock::now();
        if (now < login_blocked_until) return refuse(429, "login_blocked", "Too many wrong passwords - wait a minute.");
        nlohmann::json body = nlohmann::json::parse(request.body.begin(), request.body.end(), nullptr, false);
        bool           matches = false;
        if (body.is_object()) {
            if (const auto found = body.find("password"); found != body.end() && found->is_string()) {
                std::string& password = found->get_ref<std::string&>();
                matches = options.password_check(password);
                crypto::secureZero(password.data(), password.size());
            }
        }
        if (!matches) {
            if (++login_failures >= 5) {
                login_failures = 0;
                login_blocked_until = now + std::chrono::seconds(60);
            }
            return refuse(403, "login_failed", "The password does not match.");
        }
        login_failures = 0;
        return jsonResponse(200, nlohmann::json{{"session", session_key}}.dump());
    }

    bool loggedIn(const HttpRequest& request) const {
        const std::string* given = request.header("x-apssh-session");
        return given != nullptr && crypto::constantTimeEqual(crypto::ByteView(reinterpret_cast<const uint8_t*>(given->data()), given->size()),
                                                             crypto::ByteView(reinterpret_cast<const uint8_t*>(session_key.data()), session_key.size()));
    }

    HttpResponse api(const HttpRequest& request, std::string_view name) {
        const std::string* authorization = request.header("authorization");
        if (authorization == nullptr || !bearerMatches(*authorization, options.token)) {
            return refuse(401, "token_mismatch", "The session token is missing or does not match.");
        }
        if (options.password_check) {
            if (name == "login" && request.method == "POST") return login(request);
            if (!loggedIn(request)) return refuse(403, "login_required", "Enter the access password.");
        }
        if (request.method == "POST") {
            const std::string* type = request.header("content-type");
            const std::string  media = type == nullptr ? std::string() : lowered(trimmed(std::string_view(*type).substr(0, type->find(';'))));
            if (media != "application/json") return refuse(415, "json_required", "Actions require application/json.");
            if (!actionName(name)) return refuse(404, "unknown_action", "Unknown action.");
            // Vyjimka sluzby (napr. neplatne UTF-8 pri skladani JSON) nesmi shodit vlakno serveru.
            try {
                UiBackend::Reply reply = service.action(name, request.body);
                return jsonResponse(reply.status, std::move(reply.body));
            } catch (...) {
                return refuse(500, "internal", "The action failed inside the service.");
            }
        }
        if (request.method == "GET" && name == "state") {
            std::optional<std::string> state = snapshotOf();
            return state.has_value() ? jsonResponse(200, std::move(*state)) : refuse(500, "internal", "The state cannot be read.");
        }
        if (request.method == "GET" && name == "events") return events();
        if (actionName(name)) return refuse(405, "method_not_allowed", "Method not allowed.");
        return refuse(404, "not_found", "Not found.");
    }

    // Snimek sluzby; nullopt = sluzba vyhodila vyjimku.
    std::optional<std::string> snapshotOf() {
        try {
            return service.snapshot();
        } catch (...) {
            return std::nullopt;
        }
    }

    HttpResponse events() {
        auto stream = std::make_shared<EventStream>();
        {
            const std::lock_guard<std::mutex> lock(mutex);
            streams.erase(std::remove_if(streams.begin(), streams.end(), [](const std::shared_ptr<EventStream>& open) { return open->closed(); }),
                          streams.end());
            if (stopping) return refuse(503, "busy", "The service is ending.");
            if (streams.size() >= options.max_streams) return refuse(503, "too_many_streams", "Too many open windows.");
            streams.push_back(stream);
        }
        if (std::optional<std::string> state = snapshotOf()) stream->push(*state);
        HttpResponse response;
        response.content_type = "text/event-stream; charset=utf-8";
        response.stream = stream;
        return response;
    }
};

// ---- LocalUi -------------------------------------------------------------------------------------------

LocalUi::LocalUi(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

LocalUi::~LocalUi() { stop(); }

Result<std::unique_ptr<LocalUi>> LocalUi::start(UiBackend& service, Options options) {
    if (options.token.empty()) {
        std::array<uint8_t, 32> bytes{};
        const Status            random = crypto::randomBytes(bytes);
        if (!random.ok()) return makeError(ErrorCode::Internal, "no random bytes for the session token: " + random.message);
        options.token = base64Url(bytes);
    }
    if (options.assets == nullptr || options.asset_count == 0) return makeError(ErrorCode::InvalidArgument, "the page (Options::assets) is missing");
    if (!tokenText(options.token)) return makeError(ErrorCode::InvalidArgument, "the token must have 16 to 256 characters A-Z a-z 0-9 - _");
    if (options.refresh_ms <= 0 || options.max_streams == 0) return makeError(ErrorCode::InvalidArgument, "refresh_ms and max_streams must be positive");
    auto       impl = std::make_unique<Impl>(service, std::move(options));
    Impl* const raw = impl.get();
    if (raw->options.password_check) {
        std::array<uint8_t, 32> bytes{};
        const Status            random = crypto::randomBytes(bytes);
        if (!random.ok()) return makeError(ErrorCode::Internal, "no random bytes for the login session: " + random.message);
        raw->session_key = base64Url(bytes);
    }

    HttpServer::Options server_options;
    server_options.port = raw->options.port;
    server_options.common_headers = securityHeaders();
    server_options.error_response = [](int status, const char* code) { return refuse(status, code, errorText(code)); };
    Result<std::unique_ptr<HttpServer>> server =
        HttpServer::start(std::move(server_options), [raw](const HttpRequest& request) { return raw->handle(request); });
    if (!server.ok()) return server.error();
    raw->server = server.take();
    raw->ready_port.store(raw->server->port());

    raw->hub = std::thread([raw] { raw->runHub(); });
    service.setOnChange([raw] { raw->notify(); });
    return std::unique_ptr<LocalUi>(new LocalUi(std::move(impl)));
}

uint16_t LocalUi::port() const noexcept { return impl_->server->port(); }

const std::string& LocalUi::token() const noexcept { return impl_->options.token; }

std::string LocalUi::url() const { return "http://127.0.0.1:" + std::to_string(port()) + "/#token=" + impl_->options.token; }

HttpResponse LocalUi::handle(const HttpRequest& request) { return impl_->handle(request); }

void LocalUi::stop() {
    if (impl_ == nullptr || impl_->stopped.exchange(true)) return;
    Impl& impl = *impl_;
    impl.service.setOnChange(nullptr);
    std::vector<std::shared_ptr<EventStream>> streams;
    {
        const std::lock_guard<std::mutex> lock(impl.mutex);
        impl.stopping = true;
        streams.swap(impl.streams);
    }
    impl.wake.notify_one();
    for (const std::shared_ptr<EventStream>& stream : streams) stream->close();
    if (impl.hub.joinable()) impl.hub.join();
    impl.server->stop();
}

}  // namespace ithaca::apssh::local_ui
