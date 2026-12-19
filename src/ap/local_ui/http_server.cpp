// @component ap_local_web
// @purpose   Implementace maleho serveru HTTP/1.1 pro smycku: rozbor pozadavku s mezemi, vlakno prijimani, vlakno na spojeni, odpovedi a proud udalosti.
// @depends   crypto, net
// @thread    any
#include <ithaca/ap/local_ui/http_server.h>

#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <list>
#include <memory>
#include <thread>

namespace ithaca::ap::local_ui {

namespace {

using Clock = std::chrono::steady_clock;

// Prepise obsah nulami (telo pozadavku muze nest heslo).
void wipe(std::string& text) noexcept { crypto::secureZero(text.data(), text.size()); }

char lowerChar(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Znak jmena hlavicky (tchar podle RFC 9110).
bool tokenChar(char c) noexcept {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return std::string_view("!#$%&'*+-.^_`|~").find(c) != std::string_view::npos;
}

std::string_view trimmed(std::string_view text) noexcept {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    return text;
}

int remainingMs(Clock::time_point deadline) noexcept {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
    return left <= 0 ? 0 : static_cast<int>(std::min<long long>(left, 3600 * 1000));
}

// Hlavicky, ktere smi prijit jen jednou (dve ruzne hodnoty by kazda vrstva mohla cist jinak).
bool singleHeader(std::string_view name) noexcept {
    return name == "host" || name == "content-length" || name == "content-type" || name == "authorization" ||
           name == "origin" || name == "sec-fetch-site";
}

}  // namespace

// ---- HttpRequest / HttpRequestParser -----------------------------------------------------------------

const std::string* HttpRequest::header(std::string_view lower_name) const noexcept {
    for (const auto& [name, value] : headers) {
        if (name == lower_name) return &value;
    }
    return nullptr;
}

HttpRequestParser::HttpRequestParser(HttpLimits limits) : limits_(limits) {}

HttpRequestParser::State HttpRequestParser::fail(int status, const char* code) noexcept {
    error_status_ = status;
    error_code_ = code;
    state_ = State::Failed;
    return state_;
}

HttpRequestParser::State HttpRequestParser::feed(std::span<const uint8_t> data) {
    buffer_.append(reinterpret_cast<const char*>(data.data()), data.size());
    if (state_ != State::NeedMore) return state_;
    return parse();
}

HttpRequestParser::State HttpRequestParser::next() {
    if (state_ != State::NeedMore) return state_;
    return parse();
}

HttpRequestParser::State HttpRequestParser::parse() {
    if (!head_done_) {
        // Prazdne radky pred radkem pozadavku se preskakuji (RFC 9112, 2.2).
        size_t skip = 0;
        while (buffer_.compare(skip, 2, "\r\n") == 0) skip += 2;
        if (skip != 0) buffer_.erase(0, skip);
        const size_t end = buffer_.find("\r\n\r\n");
        // Konec radku jen LF (bez CR) je chyba hned - ne az po vyprseni casu na pozadavek.
        const size_t head_size = end == std::string::npos ? buffer_.size() : end;
        for (size_t index = buffer_.find('\n'); index != std::string::npos && index < head_size; index = buffer_.find('\n', index + 1)) {
            if (index == 0 || buffer_[index - 1] != '\r') return fail(400, "bad_request");
        }
        if (end == std::string::npos) {
            if (buffer_.size() > limits_.max_header_bytes) return fail(431, "headers_too_large");
            return state_;
        }
        if (end + 4 > limits_.max_header_bytes) return fail(431, "headers_too_large");
        request_ = HttpRequest{};
        body_size_ = 0;
        if (!parseHead(std::string_view(buffer_).substr(0, end))) return state_;
        body_start_ = end + 4;
        head_done_ = true;
    }
    if (buffer_.size() < body_start_ + body_size_) return state_;
    state_ = State::Complete;
    return state_;
}

bool HttpRequestParser::parseHead(std::string_view head) {
    const auto bad = [&]() {
        fail(400, "bad_request");
        return false;
    };
    // Radky konci CRLF; samotne CR, LF nebo jiny ridici znak v hlave je chyba.
    std::vector<std::string_view> lines;
    for (size_t start = 0; start <= head.size();) {
        const size_t end = head.find("\r\n", start);
        const std::string_view line = head.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
        for (const char c : line) {
            const unsigned char byte = static_cast<unsigned char>(c);
            if ((byte < 0x20 && c != '\t') || byte == 0x7f) return bad();
        }
        lines.push_back(line);
        if (end == std::string_view::npos) break;
        start = end + 2;
    }
    // Radek pozadavku: METODA SP cil SP HTTP/1.x
    const std::string_view first = lines.front();
    const size_t method_end = first.find(' ');
    const size_t target_end = method_end == std::string_view::npos ? std::string_view::npos : first.find(' ', method_end + 1);
    if (method_end == std::string_view::npos || target_end == std::string_view::npos) return bad();
    const std::string_view method = first.substr(0, method_end);
    const std::string_view target = first.substr(method_end + 1, target_end - method_end - 1);
    const std::string_view version = first.substr(target_end + 1);
    if (method.empty() || method.size() > 16 || !std::all_of(method.begin(), method.end(), [](char c) { return c >= 'A' && c <= 'Z'; })) {
        return bad();
    }
    if (target.size() > limits_.max_target_bytes) {
        fail(414, "target_too_long");
        return false;
    }
    if (target.empty() || target.front() != '/' ||
        !std::all_of(target.begin(), target.end(), [](char c) { return c > 0x20 && c < 0x7f; })) {
        return bad();
    }
    if (version != "HTTP/1.1" && version != "HTTP/1.0") {
        if (version.rfind("HTTP/", 0) != 0) return bad();
        fail(505, "version_unsupported");
        return false;
    }
    request_.method = std::string(method);
    request_.target = std::string(target);
    const size_t question = target.find('?');
    request_.path = std::string(target.substr(0, question));
    if (question != std::string_view::npos) request_.query = std::string(target.substr(question + 1));
    request_.keep_alive = version == "HTTP/1.1";

    if (lines.size() - 1 > limits_.max_headers) {
        fail(431, "headers_too_large");
        return false;
    }
    for (size_t index = 1; index < lines.size(); ++index) {
        const std::string_view line = lines[index];
        const size_t colon = line.find(':');
        if (colon == std::string_view::npos || colon == 0) return bad();   // i pokracovaci radek (zacina mezerou)
        std::string name(line.substr(0, colon));
        if (!std::all_of(name.begin(), name.end(), tokenChar)) return bad();
        std::transform(name.begin(), name.end(), name.begin(), lowerChar);
        if (singleHeader(name) && request_.header(name) != nullptr) return bad();
        request_.headers.emplace_back(std::move(name), std::string(trimmed(line.substr(colon + 1))));
    }
    if (request_.header("transfer-encoding") != nullptr) {
        fail(501, "not_implemented");
        return false;
    }
    if (const std::string* length = request_.header("content-length")) {
        if (length->empty() || length->size() > 12 || !std::all_of(length->begin(), length->end(), [](char c) { return c >= '0' && c <= '9'; })) {
            return bad();
        }
        size_t value = 0;
        for (const char c : *length) value = value * 10 + static_cast<size_t>(c - '0');
        if (value > limits_.max_body_bytes) {
            fail(413, "body_too_large");
            return false;
        }
        body_size_ = value;
    }
    if (const std::string* connection = request_.header("connection")) {
        std::string lowered = *connection;
        std::transform(lowered.begin(), lowered.end(), lowered.begin(), lowerChar);
        if (lowered.find("close") != std::string::npos) request_.keep_alive = false;
    }
    return true;
}

HttpRequest HttpRequestParser::take() {
    HttpRequest out;
    if (state_ != State::Complete) return out;
    out = std::move(request_);
    out.body = buffer_.substr(body_start_, body_size_);
    std::string rest = buffer_.substr(body_start_ + body_size_);
    wipe(buffer_);
    buffer_ = std::move(rest);
    request_ = HttpRequest{};
    head_done_ = false;
    body_start_ = 0;
    body_size_ = 0;
    state_ = State::NeedMore;
    return out;
}

// ---- EventStream -------------------------------------------------------------------------------------

void EventStream::push(std::string data) {
    std::function<void()> wake;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) return;
        if (queue_.size() >= kMaxQueued) queue_.pop_front();
        queue_.push_back(std::move(data));
        wake = wake_;
    }
    if (wake) wake();
}

