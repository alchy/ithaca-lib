// @component net
// @purpose   Zkouska prime cesty UDP: soket IPv4, dotaz STUN a vymena zkusebnich paketu.
// @depends   core
// @thread    any
#include <ithaca/net/punch.h>

#include <ithaca/core/result.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <chrono>
#include <cstring>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <bcrypt.h>
#  include <iphlpapi.h>
#else
#  include <cerrno>
#  include <fcntl.h>
#  include <ifaddrs.h>
#  include <net/if.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <poll.h>
#  include <stdlib.h>
#  include <sys/socket.h>
#  include <unistd.h>
#endif

namespace ithaca::net {
namespace {

using Clock = std::chrono::steady_clock;

constexpr uint8_t kPing = 1;
constexpr uint8_t kPong = 2;
constexpr size_t  kPacket = 4 + 1 + 16 + 8;   // "APP1", druh, token, cas odesilatele
constexpr int     kMaxZeroDatagramDrain = 4096;

#if defined(_WIN32)
using Socket = SOCKET;
bool startNetwork() {
    static const bool started = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}
void closeSocket(intptr_t socket) { closesocket(static_cast<Socket>(socket)); }
#else
using Socket = int;
bool startNetwork() { return true; }
void closeSocket(intptr_t socket) { ::close(static_cast<int>(socket)); }
#endif

void clearSocketError(intptr_t socket) noexcept {
    int       so_error = 0;
    socklen_t err_len = sizeof(so_error);
    (void)::getsockopt(static_cast<Socket>(socket), SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_error), &err_len);
}

sockaddr_in toSystem(const Endpoint& endpoint) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(endpoint.port);
    std::memcpy(&address.sin_addr, endpoint.address.data(), 4);
    return address;
}

Endpoint fromSystem(const sockaddr_in& address) {
    Endpoint endpoint;
    std::memcpy(endpoint.address.data(), &address.sin_addr, 4);
    endpoint.port = ntohs(address.sin_port);
    return endpoint;
}

void sendTo(intptr_t socket, const Endpoint& to, std::span<const uint8_t> data) {
    const sockaddr_in address = toSystem(to);
    (void)::sendto(static_cast<Socket>(socket), reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), 0,
                   reinterpret_cast<const sockaddr*>(&address), sizeof(address));
}

