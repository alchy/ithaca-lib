// @component net
// @purpose   Mereni cesty: spolecna smycka po skocich a jeden pokus pro Windows (IcmpSendEcho), Linux (IP_RECVERR) a macOS (SOCK_DGRAM ICMP).
// @depends   core
// @thread    any
#include <ithaca/net/route.h>
#include <ithaca/core/result.h>

#include <algorithm>
#include <chrono>
#include <cstring>

#if defined(_WIN32)
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <iphlpapi.h>
#  include <icmpapi.h>
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <unistd.h>
#  if defined(__linux__)
#    include <linux/errqueue.h>
#    include <poll.h>
#  elif defined(__APPLE__)
#    include <poll.h>
#  endif
#endif

namespace ithaca::net {
namespace {

using Clock = std::chrono::steady_clock;

struct Target {
    sockaddr_storage address{};
    socklen_t        length = 0;
    int              family = 0;
};

enum class Answer : uint8_t { None, Hop, Destination, Unreachable };

struct Reply {
    Answer               answer = Answer::None;
    std::vector<uint8_t> address;
    uint32_t             rtt_ms = 0;
};

#if defined(_WIN32)
// Winsock pro preklad jmen (soket knihovny ho startuje taky; pocitadlo to snese).
bool startNetwork() {
    static const bool started = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}
#else
bool startNetwork() { return true; }
int openProbeSocket(int family, int type, int protocol) noexcept {
#  if defined(SOCK_CLOEXEC)
    int fd = ::socket(family, type | SOCK_CLOEXEC, protocol);
    if (fd < 0) fd = ::socket(family, type, protocol);
#  else
    const int fd = ::socket(family, type, protocol);
#  endif
    if (fd >= 0) {
        const int flags = ::fcntl(fd, F_GETFD, 0);
        if (flags >= 0) (void)::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }
    return fd;
}
#endif

std::vector<uint8_t> bytesOf(const sockaddr* address) {
    if (address->sa_family == AF_INET) {
        const auto* four = reinterpret_cast<const sockaddr_in*>(address);
        const auto* first = reinterpret_cast<const uint8_t*>(&four->sin_addr);
        return {first, first + 4};
    }
    if (address->sa_family == AF_INET6) {
        const auto* six = reinterpret_cast<const sockaddr_in6*>(address);
        const auto* first = reinterpret_cast<const uint8_t*>(&six->sin6_addr);
        return {first, first + 16};
    }
    return {};
}

Result<Target> resolve(const std::string& host) {
    addrinfo hints{};
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* found = nullptr;
    if (host.empty() || !startNetwork() || getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || found == nullptr)
        return makeError(ErrorCode::NotFound, "cannot resolve " + host);
    Target target;
    for (const addrinfo* entry = found; entry != nullptr; entry = entry->ai_next) {
        if (entry->ai_family != AF_INET && entry->ai_family != AF_INET6) continue;
        std::memcpy(&target.address, entry->ai_addr, entry->ai_addrlen);
        target.length = static_cast<socklen_t>(entry->ai_addrlen);
        target.family = entry->ai_family;
        break;
    }
    freeaddrinfo(found);
    if (target.family == 0) return makeError(ErrorCode::NotFound, "no IP address for " + host);
    return target;
}

#if defined(_WIN32)

class Prober {
public:
    explicit Prober(const Target& target) : target_(target), handle_(target.family == AF_INET ? IcmpCreateFile() : Icmp6CreateFile()) {}
    ~Prober() {
        if (handle_ != INVALID_HANDLE_VALUE) IcmpCloseHandle(handle_);
    }
    Prober(const Prober&) = delete;
    Prober& operator=(const Prober&) = delete;

    bool ok() const { return handle_ != INVALID_HANDLE_VALUE; }

