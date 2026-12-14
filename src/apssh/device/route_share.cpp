// @component apssh_device
// @purpose   Mereni a vymena cest: kodek zpravy `route`, vlakno casovace a obsluha prichozich relaci.
// @depends   core, net, apssh_codec, apssh_transport
// @thread    any
#include <ithaca/apssh/device/route_share.h>

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/core/result.h>
#include <ithaca/net/route.h>

#include <atomic>
#include <chrono>
#include <list>
#include <map>
#include <mutex>
#include <thread>

namespace ithaca::apssh::device {
namespace {

using Clock = std::chrono::steady_clock;

constexpr int      kOpenMs = 10000;      // otevreni relace a prijeti zpravy
constexpr uint64_t kMaxRttMs = 60000;

Error badMessage() { return makeError(ErrorCode::Format, "invalid route message"); }

uint64_t unixNow() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

// Jedna zprava z relace: delka a obsah. Chyba: Format / Timeout.
Result<RouteReport> readReport(Session& session, const std::atomic<bool>& stopping) {
    std::vector<uint8_t> data;
    const auto           deadline = Clock::now() + std::chrono::milliseconds(kOpenMs);
    while (Clock::now() < deadline && !stopping.load()) {
        if (data.size() >= 2) {
            const size_t length = (static_cast<size_t>(data[0]) << 8) | data[1];
            if (length == 0 || length > kRouteMessageMax || data.size() > length + 2) return badMessage();
            if (data.size() == length + 2) return decodeRouteReport(std::span<const uint8_t>(data).subspan(2));
        }
        const Session::Received received = session.receive(200);
        data.insert(data.end(), received.data.begin(), received.data.end());
        if (received.closed && received.data.empty()) return badMessage();
    }
    return makeError(ErrorCode::Timeout, "no route message");
}

Status sendReport(Session& session, const RouteReport& report) {
    const std::vector<uint8_t> body = encodeRouteReport(report);
    std::vector<uint8_t>       frame = {static_cast<uint8_t>(body.size() >> 8), static_cast<uint8_t>(body.size() & 0xff)};
    frame.insert(frame.end(), body.begin(), body.end());
    return session.send(frame);
}

}  // namespace

std::vector<uint8_t> encodeRouteReport(const RouteReport& report) {
    codec::CborValue hops = codec::CborValue::array();
    for (const net::RouteHop& hop : report.hops) {
        codec::CborValue item = codec::CborValue::map();
        item.set("ttl", codec::CborValue::unsignedInteger(hop.ttl));
        if (!hop.address.empty()) {
            item.set("address", codec::CborValue::bytes(hop.address));
            item.set("rtt_ms", codec::CborValue::unsignedInteger(hop.rtt_ms));
        }
        hops.append(std::move(item));
    }
    codec::CborValue message = codec::CborValue::map();
    message.set("type", codec::CborValue::text("route"));
    message.set("measured_at", codec::CborValue::unsignedInteger(report.measured_at));
    message.set("reached", codec::CborValue::boolean(report.reached));
    message.set("hops", std::move(hops));
    return codec::encodeCbor(message);
}

Result<RouteReport> decodeRouteReport(std::span<const uint8_t> data) {
    if (data.size() > kRouteMessageMax) return badMessage();
    const Result<codec::CborValue> parsed = codec::decodeCbor(data);
    if (!parsed.ok()) return badMessage();
    const codec::CborValue& message = parsed.value();
    if (!message.hasExactKeys({"type", "measured_at", "reached", "hops"})) return badMessage();
    const codec::CborValue& type = *message.find("type");
    const codec::CborValue& measured = *message.find("measured_at");
    const codec::CborValue& reached = *message.find("reached");
    const codec::CborValue& hops = *message.find("hops");
    if (!type.isText() || type.asText() != "route" || !measured.isUnsigned() || !reached.isBoolean() || !hops.isArray() ||
        hops.size() > static_cast<size_t>(net::kMaxRouteHops))
        return badMessage();
    RouteReport report;
    report.measured_at = measured.asUnsigned();
    report.reached = reached.asBoolean();
    uint64_t previous = 0;
    for (size_t i = 0; i < hops.size(); ++i) {
        const codec::CborValue& item = hops.at(i);
        const bool silent = item.hasExactKeys({"ttl"});
        if (!silent && !item.hasExactKeys({"ttl", "address", "rtt_ms"})) return badMessage();
        const codec::CborValue& ttl = *item.find("ttl");
        if (!ttl.isUnsigned() || ttl.asUnsigned() <= previous || ttl.asUnsigned() > static_cast<uint64_t>(net::kMaxRouteHops))
            return badMessage();
        net::RouteHop hop;
        previous = ttl.asUnsigned();
        hop.ttl = static_cast<uint8_t>(previous);
        if (!silent) {
            const codec::CborValue& address = *item.find("address");
            const codec::CborValue& rtt = *item.find("rtt_ms");
            if (!(address.isBytesOfSize(4) || address.isBytesOfSize(16)) || !rtt.isUnsigned() || rtt.asUnsigned() > kMaxRttMs)
                return badMessage();
            hop.address = address.asBytes();
            hop.rtt_ms = static_cast<uint32_t>(rtt.asUnsigned());
        }
        report.hops.push_back(std::move(hop));
    }
    return report;
}

// ---- RouteShare ----------------------------------------------------------------------------------------

struct RouteShare::Impl {
    struct Worker {
        std::thread       thread;
        std::atomic<bool> done{false};
    };