// Ceka na datagram na neblokujicim soketu nejdele do `timeout_ms` (0 = necekajici pokus, < 0 = bez meze).
// Spurious wakeup (EAGAIN / EWOULDBLOCK) nebo 0-bajtovy datagram prepocita zbyvajici cas do deadline.
// Skutecna chyba soketu (POLLERR, POLLNVAL, chyba recvfrom mimo EAGAIN/EINTR) vycisti SO_ERROR a vrati -1.
int receiveWithDeadline(intptr_t socket, int timeout_ms, std::span<uint8_t> buffer, Endpoint& from, Waker* waker,
                        bool* woken) {
    if (woken != nullptr) *woken = false;
    if (socket == -1) return -1;

    const bool has_deadline = timeout_ms > 0;
    const auto deadline = has_deadline ? (Clock::now() + std::chrono::milliseconds(timeout_ms)) : Clock::time_point{};
    int        empty_drained = 0;

    for (;;) {
        int wait_ms = -1;
        if (timeout_ms == 0) {
            wait_ms = 0;
        } else if (has_deadline) {
            const auto now = Clock::now();
            if (now >= deadline) return 0;
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            wait_ms = std::max<int>(1, static_cast<int>(left));
        }

#if defined(_WIN32)
        WSAPOLLFD entries[2] = {
            {static_cast<Socket>(socket), POLLRDNORM, 0},
            {waker != nullptr ? static_cast<Socket>(waker->waitHandle()) : INVALID_SOCKET, POLLRDNORM, 0},
        };
        const ULONG count = waker != nullptr ? 2u : 1u;
        const int   polled = WSAPoll(entries, count, wait_ms);
        if (polled < 0) {
            clearSocketError(socket);
            return -1;
        }
        if (polled == 0) return 0;
#else
        pollfd entries[2] = {
            {static_cast<int>(socket), POLLIN, 0},
            {waker != nullptr ? static_cast<int>(waker->waitHandle()) : -1, POLLIN, 0},
        };
        const nfds_t count = waker != nullptr ? 2u : 1u;
        const int    polled = ::poll(entries, count, wait_ms);
        if (polled < 0) {
            if (errno == EINTR) continue;
            clearSocketError(socket);
            return -1;
        }
        if (polled == 0) return 0;
#endif
        if (waker != nullptr && entries[1].revents != 0) {
            waker->reset();
            if (woken != nullptr) *woken = true;
            return 0;
        }
        if ((entries[0].revents & POLLNVAL) != 0) {
            return -1;
        }
        if ((entries[0].revents & POLLERR) != 0) {
            clearSocketError(socket);
            if ((entries[0].revents & (POLLIN
#if defined(_WIN32)
                                       | POLLRDNORM
#endif
                                       )) == 0) {
                if (timeout_ms == 0 || ++empty_drained >= kMaxZeroDatagramDrain) return 0;
                continue;
            }
        }

        sockaddr_in address{};
        socklen_t   length = sizeof(address);
        const auto  got = ::recvfrom(static_cast<Socket>(socket), reinterpret_cast<char*>(buffer.data()),
                                     static_cast<int>(buffer.size()), 0, reinterpret_cast<sockaddr*>(&address), &length);
        if (got > 0) {
            from = fromSystem(address);
            return static_cast<int>(got);
        }
        if (got == 0) {
            // Prazdny (0-bajtovy) UDP datagram zahodit a pokracovat, aby zaplava prazdnych paketu nevyhladovela platne.
            if (++empty_drained >= kMaxZeroDatagramDrain && timeout_ms == 0) return 0;
            continue;
        }
#if defined(_WIN32)
        const int err = WSAGetLastError();
        if (err == WSAEINTR) continue;
        if (err == WSAEWOULDBLOCK) {
            if (timeout_ms == 0) return 0;
            continue;
        }
        if (err == WSAECONNRESET || err == WSAENETRESET || err == WSAEMSGSIZE) {
            clearSocketError(socket);
            if (++empty_drained >= kMaxZeroDatagramDrain && timeout_ms == 0) return 0;
            continue;
        }
#else
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            if (timeout_ms == 0) return 0;
            continue;
        }
        if (errno == ECONNREFUSED || errno == EHOSTUNREACH || errno == ENETUNREACH) {
            clearSocketError(socket);
            if (++empty_drained >= kMaxZeroDatagramDrain && timeout_ms == 0) return 0;
            continue;
        }
#endif
        clearSocketError(socket);
        return -1;
    }
}

int receiveFrom(intptr_t socket, int timeout_ms, std::span<uint8_t> buffer, Endpoint& from) {
    const int got = receiveWithDeadline(socket, timeout_ms, buffer, from, nullptr, nullptr);
    return got > 0 ? got : 0;
}

// Porovnani bajtu v konstantnim case (net nesmi zaviset na crypto).
bool constantTimeEqualBytes(const uint8_t* left, const uint8_t* right, size_t size) noexcept {
    uint8_t diff = 0;
    for (size_t i = 0; i < size; ++i) diff = static_cast<uint8_t>(diff | (left[i] ^ right[i]));
    return diff == 0;
}

// Kryptograficky nahodne bajty ze systemu (net nesmi zaviset na crypto).
bool fillSystemRandom(std::span<uint8_t> out) noexcept {
#if defined(_WIN32)
    return BCryptGenRandom(nullptr, out.data(), static_cast<ULONG>(out.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    arc4random_buf(out.data(), out.size());
    return true;
#else
    const int fd = ::open("/dev/urandom", O_RDONLY);
    if (fd < 0) return false;
    size_t done = 0;
    while (done < out.size()) {
        const ssize_t got = ::read(fd, out.data() + done, out.size() - done);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) {
            ::close(fd);
            return false;
        }
        done += static_cast<size_t>(got);
    }
    ::close(fd);
    return true;
#endif
}

}  // namespace

