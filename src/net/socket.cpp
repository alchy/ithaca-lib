// @component net
// @purpose   Implementace soketu TCP, budiku a naslouchani nad Winsock (Windows) a BSD sokety (Linux, macOS).
// @depends   -
// @thread    any
//
// Rozdily systemu jsou jen v teto jednotce: typ popisovace, kody chyb, neblokujici rezim, cekani
// (select na Windows, poll jinde) a budik (na Windows soket UDP na 127.0.0.1 spojeny sam se sebou,
// jinde roura). Vse nad tim je spolecne.
#include <ithaca/net/socket.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <arpa/inet.h>
#  include <cerrno>
#  include <fcntl.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <netinet/tcp.h>
#  include <poll.h>
#  include <sys/socket.h>
#  include <sys/types.h>
#  include <unistd.h>
#endif

namespace ithaca::net {

namespace {

using Clock = std::chrono::steady_clock;

#if defined(_WIN32)
using NativeSocket = SOCKET;
using SocketLength = int;
constexpr NativeSocket kInvalid = INVALID_SOCKET;

// Winsock se inicializuje jednou za proces a neuvolnuje se (soket muze zit do konce procesu).
bool platformReady() {
    static const bool ready = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}
// Sdilena knihovna se nesmi vyjmout z pameti pod bezicim odpojenym vlaknem DNS.
void pinModule() noexcept {
    static const bool pinned = [] {
        HMODULE module = nullptr;
        return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                  reinterpret_cast<LPCWSTR>(&platformReady), &module) != 0;
    }();
    (void)pinned;
}
int  lastError() noexcept { return WSAGetLastError(); }
bool wouldBlock(int code) noexcept { return code == WSAEWOULDBLOCK || code == WSAEINPROGRESS; }
bool interrupted(int code) noexcept { return code == WSAEINTR; }
// accept: cekajici spojeni zaniklo driv, nez se prevzalo (protejsek poslal RST) - zkusit dalsi, ne chyba.
bool acceptRetry(int code) noexcept { return code == WSAECONNRESET || code == WSAENETDOWN; }
constexpr int kAcceptRetries = 64;
void closeNative(NativeSocket socket) noexcept { closesocket(socket); }
bool setNonBlocking(NativeSocket socket) noexcept {
    u_long enabled = 1;
    if (ioctlsocket(socket, FIONBIO, &enabled) != 0) return false;
    // Soket se nededi do podprocesu (i prijaty soket z accept; nove sokety uz vznikaji nededicne, openSocket).
    (void)SetHandleInformation(reinterpret_cast<HANDLE>(socket), HANDLE_FLAG_INHERIT, 0);
    return true;
}
// Novy soket, ktery se nededi do podprocesu (stejne jako FD_CLOEXEC na POSIX).
NativeSocket openSocket(int family, int type, int protocol) noexcept {
    return WSASocketW(family, type, protocol, nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
}
constexpr int kSendFlags = 0;
#else
using NativeSocket = int;
using SocketLength = socklen_t;
constexpr NativeSocket kInvalid = -1;

bool platformReady() { return true; }
void pinModule() noexcept {}
int  lastError() noexcept { return errno; }
bool wouldBlock(int code) noexcept { return code == EAGAIN || code == EWOULDBLOCK || code == EINPROGRESS; }
bool interrupted(int code) noexcept { return code == EINTR; }
// accept: cekajici spojeni zaniklo driv, nez se prevzalo (ECONNABORTED na macOS/BSD), nebo sitova chyba,
// kterou Linux podle accept(2) hlasi u noveho spojeni a ktera se ma brat jako EAGAIN - zkusit dalsi, ne chyba.
bool acceptRetry(int code) noexcept {
    switch (code) {
    case ECONNABORTED:
    case EPROTO:
    case ENETDOWN:
    case ENOPROTOOPT:
    case EHOSTDOWN:
    case EHOSTUNREACH:
    case EOPNOTSUPP:
    case ENETUNREACH:
#  if defined(ENONET)
    case ENONET:
#  endif
        return true;
    default:
        return false;
    }
}
constexpr int kAcceptRetries = 64;
void closeNative(NativeSocket socket) noexcept { ::close(socket); }
// Novy soket, ktery se nededi do podprocesu: SOCK_CLOEXEC kde je, jinak FD_CLOEXEC v setNonBlocking.
NativeSocket openSocket(int family, int type, int protocol) noexcept {
#  if defined(SOCK_CLOEXEC)
    return ::socket(family, type | SOCK_CLOEXEC, protocol);   // atomicky (Linux): zadne okno pro fork
#  else
    return ::socket(family, type, protocol);
#  endif
}
bool setNonBlocking(NativeSocket socket) noexcept {
    const int flags = fcntl(socket, F_GETFL, 0);
    if (flags < 0 || fcntl(socket, F_SETFL, flags | O_NONBLOCK) != 0) return false;
    const int descriptor_flags = fcntl(socket, F_GETFD, 0);
    if (descriptor_flags >= 0) (void)fcntl(socket, F_SETFD, descriptor_flags | FD_CLOEXEC);   // nededi se do podprocesu
    return true;
}
#  if defined(MSG_NOSIGNAL)
constexpr int kSendFlags = MSG_NOSIGNAL;   // Linux: zapis do zavreneho spojeni nesmi poslat SIGPIPE
#  else
constexpr int kSendFlags = 0;              // macOS: SO_NOSIGPIPE na soketu (prepareSocket)
#  endif
#endif

NativeSocket nativeOf(SocketHandle handle) noexcept { return static_cast<NativeSocket>(handle); }
SocketHandle handleOf(NativeSocket socket) noexcept {
    return socket == kInvalid ? kNoSocket : static_cast<SocketHandle>(socket);
}

std::string errorNumberText(const char* operation, int code) {
    return std::string(operation) + " failed (system error " + std::to_string(code) + ")";
}

void setOption(NativeSocket socket, int level, int name, int value) noexcept {
    (void)setsockopt(socket, level, name, reinterpret_cast<const char*>(&value), sizeof(value));
}

// Volby spojeneho soketu; selhani volby neni chyba spojeni.
void prepareSocket(NativeSocket socket, bool no_delay, bool keep_alive) noexcept {
    if (no_delay) setOption(socket, IPPROTO_TCP, TCP_NODELAY, 1);
    if (keep_alive) setOption(socket, SOL_SOCKET, SO_KEEPALIVE, 1);
#if defined(SO_NOSIGPIPE)
    setOption(socket, SOL_SOCKET, SO_NOSIGPIPE, 1);
#endif
}

std::string addressText(const sockaddr* address, SocketLength length) {
    char host[NI_MAXHOST] = {};
    char service[NI_MAXSERV] = {};
    if (getnameinfo(address, length, host, sizeof(host), service, sizeof(service), NI_NUMERICHOST | NI_NUMERICSERV) != 0) {
        return {};
    }
    if (address->sa_family == AF_INET6) return "[" + std::string(host) + "]:" + service;
    return std::string(host) + ":" + service;
}

int remainingMs(Clock::time_point deadline) noexcept {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
    return left <= 0 ? 0 : static_cast<int>(std::min<long long>(left, 0x7fffffff));
}

// Spolecne cekani nad nejvys dvema popisovaci: soket (smi chybet) a budik (smi chybet).
WaitResult waitOn(NativeSocket socket, bool want_read, bool want_write, int timeout_ms, const Waker* waker) noexcept {
    WaitResult result;
    const bool has_socket = socket != kInvalid && (want_read || want_write);
    const NativeSocket wake_socket = waker != nullptr ? nativeOf(waker->waitHandle()) : kInvalid;
    const bool infinite = timeout_ms < 0;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(infinite ? 0 : timeout_ms);
    for (;;) {
        const int wait_ms = infinite ? -1 : remainingMs(deadline);
#if defined(_WIN32)
        fd_set read_set;
        fd_set write_set;
        fd_set error_set;
        FD_ZERO(&read_set);
        FD_ZERO(&write_set);
        FD_ZERO(&error_set);
        if (has_socket && want_read) FD_SET(socket, &read_set);
        if (has_socket && want_write) FD_SET(socket, &write_set);
        if (has_socket) FD_SET(socket, &error_set);
        if (wake_socket != kInvalid) FD_SET(wake_socket, &read_set);
        if (!has_socket && wake_socket == kInvalid) {
            // select bez popisovacu na Windows selze; jen pockej.
            Sleep(wait_ms < 0 ? INFINITE : static_cast<DWORD>(wait_ms));
            result.timed_out = true;
            return result;
        }
        timeval time{};
        time.tv_sec = wait_ms / 1000;
        time.tv_usec = (wait_ms % 1000) * 1000;
        const int ready = select(0, &read_set, &write_set, &error_set, wait_ms < 0 ? nullptr : &time);
        if (ready < 0) {
            if (interrupted(lastError())) continue;
            result.failed = true;
            return result;
        }
        if (ready == 0) {
            result.timed_out = true;
            return result;
        }
        if (wake_socket != kInvalid && FD_ISSET(wake_socket, &read_set)) result.woken = true;
        if (has_socket) {
            if (FD_ISSET(socket, &read_set)) result.readable = true;
            if (FD_ISSET(socket, &write_set)) result.writable = true;
            // Neuspesne neblokujici spojeni hlasi Windows v mnozine chyb: vola se pak SO_ERROR.
            if (FD_ISSET(socket, &error_set)) result.readable = result.writable = true;
        }
        return result;
#else
        pollfd entries[2];
        nfds_t count = 0;
        int    socket_index = -1;
        int    wake_index = -1;
        if (has_socket) {
            socket_index = static_cast<int>(count);
            entries[count++] = pollfd{socket, static_cast<short>((want_read ? POLLIN : 0) | (want_write ? POLLOUT : 0)), 0};
        }
        if (wake_socket != kInvalid) {
            wake_index = static_cast<int>(count);
            entries[count++] = pollfd{wake_socket, POLLIN, 0};
        }
        const int ready = poll(entries, count, wait_ms);
        if (ready < 0) {
            if (interrupted(lastError())) continue;
            result.failed = true;
            return result;
        }
        if (ready == 0) {
            result.timed_out = true;
            return result;
        }
        if (wake_index >= 0 && (entries[wake_index].revents & POLLIN) != 0) result.woken = true;
        if (socket_index >= 0) {
            const short events = entries[socket_index].revents;
            if ((events & POLLNVAL) != 0) result.failed = true;
            // Chyba a zaveseni se projevi pri cteni / zapisu (nebo v SO_ERROR u spojovani).
            if ((events & (POLLIN | POLLERR | POLLHUP)) != 0 && want_read) result.readable = true;
            if ((events & (POLLOUT | POLLERR | POLLHUP)) != 0 && want_write) result.writable = true;
        }
        return result;
#endif
    }
}

struct AddressList {
    addrinfo* head = nullptr;
    AddressList() noexcept = default;
    ~AddressList() {
        if (head != nullptr) freeaddrinfo(head);
    }
    AddressList(const AddressList&) = delete;
    AddressList& operator=(const AddressList&) = delete;
    AddressList(AddressList&& other) noexcept : head(std::exchange(other.head, nullptr)) {}
    AddressList& operator=(AddressList&& other) noexcept {
        if (this != &other) {
            if (head != nullptr) freeaddrinfo(head);
            head = std::exchange(other.head, nullptr);
        }
        return *this;
    }
};

struct ResolveState {
    std::mutex              mutex;
    std::condition_variable cv;
    bool                    done = false;
    int                     error = 0;
    AddressList             addresses;
};

// Preklad jmena ohraniceny `deadline` s rychlou cestou pro ciselne IP literaly (AI_NUMERICHOST:
// zadne vlakno ani DNS dotaz). Pokud getaddrinfo blokuje pres deadline, vraci Timeout a odpojene
// vlakno uvolni AddressList samo ve sdilenem stavu, jakmile getaddrinfo skonci.
Result<AddressList> resolveAddresses(const std::string& host, const std::string& service, Clock::time_point deadline,
                                     Waker* cancel) {
    {
        addrinfo numeric_hints{};
        numeric_hints.ai_family = AF_UNSPEC;
        numeric_hints.ai_socktype = SOCK_STREAM;
        numeric_hints.ai_protocol = IPPROTO_TCP;
        numeric_hints.ai_flags = AI_NUMERICHOST;
#if defined(AI_NUMERICSERV)
        numeric_hints.ai_flags |= AI_NUMERICSERV;
#endif
        AddressList numeric;
        if (getaddrinfo(host.c_str(), service.c_str(), &numeric_hints, &numeric.head) == 0 && numeric.head != nullptr) {
            return numeric;
        }
    }

    if (cancel != nullptr && waitOn(kInvalid, false, false, 0, cancel).woken) {
        return makeError(ErrorCode::Cancelled, "connect was cancelled");
    }
    if (remainingMs(deadline) == 0) {
        return makeError(ErrorCode::Timeout, "DNS resolution timed out");
    }

    auto state = std::make_shared<ResolveState>();
    pinModule();
    try {
        std::thread([state, host, service]() noexcept {
            addrinfo hints{};
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;
#if defined(AI_NUMERICSERV)
            hints.ai_flags = AI_NUMERICSERV;
#endif
            addrinfo* head = nullptr;
            const int rc = getaddrinfo(host.c_str(), service.c_str(), &hints, &head);
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->error = rc;
                state->addresses.head = head;
                state->done = true;
            }
            state->cv.notify_all();
        }).detach();
    } catch (const std::system_error&) {
        return makeError(ErrorCode::Io, "cannot start DNS resolver thread");
    }

    std::unique_lock<std::mutex> lock(state->mutex);
    for (;;) {
        if (state->done) break;
        if (cancel != nullptr && waitOn(kInvalid, false, false, 0, cancel).woken) {
            return makeError(ErrorCode::Cancelled, "connect was cancelled");
        }
        const int left = remainingMs(deadline);
        if (left <= 0) {
            return makeError(ErrorCode::Timeout, "DNS resolution timed out");
        }
        const int slice = cancel != nullptr ? std::min(left, 50) : left;
        state->cv.wait_for(lock, std::chrono::milliseconds(slice), [&] { return state->done; });
    }
    const int   resolved = state->error;
    AddressList addresses = std::move(state->addresses);
    lock.unlock();

    if (resolved != 0 || addresses.head == nullptr) {
        return makeError(ErrorCode::NotFound, "cannot resolve host name (resolver error " + std::to_string(resolved) + ")");
    }
    return addresses;
}

// Jeden pokus o spojeni na jednu adresu. Vraci soket, nebo kInvalid a kod chyby / priznak.
struct Attempt {
    NativeSocket socket = kInvalid;
    int          error = 0;
    bool         timed_out = false;
    bool         cancelled = false;
};

Attempt connectOne(const addrinfo& address, int timeout_ms, Waker* cancel) noexcept {
    Attempt attempt;
    const NativeSocket socket = openSocket(address.ai_family, address.ai_socktype, address.ai_protocol);
    if (socket == kInvalid) {
        attempt.error = lastError();
        return attempt;
    }
    if (!setNonBlocking(socket)) {
        attempt.error = lastError();
        closeNative(socket);
        return attempt;
    }
    if (::connect(socket, address.ai_addr, static_cast<SocketLength>(address.ai_addrlen)) != 0) {
        const int code = lastError();
        if (!wouldBlock(code) && !interrupted(code)) {
            attempt.error = code;
            closeNative(socket);
            return attempt;
        }
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
        for (;;) {
            const WaitResult waited = waitOn(socket, false, true, remainingMs(deadline), cancel);
            if (waited.woken) {
                attempt.cancelled = true;
                closeNative(socket);
                return attempt;
            }
            if (waited.failed || waited.timed_out) {
                attempt.timed_out = waited.timed_out;
                attempt.error = waited.failed ? lastError() : 0;
                closeNative(socket);
                return attempt;
            }
            if (waited.writable) break;
        }
        int          pending = 0;
        SocketLength length = sizeof(pending);
        if (getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&pending), &length) != 0) pending = lastError();
        if (pending != 0) {
            attempt.error = pending;
            closeNative(socket);
            return attempt;
        }
    }
    attempt.socket = socket;
    return attempt;
}

}  // namespace

