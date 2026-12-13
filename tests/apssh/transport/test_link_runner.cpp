// @component apssh_transport-tests
// @purpose   Test trubky v pameti a vlakna spojeni LinkRunner bez site: prenos zprav, konec linky, ulohy z jineho vlakna, casovac, opakovani pokusu s rostouci prodlevou, zastaveni.
// @depends   apssh_transport
#include <doctest.h>

#include <ithaca/apssh/transport/link_runner.h>
#include <ithaca/apssh/transport/memory_link.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::transport;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes bytesOf(std::string_view text) { return Bytes(text.begin(), text.end()); }

// Handler, ktery zapisuje, co se delo, a vraci prijate zpravy zpet s predponou.
class RecordingHandler final : public LinkHandler {
public:
    void linkConnecting(int attempt) override { note("connecting " + std::to_string(attempt)); }
    void linkConnectFailed(int attempt, ConnectFailure failure, const Error&) override {
        note("failed " + std::to_string(attempt) + " " + connectFailureName(failure));
    }
    Status linkOpened(int attempt, const std::string& description, uint64_t) override {
        note("opened " + std::to_string(attempt) + " " + description);
        finished_ = false;
        return okStatus();
    }
    void linkMessage(ByteView message, uint64_t) override {
        const std::string text(message.begin(), message.end());
        note("message " + text);
        if (text == "finish") {
            finished_ = true;
        } else {
            output_.push_back(bytesOf("re:" + text));
        }
    }
    void takeOutput(std::vector<Bytes>& messages) override {
        for (Bytes& message : output_) messages.push_back(std::move(message));
        output_.clear();
    }
    uint64_t nextWakeMs() override { return wake_at_; }
    void tick(uint64_t now_ms) override {
        note("tick");
        (void)now_ms;
        wake_at_ = 0;
        output_.push_back(bytesOf("ticked"));
    }
    bool finished() override { return finished_; }
    void stopRequested(uint64_t) override {
        note("stop");
        output_.push_back(bytesOf("bye"));
    }
    void linkClosed(const LinkClosed& closed, uint64_t) override {
        note(std::string("closed ") + linkCloseCauseName(closed.cause) + " " + std::to_string(closed.code));
    }
    bool wasEstablished() override { return established; }
    bool wantsReconnect() override { return reconnect; }
    void retryScheduled(int attempt, int base_delay_ms, int delay_ms) override {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            delays.push_back({base_delay_ms, delay_ms});
        }
        note("retry " + std::to_string(attempt) + " base " + std::to_string(base_delay_ms));
    }
    void runnerStopped() override { note("stopped"); }

    // Vola jen vlakno runneru (z ulohy).
    void queueOutput(Bytes message) { output_.push_back(std::move(message)); }
    void setWake(uint64_t at) { wake_at_ = at; }

    // Pocka, az zaznam obsahuje radek aspon `count`-krat (vlakno testu).
    bool waitForCount(const std::string& line, int count, int timeout_ms = 5000) {
        std::unique_lock<std::mutex> lock(mutex_);
        return changed_.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] {
            int found = 0;
            for (const std::string& entry : log_) found += entry == line ? 1 : 0;
            return found >= count;
        });
    }
    bool waitFor(const std::string& line, int timeout_ms = 5000) { return waitForCount(line, 1, timeout_ms); }
    std::vector<std::string> log() {
        std::lock_guard<std::mutex> lock(mutex_);
        return log_;
    }

    std::atomic<bool> established{false};
    std::atomic<bool> reconnect{true};
    std::vector<std::pair<int, int>> delays;

private:
    void note(std::string line) {
        std::lock_guard<std::mutex> lock(mutex_);
        log_.push_back(std::move(line));
        changed_.notify_all();
    }

    std::mutex               mutex_;
    std::condition_variable  changed_;
    std::vector<std::string> log_;
    std::vector<Bytes>       output_;
    uint64_t                 wake_at_ = 0;
    bool                     finished_ = false;
};

// Dalsi zprava z konce trubky (preskoci probuzeni).
LinkEvent nextEvent(Link& link, int timeout_ms = 5000) {
    for (;;) {
        LinkEvent event = link.poll(timeout_ms);
        if (event.kind != LinkEvent::Kind::Woken) return event;
    }
}

std::string textOf(const LinkEvent& event) { return std::string(event.message.begin(), event.message.end()); }

}  // namespace