    Reply probe(int ttl, int timeout_ms) {
        char                  data[8] = {'i', 't', 'h', 'r', 'o', 'u', 't', 'e'};
        std::vector<uint8_t>  buffer(512);
        IP_OPTION_INFORMATION options{};
        options.Ttl = static_cast<UCHAR>(ttl);
        Reply reply;
        if (target_.family == AF_INET) {
            const IPAddr to = reinterpret_cast<const sockaddr_in&>(target_.address).sin_addr.S_un.S_addr;
            if (IcmpSendEcho(handle_, to, data, sizeof(data), &options, buffer.data(), static_cast<DWORD>(buffer.size()),
                             static_cast<DWORD>(timeout_ms)) == 0)
                return reply;
            const auto* echo = reinterpret_cast<const ICMP_ECHO_REPLY*>(buffer.data());
            reply.answer = classify(echo->Status);
            const auto* first = reinterpret_cast<const uint8_t*>(&echo->Address);
            reply.address.assign(first, first + 4);
            reply.rtt_ms = echo->RoundTripTime;
        } else {
            sockaddr_in6 from{};
            from.sin6_family = AF_INET6;
            sockaddr_in6 to = reinterpret_cast<const sockaddr_in6&>(target_.address);
            if (Icmp6SendEcho2(handle_, nullptr, nullptr, nullptr, &from, &to, data, sizeof(data), &options, buffer.data(),
                               static_cast<DWORD>(buffer.size()), static_cast<DWORD>(timeout_ms)) == 0)
                return reply;
            const auto* echo = reinterpret_cast<const ICMPV6_ECHO_REPLY*>(buffer.data());
            reply.answer = classify(echo->Status);
            const auto* first = reinterpret_cast<const uint8_t*>(&echo->Address.sin6_addr);
            reply.address.assign(first, first + 16);
            reply.rtt_ms = echo->RoundTripTime;
        }
        if (reply.answer == Answer::None) reply.address.clear();
        return reply;
    }

private:
    static Answer classify(ULONG status) {
        if (status == IP_SUCCESS) return Answer::Destination;
        if (status == IP_TTL_EXPIRED_TRANSIT || status == IP_TTL_EXPIRED_REASSEM) return Answer::Hop;
        if (status == IP_DEST_NET_UNREACHABLE || status == IP_DEST_HOST_UNREACHABLE || status == IP_DEST_PORT_UNREACHABLE ||
            status == IP_DEST_PROT_UNREACHABLE)
            return Answer::Unreachable;
        return Answer::None;
    }

    Target target_;
    HANDLE handle_;
};

#elif defined(__linux__)

class Prober {
public:
    explicit Prober(const Target& target) : target_(target) {
        // Datagramovy ICMP povoluje vetsina systemu (ping_group_range); jinak UDP na nevyuzity port.
        const int test = openProbeSocket(target_.family, SOCK_DGRAM, icmpProtocol());
        echo_ = test >= 0;
        if (test >= 0) close(test);
    }

    bool ok() const { return true; }

    Reply probe(int ttl, int timeout_ms) {
        Reply     reply;
        const int fd = openProbeSocket(target_.family, SOCK_DGRAM, echo_ ? icmpProtocol() : IPPROTO_UDP);
        if (fd < 0) return reply;
        const bool four = target_.family == AF_INET;
        const int  on = 1;
        (void)setsockopt(fd, four ? IPPROTO_IP : IPPROTO_IPV6, four ? IP_TTL : IPV6_UNICAST_HOPS, &ttl, sizeof(ttl));
        (void)setsockopt(fd, four ? IPPROTO_IP : IPPROTO_IPV6, four ? IP_RECVERR : IPV6_RECVERR, &on, sizeof(on));
        sockaddr_storage to = target_.address;
        const uint16_t   port = htons(static_cast<uint16_t>(echo_ ? 0 : 33434 + ttl));
        if (four) reinterpret_cast<sockaddr_in&>(to).sin_port = port;
        else reinterpret_cast<sockaddr_in6&>(to).sin6_port = port;
        // ICMP echo: typ 8 (IPv6 128), kod 0; kontrolni soucet a identifikator doplni jadro.
        uint8_t    data[16] = {static_cast<uint8_t>(four ? 8 : 128), 0, 0, 0, 0, 0, 0, static_cast<uint8_t>(ttl)};
        const auto sent = Clock::now();
        if (connect(fd, reinterpret_cast<const sockaddr*>(&to), target_.length) == 0 && send(fd, data, sizeof(data), 0) >= 0)
            wait(fd, sent, timeout_ms, reply);
        close(fd);
        return reply;
    }

private:
    int icmpProtocol() const { return target_.family == AF_INET ? static_cast<int>(IPPROTO_ICMP) : static_cast<int>(IPPROTO_ICMPV6); }

