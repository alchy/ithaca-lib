// @component process
// @purpose   Implementace jednorazove ulohy nad podprocesem: preklad udalosti, hlidani hello a ticha, zruseni.
// @depends   core, log, tasks
// @thread    worker
#include <ithaca/process/process_job.h>

#include <ithaca/log/log.h>

#include <chrono>
#include <string>

namespace ithaca::process {

namespace {

using Clock = std::chrono::steady_clock;

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

// Zapise zpravu procesu do logu knihovny pod kanalem "proc.<job>".
void logLine(const std::string& channel, const std::string& level, const std::string& message) {
    if (level == "error") LOG_ERROR(channel.c_str(), "%s", message.c_str());
    else if (level == "warning") LOG_WARN(channel.c_str(), "%s", message.c_str());
    else if (level == "debug") LOG_DEBUG(channel.c_str(), "%s", message.c_str());
    else LOG_INFO(channel.c_str(), "%s", message.c_str());
}

// Prijemce radku jedne ulohy: stdout rozebira na udalosti, stderr posila do logu.
class JobSink final : public ILineSink {
public:
    JobSink(tasks::JobContext& context, const std::function<void(const JobEvent&)>& on_event)
        : context_(context), on_event_(on_event) {}

    void onStdoutLine(std::string_view line) override {
        last_line_ms = nowMs();
        JobEvent event = parseEventLine(line);
        switch (event.type) {
            case JobEventType::Hello:
                hello = true;
                if (!event.job.empty()) channel = "proc." + event.job;
                if (event.protocol != kJobEventsProtocol) {
                    protocol_mismatch = true;
                    mismatch_text = "process speaks '" + event.protocol + "', expected '" + kJobEventsProtocol + "'";
                }
                break;
            case JobEventType::Progress:
                context_.setTotal(event.total);
                context_.setDone(event.done);
                if (!event.phase.empty()) context_.setPhase(event.phase);
                if (!event.message.empty()) context_.setMessage(event.message);
                break;
            case JobEventType::Log:
                logLine(channel, event.level, event.message);
                break;
            case JobEventType::Result:
                has_result = true;
                result_path = event.path;
                result_data = event.data;
                break;
            case JobEventType::Error:
                // Rozhoduje prvni fatalni chyba; bez fatalni posledni ohlasena.
                if (!has_fatal_error) {
                    has_error = true;
                    has_fatal_error = event.fatal;
                    error_code = event.code;
                    error_message = event.message;
                }
                logLine(channel, "error", event.code + ": " + event.message);
                break;
            case JobEventType::Text:
                if (!event.text.empty()) logLine(channel, "info", event.text);
                break;
            default:
                break;   // state a ack patri trvalemu procesu; uloha je jen preda dal
        }
        if (on_event_) on_event_(event);
    }

    void onStderrLine(std::string_view line) override {
        last_line_ms = nowMs();
        if (!line.empty()) logLine(channel, "info", std::string(line));
    }

    std::string channel = "proc";
    int64_t     last_line_ms = nowMs();
    bool        hello = false;
    bool        protocol_mismatch = false;
    std::string mismatch_text;
    bool        has_result = false;
    std::string result_path;
    Json        result_data;
    bool        has_error = false;
    bool        has_fatal_error = false;
    std::string error_code;
    std::string error_message;

private:
    tasks::JobContext&                           context_;
    const std::function<void(const JobEvent&)>&  on_event_;
};

}  // namespace

ErrorCode errorCodeFromProtocol(std::string_view code) noexcept {
    if (code == "input_missing" || code == "model_missing") return ErrorCode::NotFound;
    if (code == "input_format" || code == "input_stale" || code == "protocol_mismatch") return ErrorCode::Format;
    if (code == "device_unavailable") return ErrorCode::Unsupported;
    if (code == "cancelled") return ErrorCode::Cancelled;
    return ErrorCode::Internal;
}

tasks::JobResult runProcessJob(const ProcessSpec& spec, tasks::JobContext& context,
                               const std::function<void(const JobEvent&)>& on_event,
                               const ProcessJobOptions& options) {
    ProcessSpec actual = spec;
    // Strop vlaken: podproces dostane tolik vlaken, kolik ma uloha pridelenych od spravce.
    if (actual.thread_limit <= 0) actual.thread_limit = context.threads();
    if (!actual.log_file.empty()) context.setLogPath(actual.log_file);

    Process process;
    const Status started = process.start(actual);
    if (!started.ok()) {
        tasks::JobResult result;
        result.error = started;
        return result;
    }

    JobSink sink(context, on_event);
    const int64_t start_ms = nowMs();
    bool cancel_sent = false;
    bool stalled = false;
    std::string stall_text;

    while (process.pump(&sink, 50)) {
        if (cancel_sent || stalled) continue;       // uz se jen ceka na konec stromu procesu
        const int64_t now = nowMs();
        if (context.cancelled()) {
            cancel_sent = true;
            process.terminate();
        } else if (sink.protocol_mismatch) {
            stalled = true;                         // dal se s procesem nemluvi
            process.terminate();
        } else if (options.hello_timeout_ms > 0 && !sink.hello && now - start_ms > options.hello_timeout_ms) {
            stalled = true;
            stall_text = "process sent no hello within " + std::to_string(options.hello_timeout_ms) + " ms";
            process.terminate();
        } else if (options.silence_timeout_ms > 0 && now - sink.last_line_ms > options.silence_timeout_ms) {
            stalled = true;
            stall_text = "process is stalled: no output for " + std::to_string(options.silence_timeout_ms) + " ms";
            process.terminate();
        }
    }

    const ProcessExit exit = process.exitInfo();
    if (on_event) {
        JobEvent exited;
        exited.type = JobEventType::Exited;
        exited.exit = exit;
        on_event(exited);
    }

    // Poradi rozhodovani: zruseni > limity a zaseknuti > protokol > ohlasena chyba > kod > chybejici vysledek.
    if (cancel_sent) return tasks::cancelledResult();
    if (exit.timed_out) {
        return tasks::failedResult(ErrorCode::Timeout,
                                   "process exceeded the time limit of " + std::to_string(actual.timeout_s) + " s");
    }
    if (sink.protocol_mismatch) return tasks::failedResult(ErrorCode::Format, "protocol_mismatch: " + sink.mismatch_text);
    if (stalled) return tasks::failedResult(ErrorCode::Timeout, stall_text);
    if (sink.has_error) {
        return tasks::failedResult(errorCodeFromProtocol(sink.error_code), sink.error_code + ": " + sink.error_message);
    }
    if (exit.signaled) {
        return tasks::failedResult(ErrorCode::Internal, "process crashed (signal " + std::to_string(exit.code - 128) + ")");
    }
    if (exit.code != kExitOk) {
        return tasks::failedResult(ErrorCode::Internal, "process exited with code " + std::to_string(exit.code));
    }
    if (!sink.has_result) return tasks::failedResult(ErrorCode::Internal, "process finished without a result event");

    tasks::JobResult result;
    result.result_path = sink.result_path;
    if (!sink.result_data.is_null()) result.data_json = encodeLine(sink.result_data);
    return result;
}

}  // namespace ithaca::process
