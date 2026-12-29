// @component crypto-tests
// @purpose   Test ithaca::crypto::makeCallbackDeviceKeys (staticka knihovna ithaca::crypto bez ap_c): validace callbacku, podpis, ECDH, deleteStoredKeys a pravidlo arm().
// @depends   crypto
#include <doctest.h>

#include <ithaca/crypto/c_device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/software_device_keys.h>

#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

struct MockStore {
    std::unique_ptr<crypto::SoftwareDeviceKeys> backing;
    int destroy_count = 0;
    int delete_count = 0;
    int32_t sign_rc = AP_OK;
    int32_t agree_rc = AP_OK;
    bool return_zero_secret = false;
    const char* name = "mock_hw";
};

int32_t cbSigningPub(void* ud, uint8_t* out, size_t cap) {
    auto* s = static_cast<MockStore*>(ud);
    if (cap < crypto::kP256PublicKeySize) return AP_INVALID_ARGUMENT;
    const auto pk = s->backing->signingPublicKey();
    std::memcpy(out, pk.data(), pk.size());
    return AP_OK;
}

int32_t cbAgreePub(void* ud, uint8_t* out, size_t cap) {
    auto* s = static_cast<MockStore*>(ud);
    if (cap < crypto::kP256PublicKeySize) return AP_INVALID_ARGUMENT;
    const auto pk = s->backing->keyAgreementPublicKey();
    std::memcpy(out, pk.data(), pk.size());
    return AP_OK;
}

int32_t cbSign(void* ud, const uint8_t* msg, size_t msg_len, uint8_t* out, size_t cap) {
    auto* s = static_cast<MockStore*>(ud);
    if (s->sign_rc != AP_OK) return s->sign_rc;
    if (cap < crypto::kP256SignatureSize) return AP_INVALID_ARGUMENT;
    const auto sig = s->backing->sign(crypto::ByteView(msg, msg_len));
    if (!sig.ok()) return AP_DEVICE;
    std::memcpy(out, sig.value().data(), sig.value().size());
    return AP_OK;
}

int32_t cbAgree(void* ud, const uint8_t* peer, size_t peer_len, uint8_t* out, size_t cap) {
    auto* s = static_cast<MockStore*>(ud);
    if (s->agree_rc != AP_OK) return s->agree_rc;
    if (cap < crypto::kP256SharedSecretSize) return AP_INVALID_ARGUMENT;
    if (s->return_zero_secret) {
        std::memset(out, 0, crypto::kP256SharedSecretSize);
        return AP_OK;
    }
    const auto sec = s->backing->agree(crypto::ByteView(peer, peer_len));
    if (!sec.ok()) return AP_DEVICE;
    std::memcpy(out, sec.value().data(), sec.value().size());
    return AP_OK;
}

const char* cbName(void* ud) { return static_cast<MockStore*>(ud)->name; }
void cbDestroy(void* ud) { ++static_cast<MockStore*>(ud)->destroy_count; }
int32_t cbDelete(void* ud) {
    ++static_cast<MockStore*>(ud)->delete_count;
    return AP_OK;
}

ap_device_keys_callbacks makeCallbacks(MockStore& store) {
    ap_device_keys_callbacks cb{};
    cb.signing_public_key = cbSigningPub;
    cb.agreement_public_key = cbAgreePub;
    cb.sign = cbSign;
    cb.agree = cbAgree;
    cb.key_store_name = cbName;
    cb.user_data = &store;
    cb.destroy = cbDestroy;
    cb.delete_keys = cbDelete;
    return cb;
}

}  // namespace

TEST_CASE("crypto: makeCallbackDeviceKeys validuje vstupy, podepisuje, dela ECDH a cti arm()") {
    std::string store_name;
    std::function<void()> arm;
    CHECK(crypto::makeCallbackDeviceKeys(nullptr, store_name, arm).error().code == ErrorCode::InvalidArgument);

    MockStore store;
    store.backing = crypto::SoftwareDeviceKeys::generate().take();
    ap_device_keys_callbacks cb = makeCallbacks(store);

    // Chybejici povinny callback -> InvalidArgument.
    ap_device_keys_callbacks missing = cb;
    missing.sign = nullptr;
    CHECK(crypto::makeCallbackDeviceKeys(&missing, store_name, arm).error().code == ErrorCode::InvalidArgument);

    // Neozbrojeny adapter: destroy se pri zaniku NEZAVOLA.
    {
        auto res = crypto::makeCallbackDeviceKeys(&cb, store_name, arm);
        REQUIRE(res.ok());
        CHECK(store_name == "mock_hw");
    }
    CHECK(store.destroy_count == 0);

    // Ozbrojeny adapter: destroy se zavola prave jednou pri zaniku.
    {
        auto res = crypto::makeCallbackDeviceKeys(&cb, store_name, arm);
        REQUIRE(res.ok());
        arm();
        const auto keys = res.take();

        CHECK(keys->signingPublicKey() == store.backing->signingPublicKey());
        CHECK(keys->keyAgreementPublicKey() == store.backing->keyAgreementPublicKey());

        const std::vector<uint8_t> msg = {1, 2, 3, 4};
        const auto sig = keys->sign(msg);
        REQUIRE(sig.ok());
        CHECK(crypto::p256Verify(keys->signingPublicKey(), msg, sig.value()).ok());

        const auto peer = crypto::SoftwareDeviceKeys::generate().take();
        const auto s1 = keys->agree(peer->keyAgreementPublicKey());
        const auto s2 = peer->agree(keys->keyAgreementPublicKey());
        REQUIRE(s1.ok());
        REQUIRE(s2.ok());
        CHECK(crypto::constantTimeEqual(s1.value().view(), s2.value().view()));

        // Nulove sdilene tajemstvi musi byt odmitnuto.
        store.return_zero_secret = true;
        CHECK(keys->agree(peer->keyAgreementPublicKey()).error().code == ErrorCode::Device);
        store.return_zero_secret = false;

        CHECK(keys->deleteStoredKeys().ok());
        CHECK(store.delete_count == 1);
    }
    CHECK(store.destroy_count == 1);

    // Vychozi jmeno "external" a Unsupported pri delete_keys == nullptr.
    cb.key_store_name = nullptr;
    cb.delete_keys = nullptr;
    auto anon = crypto::makeCallbackDeviceKeys(&cb, store_name, arm);
    REQUIRE(anon.ok());
    CHECK(store_name == "external");
    CHECK(anon.value()->deleteStoredKeys().code == ErrorCode::Unsupported);
}
