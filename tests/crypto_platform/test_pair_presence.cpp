// @component crypto_platform-tests
// @purpose   Test vyhodnoceni paru klicu v cipu bez cipu (podvrzene vysledky otevreni): pulka paru = Format, ne NotFound.
// @depends   crypto_platform
#include <doctest.h>

#include "os_store.h"

using namespace ithaca;
using crypto::platform::classifyPairPresence;

namespace {

Status missing() { return makeError(ErrorCode::NotFound, "missing"); }
Status broken() { return makeError(ErrorCode::Device, "chip error"); }
Status unavailable() { return makeError(ErrorCode::Unsupported, "no entitlement"); }

}  // namespace

TEST_CASE("pair_presence: oba klice -> ok, zadny -> NotFound") {
    CHECK(classifyPairPresence(okStatus(), okStatus(), "kind").ok());
    CHECK(classifyPairPresence(missing(), missing(), "kind").code == ErrorCode::NotFound);
}

TEST_CASE("pair_presence: pulka paru -> Format (open() pak nezaklada druhy klic se stejnym jmenem)") {
    const Status sign_only = classifyPairPresence(okStatus(), missing(), "macos_secure_enclave");
    CHECK(sign_only.code == ErrorCode::Format);
    CHECK(sign_only.message.find("partial key pair") != std::string::npos);
    CHECK(classifyPairPresence(missing(), okStatus(), "windows_tpm").code == ErrorCode::Format);
}

TEST_CASE("pair_presence: jina chyba cipu ma prednost pred NotFound") {
    CHECK(classifyPairPresence(broken(), missing(), "kind").code == ErrorCode::Device);
    CHECK(classifyPairPresence(missing(), broken(), "kind").code == ErrorCode::Device);
    CHECK(classifyPairPresence(okStatus(), broken(), "kind").code == ErrorCode::Device);
    CHECK(classifyPairPresence(unavailable(), unavailable(), "kind").code == ErrorCode::Unsupported);
}
