// @component apssh_device
// @purpose   Cesty zarizeni k relay: pravidelne mereni vlastni cesty a jeji symetricka vymena s ostatnimi pocitaci uctu (aplikace `route`).
// @depends   net
// @thread    any
//
// Kazdy bezici apssh (gui i listen) po `interval_ms` zmeri svou cestu k relay a s kazdym online
// pocitacem uctu otevre relaci aplikace `route`. Obe strany poslou STEJNOU zpravu (svou posledni
// cestu), prijmou jednu, zkontroluji ji, ulozi a relaci zavrou. Zadny dotaz neexistuje: prichozi
// zprava nic nespousti, jen se ulozi. Obsah chrani apssh obal (jen overena zarizeni uctu); relay
// vidi jen sifru. Hodnoty od protejsku jsou jeho tvrzeni - jen k zobrazeni.
//
// Ramec v relaci: delka (2 B, big-endian) || deterministicke CBOR
//   {"type": "route", "measured_at": uint, "reached": bool,
//    "hops": [ {"ttl": 1..64, ? "address": bytes 4 / 16, ? "rtt_ms": uint} ]}
#pragma once

#include <ithaca/apssh/device/device.h>
#include <ithaca/net/route.h>

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ithaca::apssh::device {

inline constexpr const char* kRouteApplication = "route";
inline constexpr size_t      kRouteMessageMax = 4096;

struct RouteReport {
    uint64_t                   measured_at = 0;   // unix s; 0 = jeste nezmereno
    bool                       reached = false;   // posledni skok je sam relay
    std::vector<net::RouteHop> hops;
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
        RouteReport       report;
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

}  // namespace ithaca::apssh::device
