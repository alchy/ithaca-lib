// @component ap_device
// @purpose   Implementace dojednani prime cesty: zpravy offer / answer, vlakno volaneho a linka, ktera vybere cestu.
// @depends   core, crypto, ap_codec
// @thread    any
#include "direct.h"

#include "candidates.h"

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>

#include <algorithm>
#include <optional>
#include <vector>

namespace ithaca::ap::device {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int    kAnswerMs = 5000;        // odpoved protejsku (stara verze pošle něco jineho nebo nic); druha strana nejdriv sbira STUN (1,5 s)
constexpr int    kOpenMs = 8000;          // otevreni relace `direct`: dve nohy pres relay a handshake obalu, na zatizene lince vteriny
constexpr int    kPathMs = 4000;          // hledani cesty volajicim
constexpr int    kKeepMs = 30000;         // jak dlouho volany drzi linku pro relaci
constexpr auto   kRetryAfter = std::chrono::minutes(5);
constexpr size_t kMessageMax = 512;
constexpr size_t kWorkersMax = 8;
constexpr size_t kWorkersPerPeer = 4;

struct Message {
    std::string                            type;   // "offer" | "answer"
    std::vector<net::Endpoint>             candidates;
    std::optional<control::Id16>           session_id;
    std::optional<std::array<uint8_t, 32>> key;

    Message() = default;
    Message(Message&&) noexcept = default;
    Message& operator=(Message&&) noexcept = default;
    ~Message() {
        if (key) crypto::secureZero(key->data(), key->size());
    }
};

std::vector<uint8_t> encode(const Message& message) {
    codec::CborValue map = codec::CborValue::map();
    map.set("type", codec::CborValue::text(message.type));
    map.set("candidates", encodeCandidates(message.candidates));
    if (message.session_id)
        map.set("session_id", codec::CborValue::bytes(std::vector<uint8_t>(message.session_id->begin(), message.session_id->end())));
    if (message.key) map.set("key", codec::CborValue::bytes(std::vector<uint8_t>(message.key->begin(), message.key->end())));
    return codec::encodeCbor(map);
}

std::optional<Message> decode(std::span<const uint8_t> data) {
    const Result<codec::CborValue> parsed = codec::decodeCbor(data);
    if (!parsed.ok()) return std::nullopt;
    const codec::CborValue& map = parsed.value();
    const bool offer = map.hasExactKeys({"type", "candidates", "session_id", "key"});
    if (!offer && !map.hasExactKeys({"type", "candidates"})) return std::nullopt;
    const codec::CborValue& type = *map.find("type");
    if (!type.isText() || type.asText() != (offer ? "offer" : "answer")) return std::nullopt;
    Message message;
    message.type = type.asText();
    if (!decodeCandidates(*map.find("candidates"), message.candidates)) return std::nullopt;
    if (offer) {
        const codec::CborValue& id = *map.find("session_id");
        const codec::CborValue& key = *map.find("key");
        if (!id.isBytesOfSize(16) || !key.isBytesOfSize(32)) return std::nullopt;
        message.session_id.emplace();
        std::copy(id.asBytes().begin(), id.asBytes().end(), message.session_id->begin());
        message.key.emplace();
        std::copy(key.asBytes().begin(), key.asBytes().end(), message.key->begin());
    }
    return message;
}

// Jedna zprava v relaci: delka (2 B) a obsah.
bool sendMessage(connection::SessionConnection& session, const Message& message) {
    std::vector<uint8_t> body = encode(message);
    std::vector<uint8_t> frame = {static_cast<uint8_t>(body.size() >> 8), static_cast<uint8_t>(body.size() & 0xff)};
    frame.insert(frame.end(), body.begin(), body.end());
    const bool sent = session.send(frame).ok();
    if (!body.empty()) crypto::secureZero(body.data(), body.size());
    if (!frame.empty()) crypto::secureZero(frame.data(), frame.size());
    return sent;
}

// Ceka na otevreni relace a pripadne na zpravu; posbirana data drzi `data`.
struct Reader {
    explicit Reader(connection::SessionConnection& target) : session(target) {}
    ~Reader() {
        if (!data.empty()) crypto::secureZero(data.data(), data.size());
    }
    connection::SessionConnection& session;
    std::vector<uint8_t>           data;
    bool                           open = false;
    bool                           ended = false;