TEST_CASE("memory_link: zpravy v poradi, zavreni s kodem, zanik konce") {
    auto [left, right] = createMemoryLinkPair();
    CHECK(left->poll(0).kind == LinkEvent::Kind::None);
    REQUIRE(left->send(bytesOf("a")).ok());
    REQUIRE(left->send(bytesOf("b")).ok());
    CHECK(left->send({}).code == ErrorCode::InvalidArgument);
    CHECK(textOf(right->poll(0)) == "a");

    // Pozastaveny prijem zpravy nevyda, obnoveny ano.
    right->setReceiving(false);
    CHECK(right->poll(10).kind == LinkEvent::Kind::None);
    right->setReceiving(true);
    CHECK(textOf(right->poll(0)) == "b");

    right->wake();
    CHECK(right->poll(1000).kind == LinkEvent::Kind::Woken);
    CHECK(right->poll(0).kind == LinkEvent::Kind::None);

    // Zpravy odeslane pred zavrenim protejsek jeste dostane, pak konec s kodem.
    REQUIRE(left->send(bytesOf("last")).ok());
    left->close(kClosePairTimeout);
    CHECK(left->send(bytesOf("x")).code == ErrorCode::Io);
    CHECK(textOf(right->poll(0)) == "last");
    const LinkEvent closed = right->poll(0);
    REQUIRE(closed.kind == LinkEvent::Kind::Closed);
    CHECK(closed.closed.cause == LinkCloseCause::Peer);
    CHECK(closed.closed.code == kClosePairTimeout);
    const LinkEvent own = left->poll(0);
    REQUIRE(own.kind == LinkEvent::Kind::Closed);
    CHECK(own.closed.cause == LinkCloseCause::Local);

    // Zanik konce bez close() = spadle spojeni.
    auto [first, second] = createMemoryLinkPair();
    first.reset();
    const LinkEvent dropped = second->poll(0);
    REQUIRE(dropped.kind == LinkEvent::Kind::Closed);
    CHECK(dropped.closed.cause == LinkCloseCause::Network);
    CHECK(dropped.closed.code == kCloseAbnormal);
}

TEST_CASE("link_runner: zpravy, ulohy z jineho vlakna, casovac a radne zastaveni") {
    auto [near, far] = createMemoryLinkPair();
    std::unique_ptr<Link> pending = std::move(near);
    RecordingHandler handler;
    LinkRunner runner([&](ithaca::net::Waker*) {
        LinkOpenResult result;
        result.link = std::move(pending);
        return result;
    }, handler, ReconnectPolicy{});
    REQUIRE(runner.start().ok());
    CHECK(runner.start().code == ErrorCode::Busy);
    REQUIRE(handler.waitFor("opened 1 memory"));

    REQUIRE(far->send(bytesOf("hello")).ok());
    CHECK(textOf(nextEvent(*far)) == "re:hello");

    // Uloha z vlakna testu bezi na vlaknu runneru a jeji vystup odejde.
    std::atomic<bool> on_runner_thread{false};
    REQUIRE(runner.post([&] {
        on_runner_thread = runner.isRunnerThread();
        handler.queueOutput(bytesOf("from-task"));
    }));
    CHECK(textOf(nextEvent(*far)) == "from-task");
    CHECK(on_runner_thread.load());
    CHECK_FALSE(runner.isRunnerThread());

    // Casovac: runner zavola tick v case nextWakeMs.
    REQUIRE(runner.post([&] { handler.setWake(systemNowMs() + 30); }));
    CHECK(textOf(nextEvent(*far)) == "ticked");

    // Zastaveni: handler se rozlouci, linka se zavre kodem 1000, runner skonci.
    runner.requestStop();
    CHECK(textOf(nextEvent(*far)) == "bye");
    const LinkEvent closed = nextEvent(*far);
    REQUIRE(closed.kind == LinkEvent::Kind::Closed);
    CHECK(closed.closed.cause == LinkCloseCause::Peer);
    CHECK(closed.closed.code == kCloseNormal);
    runner.join();
    CHECK(handler.waitFor("stopped"));
    CHECK_FALSE(runner.post([] {}));

    const std::vector<std::string> log = handler.log();
    CHECK(log.front() == "connecting 1");
    CHECK(log.back() == "stopped");
    CHECK(handler.waitFor("closed local 1000", 0));
}

TEST_CASE("link_runner: automat skonci - runner linku zavre; bez opakovani konci") {
    auto [near, far] = createMemoryLinkPair();
    std::unique_ptr<Link> pending = std::move(near);
    RecordingHandler handler;
    LinkRunner runner([&](ithaca::net::Waker*) {
        LinkOpenResult result;
        result.link = std::move(pending);
        return result;
    }, handler, ReconnectPolicy{});
    REQUIRE(runner.start().ok());
    REQUIRE(far->send(bytesOf("finish")).ok());
    const LinkEvent closed = nextEvent(*far);
    REQUIRE(closed.kind == LinkEvent::Kind::Closed);
    CHECK(closed.closed.code == kCloseNormal);
    REQUIRE(handler.waitFor("stopped"));
    runner.join();
}

