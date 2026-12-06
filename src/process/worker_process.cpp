// @component process
// @purpose   Implementace trvaleho pracovniho procesu: fronta udalosti, potvrzovani prikazu, ping, detekce zaseknuti.
// @depends   core, log
// @thread    worker
#include <ithaca/process/worker_process.h>

#include <ithaca/log/log.h>

#include <chrono>
#include <utility>

namespace ithaca::process {

namespace {

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

// Prijemce radku: stdout rozebere na udalosti, stderr posle do logu.
class WorkerProcess::Sink final : public ILineSink {
public:
    explicit Sink(WorkerProcess& worker) : worker_(worker) {}

    void onStdoutLine(std::string_view line) override {
        worker_.last_traffic_ms_ = nowMs();
        worker_.handleEvent(parseEventLine(line));
    }
    void onStderrLine(std::string_view line) override {
        if (!line.empty()) LOG_INFO(worker_.channel_.c_str(), "%.*s", static_cast<int>(line.size()), line.data());
    }

private:
    WorkerProcess& worker_;
};

WorkerProcess::WorkerProcess() = default;

WorkerProcess::~WorkerProcess() {
    if (process_.running()) process_.terminate();   // dotazeni udela destruktor Process
}

Status WorkerProcess::start(const ProcessSpec& spec, const WorkerOptions& options) {
    if (process_.running()) return makeError(ErrorCode::InvalidArgument, "worker process is already running");
    ProcessSpec actual = spec;
    actual.open_stdin = true;
    const Status started = process_.start(actual);
    if (!started.ok()) return started;

    options_ = options;
    channel_ = "proc";
    events_.clear();
    pending_acks_.clear();
    tagged_.clear();
    next_id_ = 1;
    applied_tag_ = 0;
    start_ms_ = nowMs();
    last_traffic_ms_ = start_ms_;
    hello_ = JobEvent{};
    started_ = true;
    hello_ok_ = false;
    hello_seen_ = false;
    exited_reported_ = false;
    stalled_reported_ = false;
    return okStatus();
}

Result<uint64_t> WorkerProcess::send(Json command, uint64_t tag) {
    if (!command.is_object()) return makeError(ErrorCode::InvalidArgument, "worker command must be a JSON object");
    if (!process_.running()) return makeError(ErrorCode::InvalidArgument, "worker process is not running");
    const uint64_t id = next_id_++;
    command["id"] = id;
    const Status written = process_.writeLine(encodeLine(command));
    if (!written.ok()) return written;
    const int64_t now = nowMs();
    pending_acks_.push_back(PendingAck{id, now});
    if (tag != 0) tagged_.push_back(Tagged{id, tag});
    last_traffic_ms_ = now;
    return id;
}

void WorkerProcess::handleEvent(JobEvent event) {
    switch (event.type) {
        case JobEventType::Hello:
            hello_seen_ = true;
            if (!event.job.empty()) channel_ = "proc." + event.job;
            if (event.protocol == kJobEventsProtocol) {
                hello_ok_ = true;
                hello_ = event;
                events_.push_back(std::move(event));
            } else {
                // Jina verze protokolu: ohlasit a proces ukoncit.
                JobEvent mismatch;
                mismatch.type = JobEventType::Error;
                mismatch.code = "protocol_mismatch";
                mismatch.message = "process speaks '" + event.protocol + "', expected '" + kJobEventsProtocol + "'";
                mismatch.fatal = true;
                events_.push_back(std::move(event));
                events_.push_back(std::move(mismatch));
                process_.terminate();
            }
            return;
        case JobEventType::Ack:
            // Potvrzeni prichazeji v poradi odeslani; potvrzeni id N kryje i starsi nepotvrzene.
            while (!pending_acks_.empty() && pending_acks_.front().id <= event.id) pending_acks_.pop_front();
            break;
        case JobEventType::State:
            // Preloz `applied` (id prikazu) na znacku volajiciho.
            while (!tagged_.empty() && tagged_.front().id <= event.applied) {
                applied_tag_ = tagged_.front().tag;
                tagged_.pop_front();
            }
            event.applied_tag = applied_tag_;
            break;
        case JobEventType::Log:
            if (event.level == "error") LOG_ERROR(channel_.c_str(), "%s", event.message.c_str());
            else if (event.level == "warning") LOG_WARN(channel_.c_str(), "%s", event.message.c_str());
            else if (event.level == "debug") LOG_DEBUG(channel_.c_str(), "%s", event.message.c_str());
            else LOG_INFO(channel_.c_str(), "%s", event.message.c_str());
            break;
        case JobEventType::Text:
            if (!event.text.empty()) LOG_INFO(channel_.c_str(), "%s", event.text.c_str());
            break;
        default:
            break;
    }
    events_.push_back(std::move(event));
}

void WorkerProcess::service(int timeout_ms) {
    Sink sink(*this);
    const bool still_running = process_.pump(&sink, timeout_ms);
    if (!still_running) {
        if (!exited_reported_) {
            exited_reported_ = true;
            JobEvent exited;
            exited.type = JobEventType::Exited;
            exited.exit = process_.exitInfo();
            events_.push_back(std::move(exited));
        }
        return;
    }
    if (stalled_reported_) return;   // o zaseknuti uz volajici vi; dal jen cekame na konec

    const int64_t now = nowMs();
    JobEvent stalled;
    stalled.type = JobEventType::Stalled;
    if (!hello_seen_) {
        if (now - start_ms_ > options_.hello_timeout_ms) {
            stalled.code = "hello_timeout";
            stalled.message = "worker sent no hello within " + std::to_string(options_.hello_timeout_ms) + " ms";
            stalled_reported_ = true;
            events_.push_back(std::move(stalled));
        }
        return;   // pred hello se ping neposila
    }
    if (!pending_acks_.empty() && now - pending_acks_.front().sent_ms > options_.ack_timeout_ms) {
        stalled.code = "ack_timeout";
        stalled.id = pending_acks_.front().id;
        stalled.message = "worker did not acknowledge command " + std::to_string(stalled.id) + " within " +
                          std::to_string(options_.ack_timeout_ms) + " ms";
        stalled_reported_ = true;
        events_.push_back(std::move(stalled));
        return;
    }
    // Ticho: zeptame se, jestli proces zije. Odpovedi je ack; kdyz neprijde, vyprsi limit vyse.
    if (options_.ping_interval_ms > 0 && pending_acks_.empty() && hello_ok_ &&
        now - last_traffic_ms_ > options_.ping_interval_ms) {
        Result<uint64_t> ping = send(makeSimpleCommand("ping"));
        if (!ping.ok()) {
            LOG_WARN(channel_.c_str(), "cannot ping worker: %s", errorText(ping.error()).c_str());
            last_traffic_ms_ = now;   // dalsi pokus az po dalsim intervalu
        }
    }
}

bool WorkerProcess::poll(JobEvent& out, int timeout_ms) {
    if (events_.empty() && started_ && !exited_reported_) service(timeout_ms);
    if (events_.empty()) return false;
    out = std::move(events_.front());
    events_.pop_front();
    return true;
}

void WorkerProcess::stop() {
    if (!started_ || exited_reported_) return;
    if (process_.running()) {
        // Zaseknutemu procesu uz se prikaz neposila; rovnou se ukonci.
        bool asked = false;
        if (!stalled_reported_) asked = send(makeSimpleCommand("stop")).ok();
        const int64_t deadline = nowMs() + (asked ? options_.stop_timeout_ms : 0);
        while (!exited_reported_ && nowMs() < deadline) service(20);
        if (!exited_reported_) {
            process_.terminate();
            while (!exited_reported_) service(20);   // konci nejpozdeji po SIGKILL (kill_grace_ms)
        }
    } else {
        service(0);   // vyzvedne udalost Exited
    }
}

void WorkerProcess::kill() { process_.terminate(); }

bool WorkerProcess::alive() const { return process_.running(); }

}  // namespace ithaca::process