bool isAllowedPeerCandidate(const Endpoint& endpoint, bool allow_loopback) noexcept {
    if (endpoint.port == 0) return false;
    const uint8_t a0 = endpoint.address[0];
    const uint8_t a1 = endpoint.address[1];
    if (a0 == 0) return false;                                 // 0.0.0.0/8
    if (a0 == 127 && !allow_loopback) return false;            // 127.0.0.0/8
    if (a0 == 169 && a1 == 254) return false;                  // 169.254.0.0/16 (link-local)
    if ((a0 & 0xF0u) == 224u) return false;                    // 224.0.0.0/4 (multicast)
    if ((a0 & 0xF0u) == 240u) return false;                    // 240.0.0.0/4 (rezervovane + 255.255.255.255)
    return true;
}

std::string Endpoint::text() const {
    return std::to_string(address[0]) + "." + std::to_string(address[1]) + "." + std::to_string(address[2]) + "." +
           std::to_string(address[3]) + ":" + std::to_string(port);
}

UdpProbe::~UdpProbe() { close(); }

void UdpProbe::close() noexcept {
    if (socket_ != -1) {
        closeSocket(socket_);
        socket_ = -1;
        port_ = 0;
    }
}

Status UdpProbe::open() {
    if (socket_ != -1) return makeError(ErrorCode::InvalidArgument, "already open");
    if (!startNetwork()) return makeError(ErrorCode::Io, "network is not available");
#if defined(_WIN32)
    DWORD wsa_flags = WSA_FLAG_OVERLAPPED;
#  ifdef WSA_FLAG_NO_HANDLE_INHERIT
    wsa_flags |= WSA_FLAG_NO_HANDLE_INHERIT;
#  endif
    Socket created = WSASocketW(AF_INET, SOCK_DGRAM, IPPROTO_UDP, nullptr, 0, wsa_flags);
    if (created == INVALID_SOCKET) created = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (created == INVALID_SOCKET) return makeError(ErrorCode::Io, "cannot create a UDP socket");
    (void)SetHandleInformation(reinterpret_cast<HANDLE>(created), HANDLE_FLAG_INHERIT, 0);
#else
#  if defined(SOCK_CLOEXEC)
    Socket created = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, IPPROTO_UDP);
    if (created < 0 && errno == EINVAL) created = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#  else
    const Socket created = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#  endif
    if (created < 0) return makeError(ErrorCode::Io, "cannot create a UDP socket");
    const int fd_flags = fcntl(created, F_GETFD, 0);
    if (fd_flags >= 0) (void)fcntl(created, F_SETFD, fd_flags | FD_CLOEXEC);
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    socklen_t length = sizeof(address);
    if (bind(created, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
        getsockname(created, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        closeSocket(static_cast<intptr_t>(created));
        return makeError(ErrorCode::Io, "cannot bind a UDP socket");
    }
#if defined(_WIN32)
    u_long nonblocking = 1;
    if (ioctlsocket(created, FIONBIO, &nonblocking) != 0) {
        closeSocket(static_cast<intptr_t>(created));
        return makeError(ErrorCode::Io, "cannot set a UDP socket non-blocking");
    }
#else
    const int flags = fcntl(created, F_GETFL, 0);
    if (flags < 0 || fcntl(created, F_SETFL, flags | O_NONBLOCK) != 0) {
        closeSocket(static_cast<intptr_t>(created));
        return makeError(ErrorCode::Io, "cannot set a UDP socket non-blocking");
    }
#endif
    socket_ = static_cast<intptr_t>(created);
    port_ = ntohs(address.sin_port);
#if defined(_WIN32)
    // Odmitnuty port nebo nedostupna sit (ICMP Port / Net Unreachable) jinak vraci chybu pri dalsim cteni.
    BOOL  report = FALSE;
    DWORD returned = 0;
    (void)WSAIoctl(created, _WSAIOW(IOC_VENDOR, 12), &report, sizeof(report), nullptr, 0, &returned, nullptr, nullptr);   // SIO_UDP_CONNRESET
    (void)WSAIoctl(created, _WSAIOW(IOC_VENDOR, 15), &report, sizeof(report), nullptr, 0, &returned, nullptr, nullptr);   // SIO_UDP_NETRESET
#endif
    const int buffer_bytes = 2 << 20;   // rychly prenos po prime ceste, jinak se datagramy ztraceji uz tady
    (void)setsockopt(created, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buffer_bytes), sizeof(buffer_bytes));
    (void)setsockopt(created, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&buffer_bytes), sizeof(buffer_bytes));
    return {};
}