void EventStream::close() {
    std::function<void()> wake;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) return;
        closed_ = true;
        queue_.clear();
        wake = wake_;
    }
    if (wake) wake();
}

bool EventStream::closed() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return closed_;
}

const char* httpStatusText(int status) noexcept {
    switch (status) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 409: return "Conflict";
        case 413: return "Content Too Large";
        case 414: return "URI Too Long";
        case 415: return "Unsupported Media Type";
        case 421: return "Misdirected Request";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 503: return "Service Unavailable";
        case 505: return "HTTP Version Not Supported";
        default:  return "Status";
    }
}

// ---- HttpServer --------------------------------------------------------------------------------------

struct HttpServer::Impl {
    struct Connection {
        std::thread                 thread;
        std::atomic<bool>           done{false};
        // Sdileny: budik vola i EventStream (push / close) mimo svuj zamek - i po konci spojeni.
        std::shared_ptr<net::Waker> waker;
    };

    Options                     options;
    Handler                     handler;
    net::TcpListener            listener;
    std::unique_ptr<net::Waker> accept_waker;
    std::thread                 accept_thread;
    std::atomic<bool>           stopping{false};
    std::mutex                  mutex;         // connections, stopped
    std::list<std::unique_ptr<Connection>> connections;
    bool                        stopped = false;

