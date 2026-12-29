// @component crypto
// @purpose   C11 vtable ap_device_keys_callbacks a C++ tovarna makeCallbackDeviceKeys ve staticke knihovne ithaca::crypto (bez zavislosti na sdilene vrstve ap_c).
// @depends   core
// @thread    any
//
// Tvar struktury ap_device_keys_callbacks je TOTOZNY s <ithaca/ap/ap_c.h>: obe hlavicky smi byt
// v jednom prekladu (v C11 i C++) v libovolnem poradi diky sdilene strazi
// ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED.
//
// Aplikace s vlastni sdilenou knihovnou, ktera nechce linkovat objektovy cil ithaca::ap_c
// (a na Windows tak nechtene exportovat symboly ap_*), muze pouzit primo
// ithaca::crypto::makeCallbackDeviceKeys ze statickeho cile ithaca::crypto.
#ifndef ITHACA_CRYPTO_C_DEVICE_KEYS_H
#define ITHACA_CRYPTO_C_DEVICE_KEYS_H

#include <ithaca/core/c_buffer.h>

#include <stddef.h>
#include <stdint.h>

#ifndef ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED
#define ITHACA_AP_DEVICE_KEYS_CALLBACKS_DEFINED 1
// Vtable pro vnejsi/hardwarove uloziste klicu zarizeni (Android Keystore, Apple Secure Enclave,
// Windows TPM 2.0 aj.). Vsechny 4 krypto callbacky jsou povinne; key_store_name, destroy a
// delete_keys jsou nepovinne (NULL = vychozi "external", bez uvolneni, resp. AP_UNSUPPORTED).
// destroy(user_data) se vola prave jednou pri zaniku vytvoreneho objektu (nevola se, pokud vytvoreni selze).
typedef struct ap_device_keys_callbacks {
    // Verejny podpisovy klic P-256 (65 B SEC1 uncompressed). Vraci AP_OK (0) pri uspechu.
    int32_t (*signing_public_key)(void* user_data, uint8_t* out_key, size_t out_capacity);
    // Verejny dohodovy klic P-256 (65 B SEC1 uncompressed). Vraci AP_OK (0) pri uspechu.
    int32_t (*agreement_public_key)(void* user_data, uint8_t* out_key, size_t out_capacity);
    // Podpis ECDSA-P256-SHA256 (surovy r || s, 64 B). Vraci AP_OK (0) pri uspechu.
    int32_t (*sign)(void* user_data, const uint8_t* message, size_t message_size, uint8_t* out_sig, size_t out_capacity);
    // ECDH dohodovym klicem (peer_public_key 65 B SEC1 -> 32 B souradnice X). Vraci AP_OK (0) pri uspechu.
    int32_t (*agree)(void* user_data, const uint8_t* peer_public_key, size_t peer_key_size, uint8_t* out_secret,
                     size_t out_capacity);
    // Volitelne jmeno uloziste (UTF-8, napr. "secure_enclave", "tpm", "keystore"); NULL = "external".
    const char* (*key_store_name)(void* user_data);
    void* user_data;
    // Volitelny destruktor zavolany pri uvolneni adapteru; smi byt NULL.
    void (*destroy)(void* user_data);
    // Volitelne smazani klicu ve vnejsim/HW ulozisti; NULL = AP_UNSUPPORTED.
    int32_t (*delete_keys)(void* user_data);
} ap_device_keys_callbacks;
#endif

#ifdef __cplusplus

#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>

#include <functional>
#include <memory>
#include <string>

namespace ithaca::crypto {

// Adapter crypto::DeviceKeys nad C tabulkou ap_device_keys_callbacks (HW uloziste: Keystore,
// Secure Enclave, TPM). Hned zavola signing_public_key a agreement_public_key a overi body P-256;
// `out_key_store_name` = jmeno z key_store_name, jinak "external".
//
// Adapter je pri vzniku NEOZBROJENY: callbacks->destroy(user_data) se pri jeho zaniku zavola jen
// tehdy, kdyz volajici predtim zavolal `out_arm()` (typicky az po uspesnem otevreni profilu/zarizeni).
// Kdyz otevreni selze driv, destroy se nezavola a user_data uklidi volajici.
//
// Tabulka se kopiruje; podpis se normalizuje na low-S, nulove sdilene tajemstvi se odmita a
// docasne citlive buffery se nuluji pres secureZero.
// Chyba: InvalidArgument (NULL, chybi povinny callback, neplatny verejny klic), Device (callback
// vratil chybu). Vlakno: libovolne; adapter smi volat vice vlaken, pokud to snese user_data.
Result<std::shared_ptr<DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks,
                                                           std::string& out_key_store_name,
                                                           std::function<void()>& out_arm);

}  // namespace ithaca::crypto

#endif  // __cplusplus

#endif  // ITHACA_CRYPTO_C_DEVICE_KEYS_H