    Device&           device;
    Options           options;
    std::atomic<bool> stopping{false};
    std::thread       timer;

    mutable std::mutex                             mutex;   // vse pod nim
    RouteReport                                    own;
    std::map<control::DeviceId, RouteReport>       peers;
    std::map<std::vector<uint8_t>, std::string>    names;
    std::list<std::unique_ptr<Worker>>             workers;

    Impl(Device& target, Options chosen) : device(target), options(std::move(chosen)) {}

    void changed() {
        if (options.on_change && !stopping.load()) options.on_change();
    }

    RouteReport current() const {
        const std::lock_guard<std::mutex> lock(mutex);
        return own;
    }

    void keep(const control::DeviceId& peer, RouteReport report) {
        if (report.measured_at == 0) return;   // protejsek jeste nema zmereno: nechat, co mame
        {
            const std::lock_guard<std::mutex> lock(mutex);
            peers[peer] = std::move(report);
        }
        changed();
    }

    bool measure(const std::string& relay) {
        const Result<transport::RelayAddress> address = transport::RelayAddress::parse(relay);
        if (!address.ok()) return false;
        net::RouteOptions route_options;
        route_options.cancelled = [this] { return stopping.load(); };
        Result<net::Route> route = net::traceRoute(address.value().host, route_options);
        if (!route.ok()) return false;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            own.measured_at = unixNow();
            own.reached = route.value().reached;
            own.hops = std::move(route.value().hops);
        }
        changed();
        return true;
    }

    void exchange(const control::DeviceId& peer) {
        Result<std::unique_ptr<Session>> opened = device.connectTo(peer, kRouteApplication, kOpenMs);
        if (!opened.ok()) return;
        const std::unique_ptr<Session> session = opened.take();
        bool ok = session->waitOpen(kOpenMs).ok() && sendReport(*session, current()).ok();
        if (ok) {
            Result<RouteReport> theirs = readReport(*session, stopping);
            ok = theirs.ok();
            if (ok) keep(peer, theirs.take());
        }
        session->close();
    }

    void answer(Session& session) {
        if (session.waitOpen(kOpenMs).ok()) {
            Result<RouteReport> theirs = readReport(session, stopping);
            if (theirs.ok() && sendReport(session, current()).ok()) {
                keep(session.peerDeviceId(), theirs.take());
                // Zavira volajici, az zpravu precte.
                const auto deadline = Clock::now() + std::chrono::milliseconds(kOpenMs);
                while (Clock::now() < deadline && !stopping.load() && !session.receive(200).closed) {}
            }
        }
        session.close();
    }

