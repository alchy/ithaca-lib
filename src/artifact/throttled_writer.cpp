// @component artifact
// @purpose   ThrottledWriter: zapis artefaktu nejvys jednou za interval, s odlozenim posledniho stavu.
// @depends   log
// @thread    worker
#include <ithaca/artifact/throttled_writer.h>

#include <ithaca/log/log.h>

#include <chrono>
#include <utility>

namespace ithaca::artifact {

namespace {

// Monotonni hodiny systemu v milisekundach.
uint64_t steadyNowMs() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

}  // namespace

ThrottledWriter::ThrottledWriter(io::Vfs& vfs, std::string path, int min_interval_ms, ClockFn clock)
    : vfs_(vfs),
      path_(std::move(path)),
      min_interval_ms_(min_interval_ms > 0 ? static_cast<uint64_t>(min_interval_ms) : 0),
      clock_(clock ? std::move(clock) : ClockFn(steadyNowMs)) {}

ThrottledWriter::~ThrottledWriter() {
    if (pending_) {
        LOG_WARN("artifact", "ThrottledWriter for %s destroyed with an unwritten state (call flush or flushFinal)", path_.c_str());
    }
}

bool ThrottledWriter::due() const {
    if (!written_once_) return true;
    return clock_() - last_write_ms_ >= min_interval_ms_;
}

Status ThrottledWriter::writeNow(const MakeFn& make, State status) {
    Header header;
    std::vector<Attachment> attachments;
    const Status made = make(header, attachments);
    if (!made.ok()) return made;
    header.status = status;
    Result<Header> written = write(vfs_, path_, std::move(header), attachments);
    if (!written.ok()) return written.error();
    written_once_ = true;
    last_write_ms_ = clock_();
    last_header_ = written.take();
    revision_ = last_header_.revision;
    ++write_count_;
    return okStatus();
}

Status ThrottledWriter::offer(const MakeFn& make) {
    if (!make) return makeError(ErrorCode::InvalidArgument, "ThrottledWriter::offer needs a make function");
    pending_ = make;   // novy stav nahradi drive odlozeny
    return tick();
}

Status ThrottledWriter::tick() {
    if (!pending_ || !due()) return okStatus();
    return flush();
}

Status ThrottledWriter::flush() {
    if (!pending_) return okStatus();
    // Pri chybe zustava stav odlozeny: sluzba chybu uvidi a dalsi tick() to zkusi znovu.
    const Status status = writeNow(pending_, State::Draft);
    if (status.ok()) pending_ = nullptr;
    return status;
}

Status ThrottledWriter::flushFinal(const MakeFn& make) {
    if (!make) return makeError(ErrorCode::InvalidArgument, "ThrottledWriter::flushFinal needs a make function");
    pending_ = nullptr;   // konecny stav nahrazuje vse odlozene
    return writeNow(make, State::Final);
}

}  // namespace ithaca::artifact