// ---- Waker ------------------------------------------------------------------------------------------

Result<std::unique_ptr<Waker>> Waker::create() {
    if (!platformReady()) return makeError(ErrorCode::Io, "network stack is not available");
    std::unique_ptr<Waker> waker(new Waker());
#if defined(_WIN32)
    // Soket UDP na 127.0.0.1 spojeny sam se sebou: zapis jednoho bajtu ho ucini citelnym.
    const NativeSocket socket = openSocket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket == kInvalid) return makeError(ErrorCode::Io, errorNumberText("socket", lastError()));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    int length = sizeof(address);
    if (bind(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
        getsockname(socket, reinterpret_cast<sockaddr*>(&address), &length) != 0 ||
        ::connect(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 || !setNonBlocking(socket)) {
        const int code = lastError();
        closeNative(socket);
        return makeError(ErrorCode::Io, errorNumberText("wake socket", code));
    }
    waker->read_ = waker->write_ = handleOf(socket);
#else
    int ends[2] = {-1, -1};
    if (pipe(ends) != 0) return makeError(ErrorCode::Io, errorNumberText("pipe", lastError()));
    (void)setNonBlocking(ends[0]);
    (void)setNonBlocking(ends[1]);
    waker->read_ = ends[0];
    waker->write_ = ends[1];
#endif
    return waker;
}

Waker::~Waker() {
    if (read_ != kNoSocket) closeNative(nativeOf(read_));
    if (write_ != kNoSocket && write_ != read_) closeNative(nativeOf(write_));
}

void Waker::wake() noexcept {
    const char byte = 1;
#if defined(_WIN32)
    (void)::send(nativeOf(write_), &byte, 1, 0);
#else
    // Plna roura = probuzeni uz ceka; chyba se ignoruje.
    const ssize_t written = ::write(nativeOf(write_), &byte, 1);
    (void)written;
#endif
}

void Waker::reset() noexcept {
    char buffer[64];
    for (;;) {
#if defined(_WIN32)
        if (::recv(nativeOf(read_), buffer, sizeof(buffer), 0) <= 0) return;
#else
        if (::read(nativeOf(read_), buffer, sizeof(buffer)) <= 0) return;
#endif
    }
}

bool Waker::wait(int timeout_ms) noexcept {
    const WaitResult waited = waitOn(kInvalid, false, false, timeout_ms, this);
    if (waited.woken) reset();
    return waited.woken;
}

// ---- TcpSocket --------------------------------------------------------------------------------------

TcpSocket::~TcpSocket() { close(); }

TcpSocket::TcpSocket(TcpSocket&& other) noexcept
    : handle_(std::exchange(other.handle_, kNoSocket)), peer_address_(std::move(other.peer_address_)) {}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, kNoSocket);
        peer_address_ = std::move(other.peer_address_);
    }
    return *this;
}

