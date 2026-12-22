// @component ap_device
// @purpose   Cesty zarizeni (k relay i prima cesta P2P): pravidelne mereni vlastni cesty, vymena s ostatnimi pocitaci uctu (aplikace `route`) a sjednoceny stav prime cesty.
// @depends   net
// @thread    any
//
// Kazdy bezici ap (gui i listen) po `interval_ms` zmeri svou cestu k relay a s kazdym online
// pocitacem uctu otevre relaci aplikace `route` (nezdarena vymena se zkusi znovu za 1 s, 2 s, 4 s ...
// nejvys po `interval_ms`). Obe strany poslou STEJNOU zpravu (svou posledni
// cestu), prijmou jednu, zkontroluji ji, ulozi a relaci zavrou. Zadny dotaz neexistuje: prichozi
// zprava nic nespousti, jen se ulozi. Obsah chrani ap obal (jen overena zarizeni uctu); relay
// vidi jen sifru. Hodnoty od protejsku jsou jeho tvrzeni - jen k zobrazeni.
//
// Ramec v relaci: delka (2 B, big-endian) || deterministicke CBOR
//   {"type": "route", "measured_at": uint, "reached": bool,
//    "hops": [ {"ttl": 1..64, ? "address": bytes 4 / 16, ? "rtt_ms": uint} ]}
#pragma once

#include <ithaca/ap/device/device.h>
#include <ithaca/net/route.h>

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ithaca::ap::device {

inline constexpr const char* kRouteApplication = "route";
inline constexpr size_t      kRouteMessageMax = 4096;

struct RouteReport {
    uint64_t                   measured_at = 0;   // unix s; 0 = jeste nezmereno
    bool                       reached = false;   // posledni skok je sam relay
    std::vector<net::RouteHop> hops;
};

// Prima cesta (P2P) mezi timto zarizenim a jinym pocitacem uctu (stav z Device + volitelne traceRoute).
struct DirectRoute {
    std::string                path = "none";     // "direct" | "relay" | "none"
    std::string                endpoint;          // "<adresa>:<port>" kdyz je prima adresa znama
    std::string                reason;            // kdyz path = "relay": kod duvodu (viz Session::pathReason)
    std::string                detail;            // kratka anglicka veta k duvodu
    bool                       active = false;    // prave bezi otevrena relace s timto zarizenim
    uint64_t                   updated_at = 0;    // unix s posledniho rozhodnuti o prime ceste
    uint64_t                   measured_at = 0;   // unix s posledniho traceRoute k prime adrese (0 = nezmereno)
    bool                       reached = false;   // posledni skok je primo adresa protejsku
    std::vector<net::RouteHop> hops;              // skoky k prime adrese (pokud zmereno)
};

std::vector<uint8_t> encodeRouteReport(const RouteReport& report);
// Prisna kontrola (jen tento tvar, nejvys 64 skoku, ttl vzestupne, adresa 4 / 16 B, odezva do 60 s).
// Chyba: Format.
Result<RouteReport>  decodeRouteReport(std::span<const uint8_t> data);

class RouteShare {
public:
    struct Options {
        int                   interval_ms = 300000;   // mereni a vymena
        int                   retry_ms = 60000;       // po nezdarenem mereni
        std::function<void()> on_change;              // neco noveho k zobrazeni (z vlakna sluzby)
    };
    struct Known {
        control::DeviceId device_id{};
        RouteReport       report;     // cesta k relay
        DirectRoute       direct;     // prima cesta (P2P) mezi timto zarizenim a `device_id`
    };

    // `device` musi objekt prezit. Nic nespousti.
    RouteShare(Device& device, Options options);
    ~RouteShare();   // stop()
    RouteShare(const RouteShare&) = delete;
    RouteShare& operator=(const RouteShare&) = delete;

    void start();
    void stop();     // ukonci mereni i relace a pocka na vlakna

    // Prichozi relace aplikace `route` (z udalosti IncomingSession): prijme ji a obslouzi ve vlakne.
    // S `handler` obslouzi ve vlakne relaci jine aplikace (napr. `punch`); relaci zavre handler.
    void serve(const control::Id16& session_id, std::function<void(Session&, const std::function<bool()>& stopping)> handler = {});

    std::vector<Known> routes() const;                               // vcetne tohoto zarizeni
    std::string        name(std::span<const uint8_t> address) const; // jmeno z DNS, pokud uz je zjisteno

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::ap::device