    HttpResponse errorResponse(int status, const char* code) const {
        if (options.error_response) return options.error_response(status, code);
        HttpResponse response;
        response.status = status;
        response.content_type = "text/plain; charset=utf-8";
        response.body = std::string(code) + "\n";
        return response;
    }

    std::string headOf(const HttpResponse& response, bool keep_alive) const {
        std::string head = "HTTP/1.1 " + std::to_string(response.status) + " " + httpStatusText(response.status) + "\r\n";
        if (!response.content_type.empty()) head += "Content-Type: " + response.content_type + "\r\n";
        if (response.stream == nullptr) head += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";
        head += keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";
        for (const auto& [name, value] : options.common_headers) head += name + ": " + value + "\r\n";
        for (const auto& [name, value] : response.headers) head += name + ": " + value + "\r\n";
        head += "\r\n";
        return head;
    }

    // Odesle vse; klient, ktery necte, konci casovou mezi.
    bool writeAll(net::TcpSocket& socket, std::string_view data) const {
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(options.write_timeout_ms);
        std::span<const uint8_t> left(reinterpret_cast<const uint8_t*>(data.data()), data.size());
        while (!left.empty()) {
            const net::IoResult sent = socket.send(left);
            if (sent.status == net::IoStatus::Ok) {
                left = left.subspan(sent.bytes);
            } else if (sent.status == net::IoStatus::WouldBlock) {
                const int wait_ms = remainingMs(deadline);
                if (wait_ms == 0) return false;
                const net::WaitResult waited = socket.wait(false, true, wait_ms, nullptr);
                if (waited.failed) return false;
            } else {
                return false;
            }
        }
        return true;
    }

    // Radny konec: zavre odchozi smer a chvili cte, co klient jeste posila (jinak by system
    // spojeni s neprectenymi daty resetoval a klient by o odpoved prisel).
    static void finish(net::TcpSocket& socket, int limit_ms) {
        socket.shutdownSend();
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(limit_ms);
        std::array<uint8_t, 8192> buffer{};
        size_t                    discarded = 0;
        while (discarded < (1u << 20)) {
            const net::IoResult got = socket.receive(buffer);
            if (got.status == net::IoStatus::Ok) {
                discarded += got.bytes;
                continue;
            }
            if (got.status != net::IoStatus::WouldBlock) break;
            const int wait_ms = remainingMs(deadline);
            if (wait_ms == 0) break;
            const net::WaitResult waited = socket.wait(true, false, wait_ms, nullptr);
            if (waited.failed || waited.timed_out) break;
        }
        socket.close();
    }

