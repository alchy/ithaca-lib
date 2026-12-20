// @component ap_c-tests
// @purpose   Test verejneho c_extension::makeCallbackDeviceKeys: povinna zpetna volani, chyby, podpis a dohoda klicem z tabulky C, jmeno uloziste a pravidlo ozbrojeni (destroy jen po out_arm, prave jednou).
// @depends   crypto, ap_c
#include <doctest.h>

#include <ithaca/ap/ap_c_extension.h>
#include <ithaca/crypto/p256.h>

#include "../../../src/ap/c_api/c_api_support.h"

#include <cstring>
#include <functional>
#include <atomic>
#include <memory>
#include <thread>
#include <string>

using namespace ithaca;
using ap::c_extension::makeCallbackDeviceKeys;

namespace {

// Falesne HW uloziste: skutecne klice P-256 v pameti, pocitadla volani.
struct FakeHardware {
    crypto::P256KeyPair signing = crypto::p256GenerateKeyPair().take();
    crypto::P256KeyPair agreement = crypto::p256GenerateKeyPair().take();
    int                 destroyed = 0;
    bool                fail_public_key = false;
    const char*         store_name = "fake_hsm";
};

ap_device_keys_callbacks callbacksFor(FakeHardware& hardware) {
    ap_device_keys_callbacks callbacks{};
    callbacks.signing_public_key = [](void* context, uint8_t* out, size_t capacity) -> int32_t {
        auto* fake = static_cast<FakeHardware*>(context);
        if (fake->fail_public_key) return AP_DEVICE;
        if (capacity < fake->signing.public_key.size()) return AP_INVALID_ARGUMENT;
        std::memcpy(out, fake->signing.public_key.data(), fake->signing.public_key.size());
        return AP_OK;
    };
    callbacks.agreement_public_key = [](void* context, uint8_t* out, size_t capacity) -> int32_t {
        auto* fake = static_cast<FakeHardware*>(context);
        if (capacity < fake->agreement.public_key.size()) return AP_INVALID_ARGUMENT;
        std::memcpy(out, fake->agreement.public_key.data(), fake->agreement.public_key.size());
        return AP_OK;
    };
    callbacks.sign = [](void* context, const uint8_t* message, size_t size, uint8_t* out, size_t capacity) -> int32_t {
        auto* fake = static_cast<FakeHardware*>(context);
        Result<crypto::P256Signature> signature = crypto::p256Sign(fake->signing.private_key.view(), crypto::ByteView(message, size));
        if (!signature.ok() || capacity < signature.value().size()) return AP_DEVICE;
        std::memcpy(out, signature.value().data(), signature.value().size());
        return AP_OK;
    };
    callbacks.agree = [](void* context, const uint8_t* peer, size_t size, uint8_t* out, size_t capacity) -> int32_t {
        auto* fake = static_cast<FakeHardware*>(context);
        Result<crypto::SecretBytes> secret = crypto::p256SharedSecret(fake->agreement.private_key.view(), crypto::ByteView(peer, size));
        if (!secret.ok() || capacity < secret.value().size()) return AP_DEVICE;
        std::memcpy(out, secret.value().view().data(), secret.value().size());
        return AP_OK;
    };
    callbacks.key_store_name = [](void* context) -> const char* { return static_cast<FakeHardware*>(context)->store_name; };
    callbacks.user_data = &hardware;
    callbacks.destroy = [](void* context) { ++static_cast<FakeHardware*>(context)->destroyed; };
    return callbacks;
}

}  // namespace

TEST_CASE("c_extension: makeCallbackDeviceKeys odmitne NULL a chybejici povinna volani") {
    std::string           store_name = "unchanged";
    std::function<void()> arm;
    auto none = makeCallbackDeviceKeys(nullptr, store_name, arm);
    REQUIRE(!none.ok());
    CHECK(none.error().code == ErrorCode::InvalidArgument);

    FakeHardware             hardware;
    ap_device_keys_callbacks callbacks = callbacksFor(hardware);
    callbacks.sign = nullptr;
    auto missing = makeCallbackDeviceKeys(&callbacks, store_name, arm);
    REQUIRE(!missing.ok());
    CHECK(missing.error().code == ErrorCode::InvalidArgument);
    CHECK(hardware.destroyed == 0);
}

