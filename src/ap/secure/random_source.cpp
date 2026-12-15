// @component apssh_secure
// @purpose   Implementace zdroju nahody: system (crypto::randomBytes) a pevna fronta pro testy.
// @depends   crypto
// @thread    any
#include <ithaca/apssh/secure/random_source.h>

#include <ithaca/crypto/random.h>

#include <algorithm>

namespace ithaca::apssh::secure {

namespace {

class SystemRandomSource final : public RandomSource {
public:
    Status fill(std::span<uint8_t> output) override { return crypto::randomBytes(output); }
};

}  // namespace

RandomSource& systemRandomSource() {
    static SystemRandomSource source;   // bez stavu; inicializace je vlaknove bezpecna
    return source;
}

void QueuedRandomSource::push(crypto::ByteView bytes) { queue_.insert(queue_.end(), bytes.begin(), bytes.end()); }

Status QueuedRandomSource::fill(std::span<uint8_t> output) {
    if (output.size() > remaining()) return makeError(ErrorCode::Internal, "queued random source is exhausted");
    std::copy_n(queue_.begin() + static_cast<std::ptrdiff_t>(position_), output.size(), output.begin());
    position_ += output.size();
    return okStatus();
}

}  // namespace ithaca::apssh::secure