    void wait(int fd, Clock::time_point sent, int timeout_ms, Reply& reply) const {
        for (;;) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sent).count();
            if (elapsed >= timeout_ms) return;
            pollfd entry{fd, POLLIN, 0};
            if (poll(&entry, 1, static_cast<int>(timeout_ms - elapsed)) <= 0) return;
            const auto rtt = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sent).count());
            if ((entry.revents & POLLERR) != 0) {
                uint8_t payload[64];
                uint8_t control[512];
                iovec   part{payload, sizeof(payload)};
                msghdr  message{};
                message.msg_iov = &part;
                message.msg_iovlen = 1;
                message.msg_control = control;
                message.msg_controllen = sizeof(control);
                if (recvmsg(fd, &message, MSG_ERRQUEUE) < 0) return;
                for (cmsghdr* header = CMSG_FIRSTHDR(&message); header != nullptr; header = CMSG_NXTHDR(&message, header)) {
                    const bool four = header->cmsg_level == IPPROTO_IP && header->cmsg_type == IP_RECVERR;
                    const bool six = header->cmsg_level == IPPROTO_IPV6 && header->cmsg_type == IPV6_RECVERR;
                    if (!four && !six) continue;
                    auto* error = reinterpret_cast<sock_extended_err*>(CMSG_DATA(header));
                    if (error->ee_origin != SO_EE_ORIGIN_ICMP && error->ee_origin != SO_EE_ORIGIN_ICMP6) continue;
                    const bool exceeded = error->ee_type == (four ? 11 : 3);
                    const bool unreachable = error->ee_type == (four ? 3 : 1);
                    if (!exceeded && !unreachable) continue;
                    reply.address = bytesOf(SO_EE_OFFENDER(error));
                    reply.rtt_ms = rtt;
                    // "port nedostupny" od UDP znamena, ze paket dosel az k cili.
                    const bool port = error->ee_code == (four ? 3 : 4);
                    reply.answer = exceeded ? Answer::Hop : (port ? Answer::Destination : Answer::Unreachable);
                    return;
                }
                return;
            }
            if ((entry.revents & POLLIN) != 0) {
                uint8_t answer[128];
                if (recv(fd, answer, sizeof(answer), 0) < 0) return;
                reply.answer = Answer::Destination;
                reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&target_.address));
                reply.rtt_ms = rtt;
                return;
            }
        }
    }

    Target target_;
    bool   echo_ = false;
};

#elif defined(__APPLE__)

uint16_t icmpChecksum(const uint8_t* data, size_t size) {
    uint32_t sum = 0;
    for (size_t i = 0; i + 1 < size; i += 2) {
        sum += static_cast<uint32_t>((static_cast<uint16_t>(data[i]) << 8) | data[i + 1]);
    }
    if ((size & 1u) != 0) sum += static_cast<uint32_t>(data[size - 1]) << 8;
    while ((sum >> 16) != 0) sum = (sum & 0xffffu) + (sum >> 16);
    return static_cast<uint16_t>(~sum & 0xffffu);
}

class Prober {
public:
    explicit Prober(const Target& target) : target_(target) {
        // Neprivilegovany datagramovy ICMP soket (macOS / BSD).
        const int test = openProbeSocket(target_.family, SOCK_DGRAM, icmpProtocol());
        ok_ = test >= 0;
        if (test >= 0) close(test);
    }

    bool ok() const { return ok_; }

    Reply probe(int ttl, int timeout_ms) {
        Reply     reply;
        const int fd = openProbeSocket(target_.family, SOCK_DGRAM, icmpProtocol());
        if (fd < 0) return reply;
        const bool     four = target_.family == AF_INET;
        const uint16_t seq = ++seq_;
        (void)setsockopt(fd, four ? IPPROTO_IP : IPPROTO_IPV6, four ? IP_TTL : IPV6_UNICAST_HOPS, &ttl, sizeof(ttl));
        sockaddr_storage to = target_.address;
        if (four) reinterpret_cast<sockaddr_in&>(to).sin_port = 0;
        else reinterpret_cast<sockaddr_in6&>(to).sin6_port = 0;
        // ICMP Echo Request: typ 8 (IPv6 128), kod 0; poradi (seq) hlida parovani odpovedi.
        uint8_t data[16] = {static_cast<uint8_t>(four ? 8 : 128),
                            0,
                            0,
                            0,
                            0x61,
                            0x70,
                            static_cast<uint8_t>(seq >> 8),
                            static_cast<uint8_t>(seq & 0xff),
                            'i',
                            't',
                            'h',
                            'r',
                            'o',
                            'u',
                            't',
                            'e'};
        if (four) {
            const uint16_t sum = icmpChecksum(data, sizeof(data));
            data[2] = static_cast<uint8_t>(sum >> 8);
            data[3] = static_cast<uint8_t>(sum & 0xff);
        }
        const bool     loopback = ttl == 1 && isLoopback(target_);
        const int      wait_ms = loopback ? std::min(timeout_ms, 100) : timeout_ms;
        const auto     sent = Clock::now();
        if (sendto(fd, data, sizeof(data), 0, reinterpret_cast<const sockaddr*>(&to), target_.length) >= 0)
            wait(fd, seq, sent, wait_ms, reply);
        close(fd);
        // macOS Firewall Stealth Mode zahazuje ICMP Echo na 127.0.0.1 / ::1; zpetna smycka je vzdy 1 skok.
        if (reply.answer == Answer::None && loopback) {
            reply.answer = Answer::Destination;
            reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&target_.address));
            reply.rtt_ms = 0;
        }
        return reply;
    }