uint16_t UdpProbe::localPort() const { return port_; }

std::vector<Endpoint> UdpProbe::localCandidates() const {
    std::vector<Endpoint> result;
    const auto            add = [&](const sockaddr_in& address) {
        Endpoint endpoint = fromSystem(address);
        endpoint.port = port_;
        // bez smycky (127/8) a adres bez DHCP (169.254/16)
        if (endpoint.address[0] == 127 || (endpoint.address[0] == 169 && endpoint.address[1] == 254)) return;
        if (result.size() < kPunchCandidateMax - 2 && std::find(result.begin(), result.end(), endpoint) == result.end())
            result.push_back(endpoint);
    };
#if defined(_WIN32)
    ULONG                size = 32 * 1024;
    std::vector<uint8_t> buffer;
    IP_ADAPTER_ADDRESSES* adapters = nullptr;
    const ULONG          flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG status = ERROR_BUFFER_OVERFLOW;
    for (int tries = 0; tries < 3 && status == ERROR_BUFFER_OVERFLOW; ++tries) {   // `size` system upravi na potrebnou
        buffer.resize(size);
        adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        status = GetAdaptersAddresses(AF_INET, flags, nullptr, adapters, &size);
    }
    if (status != NO_ERROR) return result;
    // Kandidatu je omezene: nejdriv adaptery s vychozi branou, virtualni (Hyper-V, VirtualBox) az potom.
    for (const bool with_gateway : {true, false}) {
        for (const auto* adapter = adapters; adapter != nullptr; adapter = adapter->Next) {
            if (adapter->OperStatus != IfOperStatusUp || (adapter->FirstGatewayAddress != nullptr) != with_gateway) continue;
            for (const auto* one = adapter->FirstUnicastAddress; one != nullptr; one = one->Next)
                add(*reinterpret_cast<const sockaddr_in*>(one->Address.lpSockaddr));
        }
    }
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return result;
    // Kandidatu je omezene: virtualni rozhrani (docker, veth, mosty) az nakonec.
    const auto virtual_interface = [](const char* name) {
        const std::string_view text(name);
        for (const std::string_view prefix : {"docker", "veth", "br-", "virbr", "cni", "podman"})
            if (text.substr(0, prefix.size()) == prefix) return true;
        return false;
    };
    for (const bool later : {false, true}) {
        for (const ifaddrs* one = list; one != nullptr; one = one->ifa_next) {
            if (one->ifa_addr != nullptr && one->ifa_addr->sa_family == AF_INET && (one->ifa_flags & IFF_UP) != 0 &&
                virtual_interface(one->ifa_name) == later)
                add(*reinterpret_cast<const sockaddr_in*>(one->ifa_addr));
        }
    }
    freeifaddrs(list);
#endif
    return result;
}

