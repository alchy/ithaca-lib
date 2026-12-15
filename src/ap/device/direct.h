// @component apssh_device
// @purpose   Dojednani prime cesty pro jednu relaci a volba mezi ni a nohou relay (docs/apssh/direct.md).
// @depends   core, apssh_connection, apssh_transport
// @thread    any
//
// Volajici (dial) posle protejsku pres kratkou relaci aplikace `direct` kandidaty a klic a zkusi
// linku po UDP; volany (answer) ji ve vlastnim vlakne drzi, dokud si ji nevyzvedne relace se
// stejnym session_id (listen). O ceste rozhoduje jen volajici: volany bere tu, po ktere prijdou
// prvni bajty. Objekt drzi Device pres shared_ptr, otviraky linek ho drzi taky.
#pragma once

#include <ithaca/apssh/connection/control_connection.h>
#include <ithaca/apssh/transport/link.h>
#include <ithaca/apssh/transport/udp_link.h>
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

namespace ithaca::apssh::device {

inline constexpr const char* kDirectApplication = "direct";

// Po ktere ceste relace skutecne jde; pise vlakno linky, cte aplikace.
class SessionPath {
public:
    void set(std::string text) {
        const std::lock_guard<std::mutex> lock(mutex_);
        text_ = std::move(text);
    }
    std::string get() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return text_;
    }

private:
    mutable std::mutex mutex_;
    std::string        text_ = "relay";
};

class DirectPaths : public std::enable_shared_from_this<DirectPaths> {
public:
    // Otevre relaci `direct` s protejskem (bezne connect pres relay); chyba Busy = prave nejde.
    using OpenSession = std::function<Result<std::unique_ptr<connection::SessionConnection>>(const control::DeviceId&)>;

    ~DirectPaths();

    // Volajici: nalezena linka pro relaci `session_id`, nebo nullptr (pak relay). Blokuje nekolik sekund.
    std::unique_ptr<transport::UdpLink> dial(const control::DeviceId& peer, const control::Id16& session_id,
                                             const std::string& relay, const OpenSession& open);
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
    std::map<control::DeviceId, std::chrono::steady_clock::time_point> failed_;
    std::map<control::DeviceId, bool>                 dialing_;
    std::list<std::unique_ptr<Worker>>                workers_;
    std::atomic<bool>                                 stopping_{false};
};

// Otvirak volajiciho: jednou vrati nalezenou linku.
transport::LinkOpener directOpener(std::unique_ptr<transport::UdpLink> link, transport::LinkOpener relay);

}  // namespace ithaca::apssh::device
