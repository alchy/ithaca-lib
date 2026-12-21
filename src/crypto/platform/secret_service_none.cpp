// @component crypto_platform
// @purpose   SecretService bez trezoru (preklad bez libsecret-1): kazda operace vraci Unsupported, takze Linux pouzije souborovou zalohu "linux_file".
// @depends   core, crypto
// @thread    any
#include "secret_service.h"

namespace ithaca::crypto::platform {

namespace {

Error unsupported() {
    return makeError(ErrorCode::Unsupported, "linux_keyring: built without libsecret (Secret Service not available)");
}

class NoSecretService final : public SecretService {
public:
    Status              probe() override { return unsupported(); }
    Status              store(const SecretAttributes&, std::string_view, ByteView) override { return unsupported(); }
    Result<SecretBytes> lookup(const SecretAttributes&) override { return unsupported(); }
    Status              clear(const SecretAttributes&) override { return unsupported(); }
};

}  // namespace

std::shared_ptr<SecretService> systemSecretService() { return std::make_shared<NoSecretService>(); }

const char* secretServiceImplementationName() noexcept { return "none"; }

}  // namespace ithaca::crypto::platform