    void step(int timeout_ms) {
        const connection::SessionConnection::Batch batch = session.wait(timeout_ms);
        data.insert(data.end(), batch.data.begin(), batch.data.end());
        if (data.size() > kMessageMax + 2) {   // jedina zprava; cokoli navic je chyba protejsku
            crypto::secureZero(data.data(), data.size());
            data.clear();
            ended = true;
        }
        for (const connection::SessionConnectionEvent& event : batch.events) {
            const auto* inner = std::get_if<control::SessionEvent>(&event);
            if (inner == nullptr) continue;
            if (std::holds_alternative<control::SessionOpened>(*inner)) open = true;
            if (std::holds_alternative<control::SessionClosed>(*inner) || std::holds_alternative<control::SessionFailed>(*inner)) ended = true;
        }
        if (batch.stopped) ended = true;
    }

    template <class Cancelled>
    bool waitOpen(int timeout_ms, const Cancelled& cancelled) {
        const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
        while (!open && !ended && !cancelled() && Clock::now() < deadline) step(100);
        return open;
    }

    template <class Cancelled>
    std::optional<Message> read(int timeout_ms, const Cancelled& cancelled) {
        const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
        while (!cancelled() && Clock::now() < deadline) {
            if (data.size() >= 2) {
                const size_t length = (static_cast<size_t>(data[0]) << 8) | data[1];
                if (length == 0 || length > kMessageMax || data.size() > length + 2) return std::nullopt;
                if (data.size() == length + 2) return decode(std::span<const uint8_t>(data).subspan(2));
            }
            if (ended) break;
            step(100);
        }
        return std::nullopt;
    }
};

}  // namespace

DirectPaths::~DirectPaths() { stop(); }

void DirectPaths::stop() {
    stopping_.store(true);
    std::list<std::unique_ptr<Worker>> workers;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        workers.swap(workers_);
        for (auto& [key, prepared] : prepared_) prepared->changed.notify_all();
    }
    for (const std::unique_ptr<Worker>& worker : workers) {
        if (worker->thread.joinable()) worker->thread.join();
    }
    const std::lock_guard<std::mutex> lock(mutex_);
    prepared_.clear();
}

void DirectPaths::resume() { stopping_.store(false); }

std::unique_ptr<transport::UdpLink> DirectPaths::dial(const control::DeviceId& peer, const control::Id16& session_id,
                                                      const std::string& relay, const OpenSession& open, DirectFailure& failure) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto failed = failed_.find(peer);
        if (failed != failed_.end() && Clock::now() - failed->second.when < kRetryAfter) {
            const auto ago = std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - failed->second.when).count();
            const auto left = std::chrono::duration_cast<std::chrono::seconds>(kRetryAfter).count() - ago;
            failure = {"recent_failure", "the attempt " + std::to_string(ago) + " s ago failed (" + failed->second.reason + "); next try in " +
                                             std::to_string(left) + " s"};
            return nullptr;
        }
        if (dialing_[peer]) {
            failure = {"busy", "another direct attempt to this device is running"};
            return nullptr;
        }
        dialing_[peer] = true;
    }
    const auto cancelled = [this] { return stopping_.load(); };
    bool       remember = true;   // neuspech si pamatovat
    const auto started = Clock::now();
    const auto elapsed = [&] { return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count()); };
    const auto fail = [&](const char* reason, std::string detail) -> std::unique_ptr<transport::UdpLink> {
        failure = {reason, std::move(detail)};
        return nullptr;
    };
    auto attempt = [&]() -> std::unique_ptr<transport::UdpLink> {
        auto socket = std::make_shared<net::UdpProbe>();
        if (!socket->open().ok()) return fail("internal", "cannot open a UDP socket");
        Message offer;
        offer.type = "offer";
        offer.session_id = session_id;
        offer.key.emplace();
        if (!crypto::randomBytes(*offer.key).ok()) return fail("internal", "no random numbers");
        const bool allow_loop = allow_loopback_.load(std::memory_order_relaxed);
        offer.candidates = gatherCandidates(*socket, relay, 1500).all;
        if (allow_loop) {
            const net::Endpoint lo{{127, 0, 0, 1}, socket->localPort()};
            if (std::find(offer.candidates.begin(), offer.candidates.end(), lo) == offer.candidates.end()) {
                offer.candidates.insert(offer.candidates.begin(), lo);
            }
        }
        Result<std::unique_ptr<connection::SessionConnection>> session = open(peer);
        if (!session.ok()) {
            remember = session.error().code != ErrorCode::Busy;
            return fail("helper_refused", "the helper request failed after " + elapsed() + " ms: " + session.error().message);
        }
        Reader reader{*session.value()};
        if (!reader.waitOpen(kOpenMs, cancelled))
            return fail(cancelled() ? "cancelled" : "helper_not_opened", "the helper session did not open within " + std::to_string(kOpenMs) + " ms");
        if (!sendMessage(*session.value(), offer)) return fail("helper_not_opened", "the offer could not be sent");
        const std::optional<Message> answer = reader.read(kAnswerMs, cancelled);
        if (!answer) return fail(cancelled() ? "cancelled" : "no_answer", "no answer to the offer within " + std::to_string(kAnswerMs) + " ms");
        if (answer->type != "answer") return fail("no_answer", "the other computer sent something else than an answer");
        if (answer->candidates.empty()) return fail("no_address", "the other computer offered no address");
        transport::UdpLinkOptions options;
        options.socket = std::move(socket);
        options.candidates = answer->candidates;
        options.key = *offer.key;
        options.initiator = true;
        options.drop_first_message = true;   // token nohy relay protejsek necte
        options.allow_loopback = allow_loop;
        Result<std::unique_ptr<transport::UdpLink>> link = transport::createUdpLink(std::move(options));
        if (!link.ok()) return fail("internal", "cannot start the direct link");
        const auto deadline = Clock::now() + std::chrono::milliseconds(kPathMs);
        while (!link.value()->ready() && !cancelled() && Clock::now() < deadline) {
            if (link.value()->poll(50).kind == transport::LinkEvent::Kind::Closed) return fail("no_path", "the direct link closed while looking for a path");
        }
        session.value()->close();
        if (link.value()->ready()) return link.take();
        return fail(cancelled() ? "cancelled" : "no_path", "no probe was answered within " + std::to_string(kPathMs) + " ms");
    };
    std::unique_ptr<transport::UdpLink> link = attempt();
    const std::lock_guard<std::mutex> lock(mutex_);
    dialing_[peer] = false;
    if (link) failed_.erase(peer);
    else if (remember) failed_[peer] = {Clock::now(), failure.reason};
    return link;
}

