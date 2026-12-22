// @component third_party-tests
// @purpose   Test konfigurace mbedTLS (ithaca_mbedtls_config.h): uloziste klicu PSA unese vic nez 32 soucasnych klicu (MBEDTLS_PSA_KEY_STORE_DYNAMIC).
// @depends   -
//
// Proc: bez MBEDTLS_PSA_KEY_STORE_DYNAMIC ma proces pevnou tabulku MBEDTLS_PSA_KEY_SLOT_COUNT (32) klicu
// PSA. Kazde otevrene spojeni TLS 1.3 v ni drzi klice zaznamove vrstvy, takze nekolik desitek
// soubeznych spojeni tabulku vycerpa a dalsi handshake skonci MBEDTLS_ERR_SSL_ALLOC_FAILED.
// Test drzi naraz 96 klicu (trojnasobek stropu) a pak je vsechny uvolni.
#include <doctest.h>

#include <psa/crypto.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

TEST_CASE("mbedtls: uloziste klicu PSA drzi naraz vic nez 32 klicu") {
    REQUIRE(psa_crypto_init() == PSA_SUCCESS);
    constexpr int kKeys = 96;
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_bits(&attributes, 256);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    std::array<uint8_t, 32>   material{};
    std::vector<psa_key_id_t> held;
    psa_status_t              failed = PSA_SUCCESS;
    for (int i = 0; i < kKeys; ++i) {
        material[0] = static_cast<uint8_t>(i);
        psa_key_id_t id = 0;
        const psa_status_t status = psa_import_key(&attributes, material.data(), material.size(), &id);
        if (status != PSA_SUCCESS) {
            failed = status;
            break;
        }
        held.push_back(id);
    }
    for (psa_key_id_t id : held) CHECK(psa_destroy_key(id) == PSA_SUCCESS);
    // Pevna tabulka by skoncila na 33. klici s PSA_ERROR_INSUFFICIENT_MEMORY.
    CHECK(failed == PSA_SUCCESS);
    CHECK(held.size() == static_cast<std::size_t>(kKeys));
}