Result<TcpSocket> TcpSocket::connect(const std::string& host, uint16_t port, const ConnectOptions& options, Waker* cancel) {
    if (host.empty() || port == 0) return makeError(ErrorCode::InvalidArgument, "host and port are required");
    if (!platformReady()) return makeError(ErrorCode::Io, "network stack is not available");
    if (cancel != nullptr && waitOn(kInvalid, false, false, 0, cancel).woken) {
        return makeError(ErrorCode::Cancelled, "connect was cancelled");
    }

    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(std::max(options.timeout_ms, 1));
    const std::string       service = std::to_string(port);
    Result<AddressList>     resolved = resolveAddresses(host, service, deadline, cancel);
    if (!resolved.ok()) return resolved.error();
    const AddressList addresses = resolved.take();

    size_t total = 0;
    for (const addrinfo* entry = addresses.head; entry != nullptr; entry = entry->ai_next) ++total;

    int    last_error = 0;
    bool   timed_out = false;
    size_t index = 0;
    for (const addrinfo* entry = addresses.head; entry != nullptr; entry = entry->ai_next, ++index) {
        const int remaining = remainingMs(deadline);
        if (remaining == 0) {
            timed_out = true;
            break;
        }
        // Kazda adresa dostane rovny dil zbyvajiciho casu, aby jedna mlcici adresa nevzala vse.
        const int share = std::max(1, remaining / static_cast<int>(total - index));
        const Attempt attempt = connectOne(*entry, share, cancel);
        if (attempt.cancelled) return makeError(ErrorCode::Cancelled, "connect was cancelled");
        if (attempt.socket != kInvalid) {
            prepareSocket(attempt.socket, options.no_delay, options.keep_alive);
            TcpSocket socket;
            socket.handle_ = handleOf(attempt.socket);
            socket.peer_address_ = addressText(entry->ai_addr, static_cast<SocketLength>(entry->ai_addrlen));
            return socket;
        }
        timed_out = attempt.timed_out;
        if (attempt.error != 0) last_error = attempt.error;
    }
    if (timed_out && last_error == 0) return makeError(ErrorCode::Timeout, "connect timed out");
    if (timed_out) return makeError(ErrorCode::Timeout, "connect timed out (last system error " + std::to_string(last_error) + ")");
    return makeError(ErrorCode::Io, errorNumberText("connect", last_error));
}