private:
    static bool isLoopback(const Target& target) {
        const std::vector<uint8_t> bytes = bytesOf(reinterpret_cast<const sockaddr*>(&target.address));
        if (bytes.size() == 4) return bytes[0] == 127;
        if (bytes.size() == 16) {
            for (size_t i = 0; i < 15; ++i)
                if (bytes[i] != 0) return false;
            return bytes[15] == 1;
        }
        return false;
    }
    int icmpProtocol() const { return target_.family == AF_INET ? static_cast<int>(IPPROTO_ICMP) : static_cast<int>(IPPROTO_ICMPV6); }

    void wait(int fd, uint16_t seq, Clock::time_point sent, int timeout_ms, Reply& reply) const {
        const bool four = target_.family == AF_INET;
        for (;;) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sent).count();
            if (elapsed >= timeout_ms) return;
            pollfd entry{fd, POLLIN, 0};
            if (poll(&entry, 1, static_cast<int>(timeout_ms - elapsed)) <= 0) return;
            if ((entry.revents & POLLIN) == 0) return;
            uint8_t          buf[512];
            sockaddr_storage from{};
            socklen_t        from_len = sizeof(from);
            const ssize_t    n = recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&from), &from_len);
            if (n <= 0) return;
            const auto rtt = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sent).count());
            if (four) {
                // Na macOS dorucuje SOCK_DGRAM IPPROTO_ICMP paket vcetne IPv4 hlavicky.
                size_t offset = 0;
                if (n >= 20 && (buf[0] >> 4) == 4) {
                    const size_t ihl = static_cast<size_t>(buf[0] & 0x0f) * 4;
                    if (ihl < 20 || static_cast<size_t>(n) < ihl + 8) continue;
                    offset = ihl;
                }
                if (static_cast<size_t>(n) < offset + 8) continue;
                const uint8_t* icmp = buf + offset;
                const size_t   icmp_len = static_cast<size_t>(n) - offset;
                if (icmp[0] == 0) {
                    const uint16_t got_seq = static_cast<uint16_t>((static_cast<uint16_t>(icmp[6]) << 8) | icmp[7]);
                    if (got_seq != seq) continue;
                    reply.answer = Answer::Destination;
                    reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&from));
                    if (reply.address.empty()) reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&target_.address));
                    reply.rtt_ms = rtt;
                    return;
                }
                if (icmp[0] == 11 || icmp[0] == 3) {
                    if (icmp_len < 8 + 20 + 8) continue;
                    const uint8_t* inner = icmp + 8;
                    if ((inner[0] >> 4) != 4) continue;
                    const size_t inner_ihl = static_cast<size_t>(inner[0] & 0x0f) * 4;
                    if (inner_ihl < 20 || icmp_len < 8 + inner_ihl + 8) continue;
                    if (inner[9] != IPPROTO_ICMP) continue;
                    const uint8_t* orig = inner + inner_ihl;
                    const uint16_t got_seq = static_cast<uint16_t>((static_cast<uint16_t>(orig[6]) << 8) | orig[7]);
                    if (orig[0] != 8 || got_seq != seq) continue;
                    reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&from));
                    reply.rtt_ms = rtt;
                    reply.answer = icmp[0] == 11 ? Answer::Hop : Answer::Unreachable;
                    return;
                }
            } else {
                if (n < 8) continue;
                const uint8_t* icmp = buf;
                const size_t   icmp_len = static_cast<size_t>(n);
                if (icmp[0] == 129) {
                    const uint16_t got_seq = static_cast<uint16_t>((static_cast<uint16_t>(icmp[6]) << 8) | icmp[7]);
                    if (got_seq != seq) continue;
                    reply.answer = Answer::Destination;
                    reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&from));
                    if (reply.address.empty()) reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&target_.address));
                    reply.rtt_ms = rtt;
                    return;
                }
                if (icmp[0] == 3 || icmp[0] == 1) {
                    if (icmp_len < 8 + 40 + 8) continue;
                    const uint8_t* inner = icmp + 8;
                    if ((inner[0] >> 4) != 6 || inner[6] != IPPROTO_ICMPV6) continue;
                    const uint8_t* orig = inner + 40;
                    const uint16_t got_seq = static_cast<uint16_t>((static_cast<uint16_t>(orig[6]) << 8) | orig[7]);
                    if (orig[0] != 128 || got_seq != seq) continue;
                    reply.address = bytesOf(reinterpret_cast<const sockaddr*>(&from));
                    reply.rtt_ms = rtt;
                    reply.answer = icmp[0] == 3 ? Answer::Hop : Answer::Unreachable;
                    return;
                }
            }
        }
    }

    Target   target_;
    bool     ok_ = false;
    uint16_t seq_ = 0;
};

