// @component net
// @purpose   Volba HTTP proxy pro cil host:port: nastaveni programu, promenne prostredi, nastaveni Windows (rucni, PAC, WPAD).
// @depends   core
// @thread    any
//
// Vysledek je seznam kroku v poradi, ve kterem se maji zkusit (proxy nebo napremo). Kazda proxy
// nese zdroj - podle nej se rozhoduje, smi-li dostat ucet Windows (viz docs/apssh/proxy.md).
// Zjisteni (PAC, WPAD) bezi ve vlastnim vlakne, da se prerusit a vysledek se pamatuje.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/net/socket.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::net {

enum class ProxySource : uint8_t { Setting, Environment, SystemManual, PacUrl, Wpad };

struct ProxyStep {
    bool        direct = false;
    std::string host;                                // bez zavorek
    uint16_t    port = 0;
    std::string user;                                // jen ProxySource::Setting
    ProxySource source = ProxySource::Setting;

    bool        operator==(const ProxyStep&) const = default;
    std::string text() const;                        // "host:port" nebo "direct"
};

// Jmeno nebo adresa jen ze znaku, ktere do jmena hostitele patri (zadne mezery ani ridici znaky).
bool isProxyHostValid(std::string_view host) noexcept;
bool isLoopbackHost(std::string_view host) noexcept;

// Nastaveni programu "http://[uzivatel@]host:port" (schema smi chybet). Chyba: InvalidArgument
// (heslo v adrese, jine schema, spatne jmeno nebo port).
Result<ProxyStep> parseProxySetting(std::string_view text);

// Seznam ze systemu nebo PAC: "host:port;https=b:8080" i "PROXY a:80; DIRECT; SOCKS c:1".
// Nepodporovane a vadne polozky se vynechaji (`unsupported` = bylo neco vynechano).
std::vector<ProxyStep> parseProxyList(std::string_view text, ProxySource source, bool* unsupported = nullptr);

// Patri cil mezi vyjimky? Polozky oddelene carkou, strednikem nebo mezerou: "*", "<local>",
// "host", ".domena", "*.domena", "host:port", "10.*".
bool proxyBypassed(std::string_view host, uint16_t port, std::string_view list) noexcept;

using EnvironmentLookup = std::function<std::string(const char*)>;
// HTTPS_PROXY / https_proxy a NO_PROXY. false = promenne o cili nerozhoduji.
bool environmentProxy(std::string_view host, uint16_t port, const EnvironmentLookup& environment, std::vector<ProxyStep>& steps);

// Kroky pro cil. `setting`: "auto" nebo prazdne, "none", nebo adresa proxy.
// Chyby: InvalidArgument (nastaveni), Timeout, Cancelled, NotFound (jen nepodporovane proxy).
Result<std::vector<ProxyStep>> proxySteps(const std::string& host, uint16_t port, const std::string& setting, int timeout_ms,
                                          Waker* cancel = nullptr);
// Zapomene zjistene proxy (po selhani spojeni, zmena site).
void forgetProxies();

}  // namespace ithaca::net