Result<Endpoint> UdpProbe::stunMapped(const std::string& host, uint16_t port, int timeout_ms) {
    if (socket_ == -1) return makeError(ErrorCode::InvalidArgument, "not open");
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* found = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || found == nullptr)
        return makeError(ErrorCode::NotFound, "cannot resolve " + host);
    Endpoint server = fromSystem(*reinterpret_cast<const sockaddr_in*>(found->ai_addr));
    freeaddrinfo(found);
    server.port = port;

    // Binding Request: typ 0x0001, delka 0, magicke cislo, 12 nahodnych bajtu transakce.
    std::array<uint8_t, 20> request = {0x00, 0x01, 0x00, 0x00, 0x21, 0x12, 0xa4, 0x42};
    if (!fillSystemRandom(std::span<uint8_t>(request).subspan(8))) {
        return makeError(ErrorCode::Internal, "cannot read random bytes for STUN");
    }

    const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
    auto       resend = Clock::now();
    while (Clock::now() < deadline) {
        if (Clock::now() >= resend) {
            sendTo(socket_, server, request);
            resend = Clock::now() + std::chrono::milliseconds(500);
        }
        std::array<uint8_t, 512> answer{};
        Endpoint                 from;
        const int                got = receiveFrom(socket_, 100, answer, from);
        if (got < 20 || from != server || answer[0] != 0x01 || answer[1] != 0x01 ||
            !constantTimeEqualBytes(answer.data() + 4, request.data() + 4, 16))
            continue;
        const size_t end = std::min<size_t>(static_cast<size_t>(got), 20 + ((answer[2] << 8) | answer[3]));
        for (size_t at = 20; at + 4 <= end;) {
            const unsigned type = (answer[at] << 8) | answer[at + 1];
            const size_t   length = (answer[at + 2] << 8) | answer[at + 3];
            if (at + 4 + length > end) break;
            if (type == 0x0020 && length >= 8 && answer[at + 5] == 0x01) {   // XOR-MAPPED-ADDRESS, IPv4
                Endpoint mapped;
                mapped.port = static_cast<uint16_t>(((answer[at + 6] << 8) | answer[at + 7]) ^ 0x2112);
                for (size_t i = 0; i < 4; ++i) mapped.address[i] = static_cast<uint8_t>(answer[at + 8 + i] ^ request[4 + i]);
                return mapped;
            }
            at += 4 + ((length + 3) / 4) * 4;
        }
        return makeError(ErrorCode::Format, "STUN answer without an address");
    }
    return makeError(ErrorCode::Timeout, "no STUN answer from " + host);
}

PunchResult UdpProbe::punch(std::span<const Endpoint> peers, const PunchOptions& options) {
    PunchResult result;
    if (socket_ == -1 || options.interval_ms < 1) return result;
    const auto start = Clock::now();
    const auto stamp = [&] { return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count()); };
    std::array<uint8_t, kPacket> packet = {'A', 'P', 'P', '1'};
    std::memcpy(packet.data() + 5, options.token.data(), options.token.size());

    auto next = start;
    while (Clock::now() < start + std::chrono::milliseconds(options.duration_ms)) {
        if (options.cancelled && options.cancelled()) break;
        if (Clock::now() >= next) {
            packet[4] = kPing;
            const uint64_t now = stamp();
            for (size_t i = 0; i < 8; ++i) packet[21 + i] = static_cast<uint8_t>(now >> (8 * i));
            for (size_t i = 0; i < peers.size() && i < kPunchCandidateMax; ++i) {
                if (!isAllowedPeerCandidate(peers[i], options.allow_loopback)) continue;
                sendTo(socket_, peers[i], packet);
                ++result.sent;
            }
            next = Clock::now() + std::chrono::milliseconds(options.interval_ms);
        }
        std::array<uint8_t, 64> got{};
        Endpoint                from;
        if (receiveFrom(socket_, 20, got, from) != static_cast<int>(kPacket) || std::memcmp(got.data(), "APP1", 4) != 0 ||
            !constantTimeEqualBytes(got.data() + 5, options.token.data(), options.token.size()))
            continue;
        ++result.received;
        if (got[4] == kPing) {
            if (!result.heard && !result.connected) result.peer = from;
            result.heard = true;
            got[4] = kPong;
            sendTo(socket_, from, std::span<const uint8_t>(got).first(kPacket));
        } else if (got[4] == kPong) {
            uint64_t sent_at = 0;
            for (size_t i = 0; i < 8; ++i) sent_at |= static_cast<uint64_t>(got[21 + i]) << (8 * i);
            const uint32_t rtt = static_cast<uint32_t>(stamp() - std::min<uint64_t>(sent_at, stamp()));
            if (!result.connected) {
                result.connected = true;
                result.peer = from;
                result.rtt_ms = rtt;
            }
            result.rtt_ms = std::min(result.rtt_ms, rtt);
        }
    }
    return result;
}

void UdpProbe::sendDatagram(const Endpoint& to, std::span<const uint8_t> data) {
    if (socket_ != -1) sendTo(socket_, to, data);
}

int UdpProbe::receiveDatagram(std::span<uint8_t> buffer, Endpoint& from, int timeout_ms, Waker* waker, bool* woken) {
    return receiveWithDeadline(socket_, timeout_ms, buffer, from, waker, woken);
}

}  // namespace ithaca::net