void DirectPaths::answer(std::shared_ptr<connection::ControlConnection> control, control::IncomingSessionReceived request,
                         std::string relay, bool enabled) {
    if (!enabled || stopping_.load()) return;
    std::list<std::unique_ptr<Worker>> finished;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = workers_.begin(); it != workers_.end();) {
            if ((*it)->done.load()) {
                finished.push_back(std::move(*it));
                it = workers_.erase(it);
            } else {
                ++it;
            }
        }
        const auto same = std::count_if(workers_.begin(), workers_.end(), [&](const auto& w) { return w->peer == request.from_device_id; });
        const bool busy = workers_.size() >= kWorkersMax || static_cast<size_t>(same) >= kWorkersPerPeer;
        if (!busy) {
            auto    worker = std::make_unique<Worker>();
            Worker* raw = worker.get();
            raw->peer = request.from_device_id;
            raw->thread = std::thread([this, raw, control = std::move(control), request, relay = std::move(relay)] {
                serve(control, request, relay);
                raw->done.store(true);
            });
            workers_.push_back(std::move(worker));
        }
    }
    for (const std::unique_ptr<Worker>& worker : finished) {
        if (worker->thread.joinable()) worker->thread.join();
    }
}

void DirectPaths::serve(const std::shared_ptr<connection::ControlConnection>& control,
                        const control::IncomingSessionReceived& request, const std::string& relay) {
    const auto cancelled = [this] { return stopping_.load(); };
    Result<std::unique_ptr<connection::SessionConnection>> session = control->openSession(request);
    if (!session.ok()) return;
    Reader reader{*session.value()};
    if (!reader.waitOpen(kOpenMs, cancelled)) return;
    const std::optional<Message> offer = reader.read(kAnswerMs, cancelled);
    if (!offer || offer->type != "offer" || offer->candidates.empty()) return;
    reader.data.clear();

    auto socket = std::make_shared<net::UdpProbe>();
    if (!socket->open().ok()) return;
    const bool allow_loop = allow_loopback_.load(std::memory_order_relaxed);
    Message answer_message;
    answer_message.type = "answer";
    answer_message.candidates = gatherCandidates(*socket, relay, 1500).all;
    if (allow_loop) {
        const net::Endpoint lo{{127, 0, 0, 1}, socket->localPort()};
        if (std::find(answer_message.candidates.begin(), answer_message.candidates.end(), lo) ==
            answer_message.candidates.end()) {
            answer_message.candidates.insert(answer_message.candidates.begin(), lo);
        }
    }
    transport::UdpLinkOptions options;
    options.socket = std::move(socket);
    options.candidates = offer->candidates;
    options.key = *offer->key;
    options.initiator = false;
    options.allow_loopback = allow_loop;
    Result<std::unique_ptr<transport::UdpLink>> created = transport::createUdpLink(std::move(options));
    if (!created.ok()) return;
    std::unique_ptr<transport::UdpLink> link = created.take();
    link->setReceiving(false);   // data si vybere az relace

    const Key key{request.from_device_id, *offer->session_id};
    auto      prepared = std::make_shared<Prepared>();
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        const auto found = prepared_.find(key);   // odmitnuti mohlo prijit driv nez nabidka
        if (found != prepared_.end()) prepared->rejected = found->second->rejected;
        prepared_[key] = prepared;
    }
    if (sendMessage(*session.value(), answer_message)) {
        const auto deadline = Clock::now() + std::chrono::milliseconds(kKeepMs);
        while (!cancelled() && Clock::now() < deadline) {
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                if (prepared->wanted || (prepared->rejected && link->ready())) break;
            }
            if (link->poll(20).kind == transport::LinkEvent::Kind::Closed) {
                link.reset();
                break;
            }
            // Relaci `direct` zavira volajici; dokud zije, odpoved urcite dorazi.
            reader.step(0);
        }
    } else {
        link.reset();
    }
    session.value()->close();
    bool wanted = false;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        wanted = prepared->wanted;
    }
    if (link && !wanted) {
        // Nikdo si ji nevzal (odmitnuti, vyprsela, konec programu): volajicimu totez co od relay.
        link->close(transport::kClosePairTimeout);
        const auto until = Clock::now() + std::chrono::seconds(1);
        while (Clock::now() < until && link->poll(20).kind != transport::LinkEvent::Kind::Closed) {}
    }
    const std::lock_guard<std::mutex> lock(mutex_);
    if (prepared->wanted && link) prepared->link = std::move(link);
    prepared->done = true;
    if (!prepared->wanted) prepared_.erase(key);
    prepared->changed.notify_all();
}

