// @component apssh_transport
// @purpose   Jedno ověření u proxy uctem prihlaseneho uzivatele (Negotiate, NTLM) po kolech.
// @depends   core
// @thread    any
//
// Vnitrni hlavicka transportu. Na Windows SSPI; jinde neni k dispozici (vraci nullptr).
#pragma once

#include <ithaca/core/result.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ithaca::apssh::transport {

class ProxyAuth {
public:
    virtual ~ProxyAuth() = default;
    // `challenge` = token od proxy (prazdny v prvnim kole). Vraci token pro Proxy-Authorization.
    virtual Result<std::vector<uint8_t>> next(std::span<const uint8_t> challenge) = 0;
};

// `scheme`: "Negotiate" nebo "NTLM". nullptr = system to neumi nebo ucet nema udaje.
std::unique_ptr<ProxyAuth> createSystemProxyAuth(const std::string& scheme, const std::string& proxy_host);

}  // namespace ithaca::apssh::transport