    void resolveNames() {
        std::vector<std::vector<uint8_t>> unknown;
        {
            const std::lock_guard<std::mutex> lock(mutex);
            const auto look = [&](const RouteReport& report) {
                for (const net::RouteHop& hop : report.hops)
                    if (!hop.address.empty() && names.count(hop.address) == 0) unknown.push_back(hop.address);
            };
            look(own);
            for (const auto& entry : peers) look(entry.second);
        }
        for (const std::vector<uint8_t>& address : unknown) {
            if (stopping.load()) return;
            std::string found = net::reverseName(address);
            {
                const std::lock_guard<std::mutex> lock(mutex);
                names.emplace(address, std::move(found));
            }
            changed();
        }
    }

    void run() {
        Clock::time_point                              next_measure{};
        std::map<control::DeviceId, Clock::time_point> next_exchange;
        while (!stopping.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            const DeviceStatus status = device.status();
            if (!status.connected) continue;
            if (Clock::now() >= next_measure) {
                const bool ok = measure(status.settings.relay);
                next_measure = Clock::now() + std::chrono::milliseconds(ok ? options.interval_ms : options.retry_ms);
                if (ok) next_exchange.clear();   // cerstvou cestu poslat hned
            }
            for (const DeviceRecord& record : device.devices()) {
                if (stopping.load()) break;
                if (record.this_device || !record.online || record.device_class != control::DeviceClass::Computer) continue;
                if (Clock::now() < next_exchange[record.device_id]) continue;
                exchange(record.device_id);   // po nezdaru az pri dalsim kole
                next_exchange[record.device_id] = Clock::now() + std::chrono::milliseconds(options.interval_ms);
            }
            resolveNames();
        }
    }
};

RouteShare::RouteShare(Device& device, Options options) : impl_(std::make_unique<Impl>(device, std::move(options))) {}

RouteShare::~RouteShare() { stop(); }

void RouteShare::start() {
    if (impl_->timer.joinable()) return;
    impl_->stopping.store(false);
    impl_->timer = std::thread([impl = impl_.get()] { impl->run(); });
}

void RouteShare::stop() {
    impl_->stopping.store(true);
    if (impl_->timer.joinable()) impl_->timer.join();
    std::list<std::unique_ptr<Impl::Worker>> workers;
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        workers.swap(impl_->workers);
    }
    for (const std::unique_ptr<Impl::Worker>& worker : workers) {
        if (worker->thread.joinable()) worker->thread.join();
    }
}

void RouteShare::serve(const control::Id16& session_id) {
    Result<std::unique_ptr<Session>> accepted = impl_->device.acceptIncoming(session_id);
    if (!accepted.ok()) return;
    std::shared_ptr<Session>                 session(accepted.take().release());
    std::list<std::unique_ptr<Impl::Worker>> finished;
    {
        const std::lock_guard<std::mutex> lock(impl_->mutex);
        for (auto it = impl_->workers.begin(); it != impl_->workers.end();) {
            if ((*it)->done.load()) {
                finished.push_back(std::move(*it));
                it = impl_->workers.erase(it);
            } else {
                ++it;
            }
        }
        auto          worker = std::make_unique<Impl::Worker>();
        Impl::Worker* raw = worker.get();
        raw->thread = std::thread([impl = impl_.get(), raw, session] {
            impl->answer(*session);
            raw->done.store(true);
        });
        impl_->workers.push_back(std::move(worker));
    }
    for (const std::unique_ptr<Impl::Worker>& worker : finished) {
        if (worker->thread.joinable()) worker->thread.join();
    }
}

std::vector<RouteShare::Known> RouteShare::routes() const {
    std::vector<Known> result;
    const std::vector<DeviceRecord> devices = impl_->device.devices();
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    for (const DeviceRecord& record : devices) {
        if (record.this_device) {
            if (impl_->own.measured_at != 0) result.push_back({record.device_id, impl_->own});
            continue;
        }
        const auto found = impl_->peers.find(record.device_id);
        if (found != impl_->peers.end()) result.push_back({record.device_id, found->second});
    }
    return result;
}

std::string RouteShare::name(std::span<const uint8_t> address) const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    const auto found = impl_->names.find(std::vector<uint8_t>(address.begin(), address.end()));
    return found == impl_->names.end() ? std::string() : found->second;
}

}  // namespace ithaca::apssh::device