void DirectPaths::reject(const control::DeviceId& peer, const control::Id16& session_id) {
    const std::lock_guard<std::mutex> lock(mutex_);
    // Odmitnuti, ke kteremu nabidka nikdy neprisla, se po chvili zapomenou.
    std::erase_if(prepared_, [](const auto& entry) {
        return entry.second->done && !entry.second->wanted && Clock::now() - entry.second->created > std::chrono::milliseconds(kKeepMs);
    });
    std::shared_ptr<Prepared>& prepared = prepared_[Key{peer, session_id}];
    if (!prepared) {
        prepared = std::make_shared<Prepared>();
        prepared->done = true;
    }
    prepared->rejected = true;
}

std::unique_ptr<transport::UdpLink> DirectPaths::claim(const control::DeviceId& peer, const control::Id16& session_id) {
    std::unique_lock<std::mutex> lock(mutex_);
    const Key  key{peer, session_id};
    const auto found = prepared_.find(key);
    if (found == prepared_.end()) return nullptr;
    const std::shared_ptr<Prepared> prepared = found->second;
    prepared->wanted = true;
    prepared->changed.wait(lock, [&] { return prepared->done || stopping_.load(); });
    prepared_.erase(key);
    return std::move(prepared->link);
}

namespace {

// Noha relay a prima linka soucasne: plati ta, po ktere prijde prvni zprava.
class EitherLink final : public transport::Link {
public:
    EitherLink(std::unique_ptr<transport::Link> relay, std::function<std::unique_ptr<transport::UdpLink>()> claim,
               std::function<void()> abandon, std::shared_ptr<SessionPath> path)
        : relay_(std::move(relay)), claim_(std::move(claim)), abandon_(std::move(abandon)), path_(std::move(path)) {}

    Status send(transport::ByteView message) override {
        // Nez se rozhodne, posila se jen po relay (volany posila jako prvni token nohy).
        transport::Link* link = chosen_ ? chosen_ : relay_.get();
        if (link == nullptr) link = direct_.get();
        return link != nullptr ? link->send(message) : makeError(ErrorCode::Io, "the link is closed");
    }