IoResult TcpSocket::send(std::span<const uint8_t> data) noexcept {
    if (handle_ == kNoSocket) return {IoStatus::Failed, 0};
    if (data.empty()) return {IoStatus::Ok, 0};
    for (;;) {
        const size_t chunk = std::min<size_t>(data.size(), 1u << 20);
        const auto sent = ::send(nativeOf(handle_), reinterpret_cast<const char*>(data.data()),
                                 static_cast<int>(chunk), kSendFlags);
        if (sent > 0) return {IoStatus::Ok, static_cast<size_t>(sent)};
        const int code = lastError();
        if (interrupted(code)) continue;
        return {wouldBlock(code) ? IoStatus::WouldBlock : IoStatus::Failed, 0};
    }
}

IoResult TcpSocket::receive(std::span<uint8_t> buffer) noexcept {
    if (handle_ == kNoSocket) return {IoStatus::Failed, 0};
    if (buffer.empty()) return {IoStatus::Ok, 0};
    for (;;) {
        const size_t chunk = std::min<size_t>(buffer.size(), 1u << 20);
        const auto received = ::recv(nativeOf(handle_), reinterpret_cast<char*>(buffer.data()), static_cast<int>(chunk), 0);
        if (received > 0) return {IoStatus::Ok, static_cast<size_t>(received)};
        if (received == 0) return {IoStatus::Closed, 0};
        const int code = lastError();
        if (interrupted(code)) continue;
        return {wouldBlock(code) ? IoStatus::WouldBlock : IoStatus::Failed, 0};
    }
}

