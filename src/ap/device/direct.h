// @component ap_device
// @purpose   Dojednani prime cesty pro jednu relaci a volba mezi ni a nohou relay (docs/ap/direct.md).
// @depends   core, ap_connection, ap_transport
// @thread    any
//
// Volajici (dial) posle protejsku pres kratkou relaci aplikace `direct` kandidaty a klic a zkusi
// linku po UDP; volany (answer) ji ve vlastnim vlakne drzi, dokud si ji nevyzvedne relace se
// stejnym session_id (listen). O ceste rozhoduje jen volajici: volany bere tu, po ktere prijdou
// prvni bajty. Objekt drzi Device pres shared_ptr, otviraky linek ho drzi taky.
#pragma once

#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/transport/link.h>
#include <ithaca/ap/transport/udp_link.h>
#include <ithaca/core/result.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace ithaca::ap::device {

inline constexpr const char* kDirectApplication = "direct";

// Po ktere ceste relace skutecne jde a proc ne po prime; pise vlakno linky (nebo volajici), cte aplikace.
// Rozhodnuti padne jednou (decide); `report` se zavola jednou, bez zamku, a patri do logu.
class SessionPath {
public:
    using Report = std::function<void(const std::string& path, const std::string& reason, const std::string& detail)>;

    explicit SessionPath(Report report = {}) : report_(std::move(report)) {}

    // Cesta bez rozhodnuti o prime ceste (stara volani): jen text.
    void set(std::string text) {
        const std::lock_guard<std::mutex> lock(mutex_);
        text_ = std::move(text);
    }
    // Rozhodnuti: `path` ("relay" nebo "direct <adresa>"), a kdyz relace nejde primo, `reason` (kod z vyctu
    // direct_reason katalogu logu) a `detail` (kratka anglicka veta). Prvni rozhodnuti plati.
    void decide(std::string path, std::string reason, std::string detail) {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (decided_) return;
            decided_ = true;
            text_ = path;
            reason_ = reason;
            detail_ = detail;
        }
        if (report_) report_(path, reason, detail);
    }
    std::string get() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return text_;
    }
    std::string reason() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return reason_;
    }
    std::string detail() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return detail_;
    }

private:
    mutable std::mutex mutex_;
    std::string        text_ = "relay";
    std::string        reason_;   // prazdne = jde primo, nebo se jeste nerozhodlo
    std::string        detail_;
    bool               decided_ = false;
    Report             report_;
};

// Proc se prima cesta nenasla (volajici).
struct DirectFailure {
    std::string reason;   // kod z vyctu direct_reason
    std::string detail;   // kratka anglicka veta s cisly
};

class DirectPaths : public std::enable_shared_from_this<DirectPaths> {
public:
    // Otevre relaci `direct` s protejskem (bezne connect pres relay); chyba Busy = prave nejde.
    using OpenSession = std::function<Result<std::unique_ptr<connection::SessionConnection>>(const control::DeviceId&)>;

    ~DirectPaths();

    // Volajici: nalezena linka pro relaci `session_id`, nebo nullptr (pak relay a `failure` rika proc).
    // Blokuje nekolik sekund.
    std::unique_ptr<transport::UdpLink> dial(const control::DeviceId& peer, const control::Id16& session_id,
                                             const std::string& relay, const OpenSession& open, DirectFailure& failure);
    // Volany: obslouzi prijatou relaci `direct` ve vlastnim vlakne. `enabled` = false ji jen zavre.
    void answer(std::shared_ptr<connection::ControlConnection> control, control::IncomingSessionReceived request,
                std::string relay, bool enabled);
    // Volany: otvirak, ktery k noze relay prida primou linku pro stejne session_id.
    transport::LinkOpener listen(transport::LinkOpener relay, const control::DeviceId& peer, const control::Id16& session_id,
                                 std::shared_ptr<SessionPath> path);
    // Volany relaci odmitl: volajici se to po prime ceste dozvi jako od relay (kod 4002).
    void reject(const control::DeviceId& peer, const control::Id16& session_id);
    // Primou linku pro relaci, je-li pripravena (volany).
    std::unique_ptr<transport::UdpLink> claim(const control::DeviceId& peer, const control::Id16& session_id);
    // Zrusi a docka vsechna vlakna; dalsi answer() po resume().
    void stop();
    void resume();
    void setAllowLoopback(bool allow) noexcept { allow_loopback_.store(allow, std::memory_order_relaxed); }

private:
    using Key = std::pair<control::DeviceId, control::Id16>;
    struct Prepared {
        std::condition_variable             changed;
        bool                                wanted = false;   // relace si linku bere
        bool                                done = false;     // vlakno skoncilo (link je, nebo neni)
        bool                                rejected = false;
        std::chrono::steady_clock::time_point created = std::chrono::steady_clock::now();
        std::unique_ptr<transport::UdpLink> link;
    };
    struct Worker {
        std::thread       thread;
        std::atomic<bool> done{false};
        control::DeviceId peer{};
    };

    void serve(const std::shared_ptr<connection::ControlConnection>& control, const control::IncomingSessionReceived& request,
               const std::string& relay);

    std::mutex                                        mutex_;      // vse niz
    std::map<Key, std::shared_ptr<Prepared>>          prepared_;
    struct Failed {
        std::chrono::steady_clock::time_point when;
        std::string                           reason;
    };
    std::map<control::DeviceId, Failed>               failed_;
    std::map<control::DeviceId, bool>                 dialing_;
    std::list<std::unique_ptr<Worker>>                workers_;
    std::atomic<bool>                                 stopping_{false};
    std::atomic<bool>                                 allow_loopback_{false};
};

// Otvirak volajiciho: jednou vrati nalezenou linku.
transport::LinkOpener directOpener(std::unique_ptr<transport::UdpLink> link, transport::LinkOpener relay);

}  // namespace ithaca::ap::device