    transport::LinkEvent poll(int timeout_ms) override {
        if (chosen_ != nullptr) return chosen_->poll(timeout_ms);
        const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms < 0 ? 0 : timeout_ms);
        for (;;) {
            if (!direct_ && !closing_) {
                if (std::unique_ptr<transport::UdpLink> claimed = claim_()) {
                    claimed->setReceiving(receiving_);
                    const std::lock_guard<std::mutex> lock(mutex_);
                    direct_ = std::move(claimed);
                }
            }
            if (direct_) {
                transport::LinkEvent event = direct_->poll(0);
                if (event.kind == transport::LinkEvent::Kind::Message) {
                    choose(direct_.get());
                    return event;
                }
                if (event.kind == transport::LinkEvent::Kind::Closed) {
                    if (!relay_) return event;
                    const std::lock_guard<std::mutex> lock(mutex_);
                    direct_.reset();
                }
            }
            if (relay_) {
                transport::LinkEvent event = relay_->poll(10);
                if (event.kind == transport::LinkEvent::Kind::Message) {
                    choose(relay_.get());
                    return event;
                }
                if (event.kind == transport::LinkEvent::Kind::Woken) return event;
                if (event.kind == transport::LinkEvent::Kind::Closed) {
                    // Volajici sel primou cestou a nohu relay neotevrel: relay nasi po chvili zavre.
                    if (!direct_ || closing_) return event;
                    const std::lock_guard<std::mutex> lock(mutex_);
                    relay_.reset();
                }
            } else if (direct_) {
                transport::LinkEvent event = direct_->poll(10);
                if (event.kind == transport::LinkEvent::Kind::Message) {
                    choose(direct_.get());
                    return event;
                }
                if (event.kind != transport::LinkEvent::Kind::None) return event;
            }
            if (timeout_ms >= 0 && Clock::now() >= deadline) return {};
        }
    }

    void close(uint16_t code) override {
        // Primou linku, kterou jsme si jeste nevzali, zavre vlakno, ktere ji drzi.
        if (!closing_ && chosen_ == nullptr && !direct_) abandon_();
        closing_ = true;
        if (relay_) relay_->close(code);
        if (direct_) direct_->close(code);
    }
    void wake() noexcept override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (relay_) relay_->wake();
        if (direct_) direct_->wake();
    }
    void setReceiving(bool receiving) override {
        receiving_ = receiving;
        if (relay_) relay_->setReceiving(receiving);
        if (direct_) direct_->setReceiving(receiving);
    }
    size_t pendingBytes() const noexcept override {
        const transport::Link* link = chosen_ ? chosen_ : relay_.get();
        return link != nullptr ? link->pendingBytes() : 0;
    }
    std::string description() const override { return relay_ ? relay_->description() : std::string("direct"); }

private:
    void choose(transport::Link* link) {
        chosen_ = link;
        if (link == relay_.get()) {
            if (direct_) path_->decide("relay", "relay_first", "the first data came over the relay, not the direct path");
            else path_->decide("relay", "not_offered", "the caller offered no direct path, or it was not found in time");
        } else {
            path_->decide(link->description(), "", "");
        }
        const std::lock_guard<std::mutex> lock(mutex_);
        if (chosen_ == relay_.get()) direct_.reset();
        else relay_.reset();
    }

    std::mutex                                             mutex_;   // ukazatele proti wake() z ciziho vlakna
    std::unique_ptr<transport::Link>                       relay_;
    std::unique_ptr<transport::UdpLink>                    direct_;
    std::function<std::unique_ptr<transport::UdpLink>()>   claim_;
    std::function<void()>                                  abandon_;
    std::shared_ptr<SessionPath>                           path_;
    transport::Link*                                       chosen_ = nullptr;
    bool                                                   receiving_ = true;
    bool                                                   closing_ = false;
};

}  // namespace

transport::LinkOpener DirectPaths::listen(transport::LinkOpener relay, const control::DeviceId& peer,
                                          const control::Id16& session_id, std::shared_ptr<SessionPath> path) {
    return [self = shared_from_this(), relay = std::move(relay), peer, session_id, path](net::Waker* cancel) {
        transport::LinkOpenResult opened = relay(cancel);
        const auto claim = [self, peer, session_id] { return self->claim(peer, session_id); };
        if (!opened.link) {
            // Noha relay nejde otevrit, ale prima cesta muze byt pripravena.
            if (std::unique_ptr<transport::UdpLink> direct = claim()) {
                direct->setReceiving(true);
                direct->dropNextMessage();   // tato relace posila jako prvni token nohy
                path->decide(direct->description(), "", "");
                opened = {};
                opened.link = std::move(direct);
            }
            return opened;
        }
        const auto abandon = [self, peer, session_id] { self->reject(peer, session_id); };
        opened.link = std::make_unique<EitherLink>(std::move(opened.link), claim, abandon, path);
        return opened;
    };
}

transport::LinkOpener directOpener(std::unique_ptr<transport::UdpLink> link, transport::LinkOpener relay) {
    auto holder = std::make_shared<std::unique_ptr<transport::UdpLink>>(std::move(link));
    return [holder, relay = std::move(relay)](net::Waker* cancel) {
        if (!*holder) return relay(cancel);
        transport::LinkOpenResult result;
        result.link = std::move(*holder);
        return result;
    };
}

}  // namespace ithaca::ap::device