WaitResult TcpSocket::wait(bool want_read, bool want_write, int timeout_ms, Waker* waker) noexcept {
    return waitOn(handle_ == kNoSocket ? kInvalid : nativeOf(handle_), want_read, want_write, timeout_ms, waker);
}

void TcpSocket::shutdownSend() noexcept {
    if (handle_ == kNoSocket) return;
#if defined(_WIN32)
    (void)::shutdown(nativeOf(handle_), SD_SEND);
#else
    (void)::shutdown(nativeOf(handle_), SHUT_WR);
#endif
}

SocketHandle TcpSocket::release() noexcept {
    const SocketHandle handle = handle_;
    handle_ = kNoSocket;
    peer_address_.clear();
    return handle;
}

Result<std::pair<TcpSocket, TcpSocket>> TcpSocket::pair() {
    if (!platformReady()) return makeError(ErrorCode::Io, "network stack is not available");
    NativeSocket ends[2] = {kInvalid, kInvalid};
#if defined(_WIN32)
    // Naslouchani na 127.0.0.1 s portem od systemu, jedno spojeni, hned zavrit.
    const NativeSocket listener = openSocket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == kInvalid) return makeError(ErrorCode::Io, errorNumberText("socket", lastError()));
    setOption(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int length = sizeof(address);
    bool ok = bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0 &&
              getsockname(listener, reinterpret_cast<sockaddr*>(&address), &length) == 0 && ::listen(listener, 1) == 0;
    if (ok) {
        ends[0] = openSocket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        ok = ends[0] != kInvalid && ::connect(ends[0], reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0;
    }
    if (ok) {
        ends[1] = ::accept(listener, nullptr, nullptr);
        ok = ends[1] != kInvalid;
    }
    int code = ok ? 0 : lastError();
    closeNative(listener);
    if (ok) {
        // Prijaty soket musi byt druhy konec NASEHO spojeni: jeho protejsek = mistni adresa ends[0].
        sockaddr_in own{};
        sockaddr_in peer{};
        int own_length = sizeof(own);
        int peer_length = sizeof(peer);
        ok = getsockname(ends[0], reinterpret_cast<sockaddr*>(&own), &own_length) == 0 &&
             getpeername(ends[1], reinterpret_cast<sockaddr*>(&peer), &peer_length) == 0 &&
             own.sin_port == peer.sin_port && own.sin_addr.s_addr == peer.sin_addr.s_addr;
        if (!ok) code = WSAECONNREFUSED;
    }
    if (!ok) {
        if (ends[0] != kInvalid) closeNative(ends[0]);
        if (ends[1] != kInvalid) closeNative(ends[1]);
        return makeError(ErrorCode::Io, errorNumberText("socket pair", code));
    }
    prepareSocket(ends[0], true, false);
    prepareSocket(ends[1], true, false);
#else
#  if defined(SOCK_CLOEXEC)
    constexpr int kPairType = SOCK_STREAM | SOCK_CLOEXEC;   // atomicky (Linux); jinde FD_CLOEXEC v setNonBlocking
#  else
    constexpr int kPairType = SOCK_STREAM;
#  endif
    if (socketpair(AF_UNIX, kPairType, 0, ends) != 0) return makeError(ErrorCode::Io, errorNumberText("socketpair", lastError()));
#  if defined(SO_NOSIGPIPE)
    setOption(ends[0], SOL_SOCKET, SO_NOSIGPIPE, 1);
    setOption(ends[1], SOL_SOCKET, SO_NOSIGPIPE, 1);
#  endif
#endif
    if (!setNonBlocking(ends[0]) || !setNonBlocking(ends[1])) {
        const int failed = lastError();
        closeNative(ends[0]);
        closeNative(ends[1]);
        return makeError(ErrorCode::Io, errorNumberText("socket pair", failed));
    }
    std::pair<TcpSocket, TcpSocket> result;
    result.first.handle_ = handleOf(ends[0]);
    result.second.handle_ = handleOf(ends[1]);
    result.first.peer_address_ = "pair";
    result.second.peer_address_ = "pair";
    return result;
}

void TcpSocket::close() noexcept {
    if (handle_ == kNoSocket) return;
    closeNative(nativeOf(handle_));
    handle_ = kNoSocket;
}

// ---- TcpListener ------------------------------------------------------------------------------------

TcpListener::~TcpListener() { close(); }

TcpListener::TcpListener(TcpListener&& other) noexcept
    : handle_(std::exchange(other.handle_, kNoSocket)), port_(std::exchange(other.port_, uint16_t{0})) {}

TcpListener& TcpListener::operator=(TcpListener&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = std::exchange(other.handle_, kNoSocket);
        port_ = std::exchange(other.port_, uint16_t{0});
    }
    return *this;
}