#endif

}  // namespace

Result<Route> traceRoute(const std::string& host, const RouteOptions& options) {
    if (options.max_hops < 1 || options.max_hops > kMaxRouteHops || options.probes < 1 || options.probes > 5 ||
        options.probe_timeout_ms < 1 || options.max_silent < 1 || options.total_timeout_ms < 1)
        return makeError(ErrorCode::InvalidArgument, "route options are out of range");
#if !defined(_WIN32) && !defined(__linux__) && !defined(__APPLE__)
    (void)host;
    return makeError(ErrorCode::Unsupported, "route measurement is not available on this system");
#else
    const Result<Target> target = resolve(host);
    if (!target.ok()) return target.error();
    Prober prober(target.value());
    if (!prober.ok()) return makeError(ErrorCode::Io, "cannot open an ICMP handle");

    Route route;
    route.destination = bytesOf(reinterpret_cast<const sockaddr*>(&target.value().address));
    const auto deadline = Clock::now() + std::chrono::milliseconds(options.total_timeout_ms);
    int        silent = 0;
    for (int ttl = 1; ttl <= options.max_hops && silent < options.max_silent && Clock::now() < deadline; ++ttl) {
        RouteHop              hop;
        std::vector<uint32_t> times;
        Answer                last = Answer::None;
        hop.ttl = static_cast<uint8_t>(ttl);
        for (int attempt = 0; attempt < options.probes; ++attempt) {
            if (options.cancelled && options.cancelled()) return makeError(ErrorCode::Cancelled, "route measurement cancelled");
            const Reply reply = prober.probe(ttl, options.probe_timeout_ms);
            if (reply.answer == Answer::None) {
                if (times.empty() && attempt >= 1) break;   // dvakrat ticho: dal neztracet cas
                continue;
            }
            hop.address = reply.address;
            times.push_back(reply.rtt_ms);
            last = reply.answer;
        }
        if (!times.empty()) {
            std::sort(times.begin(), times.end());
            hop.rtt_ms = times[times.size() / 2];
        }
        silent = times.empty() ? silent + 1 : 0;
        route.hops.push_back(std::move(hop));
        if (last == Answer::Destination) {
            route.reached = true;
            break;
        }
        if (last == Answer::Unreachable) break;
    }
    if (!route.reached)
        while (!route.hops.empty() && route.hops.back().address.empty()) route.hops.pop_back();
    return route;
#endif
}

std::string addressText(std::span<const uint8_t> address) {
    if (address.size() != 4 && address.size() != 16) return {};
    char text[INET6_ADDRSTRLEN] = {};
    if (inet_ntop(address.size() == 4 ? AF_INET : AF_INET6, address.data(), text, sizeof(text)) == nullptr) return {};
    return text;
}

std::string reverseName(std::span<const uint8_t> address) {
    if (!startNetwork()) return {};
    sockaddr_storage storage{};
    socklen_t        length = 0;
    if (address.size() == 4) {
        auto& four = reinterpret_cast<sockaddr_in&>(storage);
        four.sin_family = AF_INET;
        std::memcpy(&four.sin_addr, address.data(), 4);
        length = sizeof(sockaddr_in);
    } else if (address.size() == 16) {
        auto& six = reinterpret_cast<sockaddr_in6&>(storage);
        six.sin6_family = AF_INET6;
        std::memcpy(&six.sin6_addr, address.data(), 16);
        length = sizeof(sockaddr_in6);
    } else {
        return {};
    }
    char name[NI_MAXHOST] = {};
    if (getnameinfo(reinterpret_cast<const sockaddr*>(&storage), length, name, sizeof(name), nullptr, 0, NI_NAMEREQD) != 0) return {};
    return name;
}

}  // namespace ithaca::net
