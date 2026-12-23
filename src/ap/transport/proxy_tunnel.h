// @component ap_transport
// @purpose   Tunel pres HTTP proxy: CONNECT a overeni po 407 (Basic, Negotiate, NTLM).
// @depends   core, net, crypto
// @thread    any
//
// Vnitrni hlavicka transportu. Vysledkem je soket, ktery uz vede k cili; TLS zacina volajici.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/net/socket.h>
#include <ithaca/net/system_proxy.h>

#include <chrono>
#include <string>

namespace ithaca::ap::transport {

// Agregat; jen destruktor: kopie hesla se pri zaniku vynuluje (cely buffer, jako TransportOptions).
struct TunnelTarget {
    ~TunnelTarget() {
        password.resize(password.capacity());
        crypto::secureZero(password.data(), password.size());
    }

    std::string host;
    uint16_t    port = 443;
    std::string user_agent;
    std::string password;   // jen pro Basic (uzivatel je v kroku proxy)
};

// `connected` se nastavi, jakmile se podarilo TCP k proxy (false = smi se zkusit dalsi proxy).
// Chyby: NotFound, Timeout, Cancelled, Io (spojeni), Format (odpoved), VerificationFailed (overeni nebo odmitnuti).
Result<net::TcpSocket> openProxyTunnel(const net::ProxyStep& proxy, const TunnelTarget& target,
                                       std::chrono::steady_clock::time_point deadline, int connect_timeout_ms, net::Waker* cancel,
                                       bool& connected);

}  // namespace ithaca::ap::transport