Result<TcpListener> TcpListener::listen(const std::string& address, uint16_t port) {
    if (!platformReady()) return makeError(ErrorCode::Io, "network stack is not available");
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_NUMERICHOST | AI_PASSIVE;
    AddressList addresses;
    const std::string service = std::to_string(port);
    if (getaddrinfo(address.c_str(), service.c_str(), &hints, &addresses.head) != 0 || addresses.head == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "listen address must be a numeric address");
    }
    const addrinfo& entry = *addresses.head;
    const NativeSocket socket = openSocket(entry.ai_family, entry.ai_socktype, entry.ai_protocol);
    if (socket == kInvalid) return makeError(ErrorCode::Io, errorNumberText("socket", lastError()));
#if !defined(_WIN32)
    setOption(socket, SOL_SOCKET, SO_REUSEADDR, 1);   // na Windows by volba dovolila port prevzit
#endif
    sockaddr_storage bound{};
    SocketLength     bound_length = sizeof(bound);
    if (bind(socket, entry.ai_addr, static_cast<SocketLength>(entry.ai_addrlen)) != 0 || ::listen(socket, 16) != 0 ||
        getsockname(socket, reinterpret_cast<sockaddr*>(&bound), &bound_length) != 0 || !setNonBlocking(socket)) {
        const int code = lastError();
        closeNative(socket);
        return makeError(ErrorCode::Io, errorNumberText("listen", code));
    }
    TcpListener listener;
    listener.handle_ = handleOf(socket);
    listener.port_ = ntohs(bound.ss_family == AF_INET6 ? reinterpret_cast<const sockaddr_in6*>(&bound)->sin6_port
                                                       : reinterpret_cast<const sockaddr_in*>(&bound)->sin_port);
    return listener;
}

