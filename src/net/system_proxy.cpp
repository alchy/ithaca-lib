// @component net
// @purpose   Volba HTTP proxy: rozbor seznamu a vyjimek, promenne prostredi, WinHTTP, pamet vysledku.
// @depends   core
// @thread    any
#include <ithaca/net/system_proxy.h>

#include <ithaca/core/result.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <winhttp.h>
#endif

namespace ithaca::net {
namespace {

std::string lower(std::string_view text) {
    std::string result(text);
    for (char& c : result)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return result;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    return text;
}

std::vector<std::string_view> split(std::string_view text, std::string_view separators) {
    std::vector<std::string_view> parts;
    while (!text.empty()) {
        const size_t end = text.find_first_of(separators);
        const std::string_view part = trim(text.substr(0, end));
        if (!part.empty()) parts.push_back(part);
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    return parts;
}

// "host:port" nebo "[ipv6]:port"; bez portu `fallback`.
bool splitHostPort(std::string_view text, uint16_t fallback, std::string& host, uint16_t& port) {
    std::string_view name = text, number;
    if (!text.empty() && text.front() == '[') {
        const size_t close = text.find(']');
        if (close == std::string_view::npos) return false;
        name = text.substr(1, close - 1);
        if (close + 1 < text.size()) {
            if (text[close + 1] != ':') return false;
            number = text.substr(close + 2);
        }
    } else if (const size_t colon = text.rfind(':'); colon != std::string_view::npos && text.find(':') == colon) {
        name = text.substr(0, colon);
        number = text.substr(colon + 1);
    }
    uint32_t value = fallback;
    if (!number.empty()) {
        value = 0;
        for (const char c : number) {
            if (c < '0' || c > '9' || value > 65535) return false;
            value = value * 10 + static_cast<uint32_t>(c - '0');
        }
    }
    if (value == 0 || value > 65535 || !isProxyHostValid(name)) return false;
    host = std::string(name);
    port = static_cast<uint16_t>(value);
    return true;
}

}  // namespace

std::string ProxyStep::text() const {
    if (direct) return "direct";
    const bool six = host.find(':') != std::string::npos;
    return (six ? "[" + host + "]" : host) + ":" + std::to_string(port);
}

bool isProxyHostValid(std::string_view host) noexcept {
    return !host.empty() && host.size() <= 253 && std::all_of(host.begin(), host.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == ':';
    });
}

bool isLoopbackHost(std::string_view host) noexcept {
    return lower(host) == "localhost" || host == "::1" || host.substr(0, 4) == "127.";
}

Result<ProxyStep> parseProxySetting(std::string_view text) {
    const auto bad = [] { return makeError(ErrorCode::InvalidArgument, "the proxy must be http://[user@]host:port without a password"); };
    text = trim(text);
    if (const size_t scheme = text.find("://"); scheme != std::string_view::npos) {
        if (lower(text.substr(0, scheme)) != "http") return bad();
        text.remove_prefix(scheme + 3);
    }
    while (!text.empty() && text.back() == '/') text.remove_suffix(1);
    ProxyStep step;
    if (const size_t at = text.rfind('@'); at != std::string_view::npos) {
        const std::string_view user = text.substr(0, at);
        // Dvojtecka = heslo v nastaveni; ridici znaky by se dostaly do hlavicky.
        if (user.empty() || std::any_of(user.begin(), user.end(), [](char c) { return c == ':' || static_cast<unsigned char>(c) < 0x20; }))
            return bad();
        step.user = std::string(user);
        text.remove_prefix(at + 1);
    }
    if (!splitHostPort(text, 8080, step.host, step.port)) return bad();
    return step;
}

std::vector<ProxyStep> parseProxyList(std::string_view text, ProxySource source, bool* unsupported) {
    std::vector<ProxyStep> steps;
    const auto skip = [&] {
        if (unsupported != nullptr) *unsupported = true;
    };
    // Polozky oddeluje strednik i mezery (WinHTTP, rucni nastaveni i PAC); slovo PAC ("PROXY",
    // "SOCKS", ...) patri k adrese za nim.
    std::string kind;
    for (std::string_view part : split(text, "; \t\r\n")) {
        ProxyStep step;
        step.source = source;
        const std::string word = lower(part);
        if (word == "direct") {
            step.direct = true;
            steps.push_back(step);
            kind.clear();
            continue;
        }
        if (word == "proxy" || word == "socks" || word == "socks4" || word == "socks5" || word == "https" || word == "http") {
            kind = word;
            continue;
        }
        const std::string before = std::exchange(kind, std::string());
        if (!before.empty() && before != "proxy") {
            skip();
            continue;
        }
        // Rucni nastaveni: "https=host:port" plati pro nas, "http=", "ftp=", "socks=" ne.
        if (const size_t equals = part.find('='); equals != std::string_view::npos) {
            const std::string protocol = lower(trim(part.substr(0, equals)));
            // Proxy pro HTTP a FTP se spojeni s relay netyka; SOCKS by se tykala a neumime ji.
            if (protocol != "https") {
                if (protocol != "http" && protocol != "ftp") skip();
                continue;
            }
            part = trim(part.substr(equals + 1));
        }
        if (const size_t scheme = part.find("://"); scheme != std::string_view::npos) {
            if (lower(part.substr(0, scheme)) != "http") {
                skip();
                continue;
            }
            part.remove_prefix(scheme + 3);
        }
        while (!part.empty() && part.back() == '/') part.remove_suffix(1);
        if (const size_t at = part.rfind('@'); at != std::string_view::npos) part.remove_prefix(at + 1);   // udaje se nepouziji
        if (!splitHostPort(part, 80, step.host, step.port)) {
            skip();
            continue;
        }
        steps.push_back(step);
    }
    return steps;
}

namespace {

bool wildcard(std::string_view pattern, std::string_view text) noexcept {
    size_t p = 0, t = 0, star = std::string_view::npos, resume = 0;
    while (t < text.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            resume = t;
        } else if (p < pattern.size() && pattern[p] == text[t]) {
            ++p;
            ++t;
        } else if (star != std::string_view::npos) {
            p = star + 1;
            t = ++resume;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

}  // namespace

bool proxyBypassed(std::string_view host, uint16_t port, std::string_view list) noexcept {
    const std::string name = lower(host);
    for (const std::string_view raw : split(list, ",; \t")) {
        std::string item = lower(raw);
        if (const size_t scheme = item.find("://"); scheme != std::string::npos) item.erase(0, scheme + 3);
        while (!item.empty() && item.back() == '/') item.pop_back();
        if (item == "*") return true;
        if (item == "<local>") {
            if (name.find('.') == std::string::npos && name.find(':') == std::string::npos) return true;
            continue;
        }
        if (const size_t colon = item.rfind(':'); colon != std::string::npos && item.find(':') == colon) {
            if (item.substr(colon + 1) != std::to_string(port)) continue;
            item.resize(colon);
        }
        // "*.domena" plati i pro domenu samu; jina hvezdicka kdekoli je obecny zastupny znak.
        if (item.rfind("*.", 0) == 0 && item.find('*', 1) == std::string::npos) item.erase(0, 1);
        if (item.find('*') != std::string::npos) {
            if (wildcard(item, name)) return true;
            continue;
        }
        if (item.empty()) continue;
        if (item.front() == '.') {
            if (name.size() > item.size() && name.compare(name.size() - item.size(), item.size(), item) == 0) return true;
            if (name == item.substr(1)) return true;
        } else if (name == item ||
                   (name.size() > item.size() && name.compare(name.size() - item.size() - 1, item.size() + 1, "." + item) == 0)) {
            return true;
        }
    }
    return false;
}

bool environmentProxy(std::string_view host, uint16_t port, const EnvironmentLookup& environment, std::vector<ProxyStep>& steps) {
    std::string value = environment("https_proxy");
    if (value.empty()) value = environment("HTTPS_PROXY");
    if (value.empty()) return false;
    std::string none = environment("no_proxy");
    if (none.empty()) none = environment("NO_PROXY");
    if (proxyBypassed(host, port, none)) {
        steps = {ProxyStep{true, {}, 0, {}, ProxySource::Environment}};
        return true;
    }
    // Jmeno a heslo se nepouziji; pryc jeste pred rozborem seznamu (heslo smi obsahovat '=' i ';').
    if (const size_t at = value.rfind('@'); at != std::string::npos) {
        const size_t scheme = value.find("://");
        const size_t start = scheme != std::string::npos && scheme < at ? scheme + 3 : 0;
        value.erase(start, at + 1 - start);
    }
    steps = parseProxyList(value, ProxySource::Environment);
    return true;
}

namespace {

struct Found {
    std::vector<ProxyStep> steps;
    bool                   unsupported = false;   // system neco urcil, ale nic z toho neumime
};

#if defined(_WIN32)

std::string narrow(const wchar_t* text) {
    if (text == nullptr) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::string result(length > 0 ? static_cast<size_t>(length - 1) : 0, '\0');
    if (length > 1) WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), length, nullptr, nullptr);
    return result;
}

std::wstring widen(const std::string& text) {
    return std::wstring(text.begin(), text.end());   // jen overene jmeno hostitele a cislice (ASCII)
}

void freeGlobal(wchar_t* text) {
    if (text != nullptr) GlobalFree(text);
}

// Skript PAC (zadany adresou nebo nalezeny WPAD). false = zdroj nic neurcil.
bool fromScript(HINTERNET session, const std::wstring& url, const wchar_t* pac_url, ProxySource source, Found& found) {
    WINHTTP_AUTOPROXY_OPTIONS options{};
    if (pac_url != nullptr) {
        options.dwFlags = WINHTTP_AUTOPROXY_CONFIG_URL;
        options.lpszAutoConfigUrl = pac_url;
    } else {
        options.dwFlags = WINHTTP_AUTOPROXY_AUTO_DETECT;
        options.dwAutoDetectFlags = WINHTTP_AUTO_DETECT_TYPE_DHCP | WINHTTP_AUTO_DETECT_TYPE_DNS_A;
    }
    // Nikdy: cizi (podvrzeny) server se skriptem by tim dostal overeni uctem Windows.
    options.fAutoLogonIfChallenged = FALSE;
    WINHTTP_PROXY_INFO info{};
    if (!WinHttpGetProxyForUrl(session, url.c_str(), &options, &info)) return false;
    if (info.dwAccessType == WINHTTP_ACCESS_TYPE_NAMED_PROXY && info.lpszProxy != nullptr) {
        bool unsupported = false;
        found.steps = parseProxyList(narrow(info.lpszProxy), source, &unsupported);
        found.unsupported = found.steps.empty() && unsupported;
    } else {
        found.steps = {ProxyStep{true, {}, 0, {}, source}};
    }
    freeGlobal(info.lpszProxy);
    freeGlobal(info.lpszProxyBypass);
    return true;
}

Found fromSystem(const std::string& host, uint16_t port) {
    Found found;
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG config{};
    const bool have = WinHttpGetIEProxyConfigForCurrentUser(&config) != FALSE;
    const std::wstring url = L"https://" + widen(host.find(':') != std::string::npos ? "[" + host + "]" : host) + L":" + std::to_wstring(port) + L"/";
    HINTERNET session = WinHttpOpen(L"apssh", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    bool decided = false;
    if (session != nullptr) {
        WinHttpSetTimeouts(session, 3000, 3000, 3000, 3000);
        if (have && config.lpszAutoConfigUrl != nullptr) decided = fromScript(session, url, config.lpszAutoConfigUrl, ProxySource::PacUrl, found);
        if (!decided && have && config.fAutoDetect) decided = fromScript(session, url, nullptr, ProxySource::Wpad, found);
        WinHttpCloseHandle(session);
    }
    if (!decided && have && config.lpszProxy != nullptr) {
        if (proxyBypassed(host, port, narrow(config.lpszProxyBypass))) {
            found.steps = {ProxyStep{true, {}, 0, {}, ProxySource::SystemManual}};
        } else {
            bool unsupported = false;
            found.steps = parseProxyList(narrow(config.lpszProxy), ProxySource::SystemManual, &unsupported);
            found.unsupported = found.steps.empty() && unsupported;
        }
    }
    if (have) {
        freeGlobal(config.lpszAutoConfigUrl);
        freeGlobal(config.lpszProxy);
        freeGlobal(config.lpszProxyBypass);
    }
    return found;
}

#else

Found fromSystem(const std::string&, uint16_t) { return {}; }

#endif

struct Lookup {
    std::mutex mutex;
    bool       done = false;
    Found      found;
    Waker*     finished = nullptr;   // budik cekajiciho; nulovan, kdyz prestane cekat
};

// Schvalne bez destruktoru: vlakno zjistovani muze dobihat i pri konci procesu.
struct Cache {
    std::mutex                                    mutex;
    std::map<std::string, std::vector<ProxyStep>> entries;
};
Cache& cache() {
    static Cache* const instance = new Cache();
    return *instance;
}

#if defined(_WIN32)
// Sdilena knihovna se nesmi vyjmout z pameti pod bezicim vlaknem.
void pinModule() {
    static const bool pinned = [] {
        HMODULE module = nullptr;
        return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                  reinterpret_cast<LPCWSTR>(&cache), &module) != 0;
    }();
    (void)pinned;
}
#else
void pinModule() {}
#endif

}  // namespace

Result<std::vector<ProxyStep>> proxySteps(const std::string& host, uint16_t port, const std::string& setting, int timeout_ms,
                                          Waker* cancel) {
    const std::vector<ProxyStep> direct = {ProxyStep{true, {}, 0, {}, ProxySource::Setting}};
    const std::string keyword = lower(setting);
    if (keyword == "none" || keyword == "off") return direct;
    if (!keyword.empty() && keyword != "auto") {
        const Result<ProxyStep> step = parseProxySetting(setting);
        if (!step.ok()) return step.error();
        return std::vector<ProxyStep>{step.value()};
    }
    if (isLoopbackHost(host)) return direct;   // automaticka volba nikdy neposila smycku pres proxy
    std::vector<ProxyStep> steps;
    const EnvironmentLookup environment = [](const char* name) {
        const char* value = std::getenv(name);
        return std::string(value != nullptr ? value : "");
    };
    if (environmentProxy(host, port, environment, steps)) {
        if (steps.empty()) return makeError(ErrorCode::NotFound, "HTTPS_PROXY names no supported proxy");
        return steps;
    }
    if (!isProxyHostValid(host)) return direct;
    const std::string key = host + ":" + std::to_string(port);
    {
        const std::lock_guard<std::mutex> lock(cache().mutex);
        if (const auto known = cache().entries.find(key); known != cache().entries.end()) return known->second;
    }
    // PAC a WPAD mohou trvat vteriny a nejdou prerusit: bezi stranou, cekame nejvys `timeout_ms`.
    Result<std::unique_ptr<Waker>> finished = Waker::create();
    if (!finished.ok()) return finished.error();
    const auto lookup = std::make_shared<Lookup>();
    lookup->finished = finished.value().get();
    pinModule();
    std::thread([lookup, host, port, key] {
        Found found = fromSystem(host, port);
        if (found.steps.empty() && !found.unsupported) found.steps = {ProxyStep{true, {}, 0, {}, ProxySource::SystemManual}};
        if (!found.unsupported) {
            const std::lock_guard<std::mutex> lock(cache().mutex);
            cache().entries[key] = found.steps;
        }
        const std::lock_guard<std::mutex> lock(lookup->mutex);
        lookup->found = std::move(found);
        lookup->done = true;
        if (lookup->finished != nullptr) lookup->finished->wake();
    }).detach();

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    Status     status = okStatus();
    for (;;) {
        {
            const std::lock_guard<std::mutex> lock(lookup->mutex);
            if (lookup->done) break;
        }
        if (cancel != nullptr && cancel->wait(0)) {
            cancel->wake();   // vratit: cekani volajiciho ho ma videt taky
            status = makeError(ErrorCode::Cancelled, "cancelled");
            break;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            status = makeError(ErrorCode::Timeout, "finding the system proxy takes too long");
            break;
        }
        (void)finished.value()->wait(50);
    }
    const std::lock_guard<std::mutex> lock(lookup->mutex);
    lookup->finished = nullptr;
    if (!status.ok()) return Error{status.code, status.message};
    if (lookup->found.steps.empty()) return makeError(ErrorCode::NotFound, "the system proxy is of an unsupported kind");
    return lookup->found.steps;
}

void forgetProxies() {
    const std::lock_guard<std::mutex> lock(cache().mutex);
    cache().entries.clear();
}

}  // namespace ithaca::net