TEST_CASE("link_runner: opakovani pokusu s rostouci prodlevou a novy zacatek po navazanem spojeni") {
    RecordingHandler handler;
    std::atomic<int> opens{0};
    std::mutex far_mutex;
    std::unique_ptr<Link> far;
    ReconnectPolicy policy;
    policy.enabled = true;
    policy.first_delay_ms = 20;
    policy.max_delay_ms = 80;
    policy.jitter = 0.2;
    LinkRunner runner([&](ithaca::net::Waker*) {
        LinkOpenResult result;
        const int number = ++opens;
        // Pokusy 1-5 selzou, 6. se povede, dalsi zase selzou.
        if (number == 6) {
            auto [near, other] = createMemoryLinkPair();
            std::lock_guard<std::mutex> lock(far_mutex);
            far = std::move(other);
            result.link = std::move(near);
        } else {
            result.failure = ConnectFailure::Tcp;
            result.error = makeError(ErrorCode::Io, "refused");
        }
        return result;
    }, handler, policy);
    REQUIRE(runner.start().ok());
    REQUIRE(handler.waitFor("opened 6 memory"));
    CHECK(handler.waitFor("failed 5 tcp", 0));

    // Navazane spojeni spadne: rada prodlev zacina znovu od zakladu a pokusy se cisluji od 1.
    handler.established = true;
    {
        std::lock_guard<std::mutex> lock(far_mutex);
        far.reset();
    }
    REQUIRE(handler.waitFor("closed network 1006"));
    REQUIRE(handler.waitForCount("retry 2 base 20", 2));   // podruhe: po navazanem spojeni
    handler.established = false;
    REQUIRE(handler.waitForCount("retry 3 base 40", 2));
    runner.requestStop();
    runner.join();

    std::vector<std::pair<int, int>> delays = handler.delays;
    REQUIRE(delays.size() >= 7);
    // Zaklad 20, 40, 80, 80, 80 (mez), po navazanem spojeni znovu 20, 40.
    const int expected[] = {20, 40, 80, 80, 80, 20, 40};
    for (size_t index = 0; index < 7; ++index) {
        CAPTURE(index);
        CHECK(delays[index].first == expected[index]);
        // Skutecna prodleva = zaklad +- 20 %.
        CHECK(delays[index].second >= expected[index] * 8 / 10 - 1);
        CHECK(delays[index].second <= expected[index] * 12 / 10 + 1);
    }
    CHECK(handler.log().back() == "stopped");
}

TEST_CASE("link_runner: handler nechce dalsi pokus; zastaveni prerusi cekani; reconnectNow ho preskoci") {
    SUBCASE("wantsReconnect = false ukonci runner i s povolenym opakovanim") {
        auto [near, far] = createMemoryLinkPair();
        std::unique_ptr<Link> pending = std::move(near);
        RecordingHandler handler;
        handler.reconnect = false;
        ReconnectPolicy policy;
        policy.enabled = true;
        LinkRunner runner([&](ithaca::net::Waker*) {
            LinkOpenResult result;
            result.link = std::move(pending);
            return result;
        }, handler, policy);
        REQUIRE(runner.start().ok());
        REQUIRE(handler.waitFor("opened 1 memory"));
        far->close(kCloseNormal);
        REQUIRE(handler.waitFor("stopped"));
        CHECK(handler.waitFor("closed peer 1000", 0));
        CHECK(handler.delays.empty());
    }
    SUBCASE("zastaveni behem dlouheho cekani je okamzite; reconnectNow cekani preskoci") {
        RecordingHandler handler;
        ReconnectPolicy policy;
        policy.enabled = true;
        policy.first_delay_ms = 60000;
        policy.max_delay_ms = 60000;
        LinkRunner runner([&](ithaca::net::Waker*) {
            LinkOpenResult result;
            result.failure = ConnectFailure::Dns;
            result.error = makeError(ErrorCode::NotFound, "no such host");
            return result;
        }, handler, policy);
        const auto started = std::chrono::steady_clock::now();
        REQUIRE(runner.start().ok());
        REQUIRE(handler.waitFor("retry 2 base 60000"));
        // Uloha se provede i behem cekani na dalsi pokus.
        std::atomic<bool> ran{false};
        REQUIRE(runner.post([&] { ran = true; }));
        for (int round = 0; round < 500 && !ran.load(); ++round) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(ran.load());
        runner.reconnectNow();
        REQUIRE(handler.waitFor("failed 2 dns"));
        runner.requestStop();
        runner.join();
        CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(10));
        CHECK(handler.log().back() == "stopped");
    }
}