ListenError listenErrorFromSystem(int system_error) noexcept {
    if (system_error == 0) return ListenError::None;
#if defined(_WIN32)
    switch (system_error) {
        case WSAEADDRINUSE: return ListenError::AddressInUse;
        case WSAEACCES: return ListenError::PermissionDenied;
        case WSAEADDRNOTAVAIL:
        case WSAEAFNOSUPPORT: return ListenError::AddressUnavailable;
        default: return ListenError::Other;
    }
#else
    switch (system_error) {
        case EADDRINUSE: return ListenError::AddressInUse;
        case EACCES:
        case EPERM: return ListenError::PermissionDenied;
        case EADDRNOTAVAIL:
        case EAFNOSUPPORT: return ListenError::AddressUnavailable;
        default: return ListenError::Other;
    }
#endif
}

Result<TcpListener> TcpListener::listen(const std::string& address, uint16_t port, const ListenOptions& options,
                                        ListenError* error) {
    ListenError ignored = ListenError::None;
    ListenError& kind = error != nullptr ? *error : ignored;
    kind = ListenError::None;
    if (!platformReady()) {
        kind = ListenError::Other;
        return makeError(ErrorCode::Io, "network stack is not available");
    }
    if (address.empty()) {
        kind = ListenError::AddressUnavailable;
        return makeError(ErrorCode::InvalidArgument, "listen address is empty");
    }
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE | (options.resolve_name ? 0 : AI_NUMERICHOST);
    AddressList       addresses;
    const std::string service = std::to_string(port);
    if (getaddrinfo(address.c_str(), service.c_str(), &hints, &addresses.head) != 0 || addresses.head == nullptr) {
        kind = ListenError::AddressUnavailable;
        return options.resolve_name ? makeError(ErrorCode::NotFound, "listen address cannot be resolved")
                                    : makeError(ErrorCode::InvalidArgument, "listen address must be a numeric address");
    }
    const addrinfo&    entry = *addresses.head;
    const NativeSocket socket = openSocket(entry.ai_family, entry.ai_socktype, entry.ai_protocol);
    if (socket == kInvalid) {
        const int code = lastError();
        kind = listenErrorFromSystem(code);
        return makeError(ErrorCode::Io, errorNumberText("socket", code));
    }
    // Selhani: zavre soket, vyplni druh chyby a vrati Io s cislem chyby systemu (bez adresy).
    const auto fail = [&](const char* operation, int code, ListenError forced) -> Error {
        closeNative(socket);
        kind = forced != ListenError::None ? forced : listenErrorFromSystem(code);
        if (kind == ListenError::None) kind = ListenError::Other;   // selhani bez kodu (nemelo by nastat)
        return makeError(ErrorCode::Io, errorNumberText(operation, code));
    };
#if defined(_WIN32)
    // Port nikdo jiny neprevezme. Bez volby by jiny proces mohl port prevzit: selhani = Io/Other,
    // nenaslouchat potichu slabeji, nez se slibuje.
    const int exclusive = 1;
    if (setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive), sizeof(exclusive)) != 0) {
        return fail("setsockopt", lastError(), ListenError::Other);
    }