TEST_CASE("c_extension: selhani zpetneho volani = Device a destroy se nevola") {
    FakeHardware hardware;
    hardware.fail_public_key = true;
    const ap_device_keys_callbacks callbacks = callbacksFor(hardware);
    std::string                    store_name;
    std::function<void()>          arm;
    auto failed = makeCallbackDeviceKeys(&callbacks, store_name, arm);
    REQUIRE(!failed.ok());
    CHECK(failed.error().code == ErrorCode::Device);
    CHECK(hardware.destroyed == 0);
}

TEST_CASE("c_extension: adapter podepisuje a dohaduje klici z tabulky; destroy jen po out_arm, prave jednou") {
    FakeHardware hardware;
    const ap_device_keys_callbacks callbacks = callbacksFor(hardware);

    SUBCASE("neozbrojeny adapter destroy nevola") {
        std::string           store_name;
        std::function<void()> arm;
        auto keys = makeCallbackDeviceKeys(&callbacks, store_name, arm);
        REQUIRE(keys.ok());
        CHECK(store_name == "fake_hsm");
        CHECK(static_cast<bool>(arm));
        keys = makeError(ErrorCode::Cancelled, "drop");   // adapter zanikne bez arm()
        CHECK(hardware.destroyed == 0);
    }

    SUBCASE("ozbrojeny adapter: podpis, dohoda, jeden destroy") {
        std::string           store_name;
        std::function<void()> arm;
        Result<std::shared_ptr<crypto::DeviceKeys>> created = makeCallbackDeviceKeys(&callbacks, store_name, arm);
        REQUIRE(created.ok());
        std::shared_ptr<crypto::DeviceKeys> keys = created.take();
        CHECK(keys->signingPublicKey() == hardware.signing.public_key);
        CHECK(keys->keyAgreementPublicKey() == hardware.agreement.public_key);

        const std::string message = "ap-test message";
        const crypto::ByteView message_view(reinterpret_cast<const uint8_t*>(message.data()), message.size());
        Result<crypto::P256Signature> signature = keys->sign(message_view);
        REQUIRE(signature.ok());
        CHECK(crypto::p256Verify(hardware.signing.public_key, message_view, signature.value()).ok());

        const crypto::P256KeyPair peer = crypto::p256GenerateKeyPair().take();
        Result<crypto::SecretBytes> ours = keys->agree(peer.public_key);
        REQUIRE(ours.ok());
        Result<crypto::SecretBytes> theirs = crypto::p256SharedSecret(peer.private_key.view(), hardware.agreement.public_key);
        REQUIRE(theirs.ok());
        REQUIRE(ours.value().size() == theirs.value().size());
        CHECK(std::memcmp(ours.value().view().data(), theirs.value().view().data(), ours.value().size()) == 0);

        arm();
        CHECK(hardware.destroyed == 0);   // destroy az pri zaniku
        keys.reset();
        arm = nullptr;                    // arm drzi adapter taky
        CHECK(hardware.destroyed == 1);
    }

    SUBCASE("bez key_store_name je jmeno external") {
        ap_device_keys_callbacks anonymous = callbacks;
        anonymous.key_store_name = nullptr;
        std::string           store_name;
        std::function<void()> arm;
        REQUIRE(makeCallbackDeviceKeys(&anonymous, store_name, arm).ok());
        CHECK(store_name == "external");
    }
}

TEST_CASE("ap_c GD2-9: wake z jineho vlakna soubezne s free nesaha na uvolnenou relaci (TSan)") {
    namespace c_api = ithaca::ap::c_api;
    for (int round = 0; round < 50; ++round) {
        auto* target = new std::vector<int>(1, 0);   // stoji za handle relace
        c_api::registerWakeTarget(target);
        std::atomic<bool> running{false};
        std::atomic<int>  woken{0};
        std::thread waker([&] {
            running = true;
            for (int index = 0; index < 2000; ++index) {
                if (c_api::wakeIfLive(target, [target] { ++(*target)[0]; })) ++woken;
            }
        });
        while (!running) std::this_thread::yield();
        c_api::unregisterWakeTarget(target);   // jako *_free: od ted wake handle nedereferencuje
        delete target;
        waker.join();
        CHECK_FALSE(c_api::wakeIfLive(target, [] { FAIL("wake po free"); }));
        CHECK(woken.load() <= 2000);
    }
}