    void sendAndClose(net::TcpSocket& socket, const HttpResponse& response) const {
        if (writeAll(socket, headOf(response, false) + response.body)) finish(socket, 1000);
    }

    void serveStream(net::TcpSocket& socket, Connection& connection, HttpResponse& response) {
        const std::shared_ptr<EventStream> stream = response.stream;
        net::Waker* const                  waker = connection.waker.get();
        {
            // Lambda drzi budik nazivu: push() / close() ji volaji az po uvolneni zamku proudu,
            // kdy uz spojeni mohlo skoncit a byt sklizene.
            const std::lock_guard<std::mutex> lock(stream->mutex_);
            stream->wake_ = [keep = connection.waker] { keep->wake(); };
        }
        bool alive = writeAll(socket, headOf(response, false));
        std::array<uint8_t, 1024> buffer{};
        while (alive && !stopping.load()) {
            std::deque<std::string> ready;
            {
                const std::lock_guard<std::mutex> lock(stream->mutex_);
                if (stream->closed_) break;
                ready.swap(stream->queue_);
            }
            for (const std::string& data : ready) {
                if (!writeAll(socket, "data: " + data + "\n\n")) {
                    alive = false;
                    break;
                }
            }
            if (!alive) break;
            const net::WaitResult waited = socket.wait(true, false, options.stream_keepalive_ms, waker);
            if (waited.failed) break;
            if (waited.woken) waker->reset();
            if (waited.readable) {
                // Klient do proudu nic neposila: data se zahodi, konec spojeni proud ukonci.
                const net::IoResult got = socket.receive(buffer);
                if (got.status == net::IoStatus::Closed || got.status == net::IoStatus::Failed) break;
            }
            if (waited.timed_out) alive = writeAll(socket, ": keepalive\n\n");
        }
        {
            const std::lock_guard<std::mutex> lock(stream->mutex_);
            stream->closed_ = true;
            stream->queue_.clear();
            stream->wake_ = nullptr;
        }
        socket.close();
    }

    void serve(net::TcpSocket socket, Connection& connection) {
        HttpRequestParser         parser(options.limits);
        std::array<uint8_t, 8192> buffer{};
        net::Waker* const         waker = connection.waker.get();
        for (;;) {
            // --- jeden pozadavek: cekani je omezene (necinnost, pak cas na cely pozadavek) ---
            HttpRequestParser::State state = parser.next();
            bool                     started = parser.started();
            Clock::time_point        deadline = Clock::now() + std::chrono::milliseconds(started ? options.request_timeout_ms : options.idle_timeout_ms);
            while (state == HttpRequestParser::State::NeedMore) {
                if (stopping.load()) return;
                const int wait_ms = remainingMs(deadline);
                if (wait_ms == 0) {
                    if (started) sendAndClose(socket, errorResponse(408, "request_timeout"));
                    return;
                }
                const net::WaitResult waited = socket.wait(true, false, wait_ms, waker);
                if (waited.failed) return;
                if (waited.woken) {
                    waker->reset();
                    continue;
                }
                if (!waited.readable) continue;
                bool ended = false;
                for (;;) {
                    const net::IoResult got = socket.receive(buffer);
                    if (got.status == net::IoStatus::WouldBlock) break;
                    if (got.status != net::IoStatus::Ok) {
                        ended = true;
                        break;
                    }
                    state = parser.feed(std::span<const uint8_t>(buffer.data(), got.bytes));
                    if (!started && parser.started()) {
                        started = true;
                        deadline = Clock::now() + std::chrono::milliseconds(options.request_timeout_ms);
                    }
                    if (state != HttpRequestParser::State::NeedMore) break;
                }
                crypto::secureZero(buffer.data(), buffer.size());

                if (ended && state == HttpRequestParser::State::NeedMore) return;
            }
            if (state == HttpRequestParser::State::Failed) {
                sendAndClose(socket, errorResponse(parser.errorStatus(), parser.errorCode()));
                return;
            }
            // --- obsluha ---
            HttpRequest  request = parser.take();
            HttpResponse response;
            try {
                response = handler(request);
            } catch (...) {
                response = errorResponse(500, "internal");   // obsluha nesmi shodit vlakno spojeni
            }
            wipe(request.body);
            for (auto& [name, value] : request.headers) {
                if (name == "authorization" || name == "x-ap-session") wipe(value);
            }
            if (response.stream != nullptr) {
                serveStream(socket, connection, response);
                return;
            }
            const bool keep_alive = request.keep_alive && !stopping.load();
            if (!writeAll(socket, headOf(response, keep_alive) + response.body)) return;
            if (!keep_alive) {
                finish(socket, 1000);
                return;
            }
        }
    }