#else
    setOption(socket, SOL_SOCKET, SO_REUSEADDR, 1);          // port po zavrenem spojeni (TIME_WAIT) hned znovu
#endif
    if (entry.ai_family == AF_INET6) {
        const int v6only = options.dual_stack ? 0 : 1;
        if (setsockopt(socket, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6only), sizeof(v6only)) != 0)
            return fail("ipv6 only option", lastError(), ListenError::Other);   // dual-stack nejde: nenaslouchat jen na IPv6 potichu
    }
    if (bind(socket, entry.ai_addr, static_cast<SocketLength>(entry.ai_addrlen)) != 0) {
        const int code = lastError();
#if defined(_WIN32)
        const bool bad_address = code == WSAEINVAL;
#else
        const bool bad_address = code == EINVAL;   // napr. link-local IPv6 bez scope
#endif
        return fail("bind", code, bad_address ? ListenError::AddressUnavailable : ListenError::None);
    }
    sockaddr_storage bound{};
    SocketLength     bound_length = sizeof(bound);
    const int        backlog = options.backlog > 0 ? options.backlog : 16;
    if (::listen(socket, backlog) != 0 || getsockname(socket, reinterpret_cast<sockaddr*>(&bound), &bound_length) != 0 ||
        !setNonBlocking(socket))
        return fail("listen", lastError(), ListenError::None);
    TcpListener listener;
    listener.handle_ = handleOf(socket);
    listener.port_ = ntohs(bound.ss_family == AF_INET6 ? reinterpret_cast<const sockaddr_in6*>(&bound)->sin6_port
                                                       : reinterpret_cast<const sockaddr_in*>(&bound)->sin_port);
    return listener;
}

Result<TcpSocket> TcpListener::accept(int timeout_ms, Waker* waker) {
    if (handle_ == kNoSocket) return makeError(ErrorCode::InvalidArgument, "listener is closed");
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(std::max(timeout_ms, 0));
    int retries = 0;   // preskocena zanikla spojeni; trvala chyba (napr. Windows WSAENETDOWN) nesmi tocit navzdy
    for (;;) {
        const WaitResult waited = waitOn(nativeOf(handle_), true, false, remainingMs(deadline), waker);
        if (waited.woken) return makeError(ErrorCode::Cancelled, "accept was cancelled");
        if (waited.failed) return makeError(ErrorCode::Io, errorNumberText("accept wait", lastError()));
        if (waited.timed_out) return makeError(ErrorCode::Timeout, "no connection arrived in time");
        sockaddr_storage peer{};
        SocketLength     length = sizeof(peer);
#if defined(SOCK_CLOEXEC) && defined(__linux__)
        // accept4: FD_CLOEXEC atomicky (zadne okno pro fork/exec z jineho vlakna).
        const NativeSocket accepted = ::accept4(nativeOf(handle_), reinterpret_cast<sockaddr*>(&peer), &length, SOCK_CLOEXEC);
#else
        const NativeSocket accepted = ::accept(nativeOf(handle_), reinterpret_cast<sockaddr*>(&peer), &length);
#endif
        if (accepted == kInvalid) {
            const int code = lastError();
            if (wouldBlock(code) || interrupted(code)) continue;
            if (acceptRetry(code)) {
                // Po mezi nebo po kAcceptRetries pokusech = Timeout: volajici zkusi znovu pozdeji.
                if (++retries >= kAcceptRetries || Clock::now() >= deadline) {
                    return makeError(ErrorCode::Timeout, "no usable connection arrived in time");
                }
                continue;
            }
            return makeError(ErrorCode::Io, errorNumberText("accept", code));
        }
        if (!setNonBlocking(accepted)) {
            const int code = lastError();
            closeNative(accepted);
            return makeError(ErrorCode::Io, errorNumberText("accept", code));
        }
        prepareSocket(accepted, true, true);
        TcpSocket socket;
        socket.handle_ = handleOf(accepted);
        socket.peer_address_ = addressText(reinterpret_cast<const sockaddr*>(&peer), length);
        return socket;
    }
}

void TcpListener::close() noexcept {
    if (handle_ == kNoSocket) return;
    closeNative(nativeOf(handle_));
    handle_ = kNoSocket;
}

}  // namespace ithaca::net