    void reap(bool all) {
        std::list<std::unique_ptr<Connection>> finished;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            for (auto it = connections.begin(); it != connections.end();) {
                if (all || (*it)->done.load()) {
                    finished.push_back(std::move(*it));
                    it = connections.erase(it);
                } else {
                    ++it;
                }
            }
        }
        for (const std::unique_ptr<Connection>& connection : finished) {
            if (connection->waker != nullptr) connection->waker->wake();
            if (connection->thread.joinable()) connection->thread.join();
        }
    }

    void acceptLoop() {
        while (!stopping.load()) {
            reap(false);
            Result<net::TcpSocket> accepted = listener.accept(500, accept_waker.get());
            if (!accepted.ok()) {
                if (accepted.error().code == ErrorCode::Cancelled) accept_waker->reset();
                if (accepted.error().code == ErrorCode::Io) std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            net::TcpSocket socket = accepted.take();
            size_t         count = 0;
            {
                const std::lock_guard<std::mutex> lock(mutex);
                // Skoncena, jeste nesklizena spojeni se do meze nepocitaji.
                for (const std::unique_ptr<Connection>& open : connections) count += open->done.load() ? 0 : 1;
            }
            Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
            if (count >= options.max_connections || !waker.ok()) {
                // Plno: kratka odpoved bez cekani na pozadavek (vlakno prijimani nesmi uvaznout).
                const HttpResponse busy = errorResponse(503, "busy");
                const std::string  text = headOf(busy, false) + busy.body;
                (void)socket.send(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
                socket.shutdownSend();
                continue;
            }
            auto connection = std::make_unique<Connection>();
            connection->waker = waker.take();
            Connection* const raw = connection.get();
            // Soket jde do vlakna sdilenym ukazatelem (std::function chce kopirovatelny objekt).
            auto shared = std::make_shared<net::TcpSocket>(std::move(socket));
            connection->thread = std::thread([this, raw, shared] {
                serve(std::move(*shared), *raw);
                raw->done.store(true);
            });
            const std::lock_guard<std::mutex> lock(mutex);
            connections.push_back(std::move(connection));
        }
    }
};

HttpServer::HttpServer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

HttpServer::~HttpServer() { stop(); }

Result<std::unique_ptr<HttpServer>> HttpServer::start(Options options, Handler handler) {
    if (!handler) return makeError(ErrorCode::InvalidArgument, "handler is required");
    if (options.max_connections == 0) return makeError(ErrorCode::InvalidArgument, "max_connections must be positive");
    auto impl = std::make_unique<Impl>();
    // Jen smycka: adresa neni volba.
    Result<net::TcpListener> listener = net::TcpListener::listen("127.0.0.1", options.port);
    if (!listener.ok()) return listener.error();
    Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
    if (!waker.ok()) return waker.error();
    impl->options = std::move(options);
    impl->handler = std::move(handler);
    impl->listener = listener.take();
    impl->accept_waker = waker.take();
    Impl* const raw = impl.get();
    impl->accept_thread = std::thread([raw] { raw->acceptLoop(); });
    return std::unique_ptr<HttpServer>(new HttpServer(std::move(impl)));
}

uint16_t HttpServer::port() const noexcept { return impl_->listener.port(); }

void HttpServer::stop() {
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->stopped) return;
        impl_->stopped = true;
    }
    impl_->stopping.store(true);
    impl_->accept_waker->wake();
    if (impl_->accept_thread.joinable()) impl_->accept_thread.join();
    impl_->listener.close();
    impl_->reap(true);
}

}  // namespace ithaca::ap::local_ui
