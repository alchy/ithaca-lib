// @component ap_secure
// @purpose   Obaleni tajemstvi pro jedno zarizeni (jednorazovy P-256 + dohodovy klic, HKDF-SHA256, AES-256-GCM) a obaleny uzivatelsky klic.
// @depends   core, crypto
// @thread    any
//
// ap-protocol.md, kap. 8:
//   Z      = ECDH(e, key_agreement_key prijemce)
//   info   = "ap-wrap/1" || L(user_id) || L(device_id prijemce) || L(ucel) || L(E) || L(key_agreement_key)
//   klic   = HKDF-SHA256(sul prazdna, Z, info, 32 B)
//   vystup = E (65 B) || AES-256-GCM(klic, nonce = 12 nul, AAD prazdna, tajemstvi) || znacka (16 B)
// Klic se pouzije prave jednou (novy jednorazovy par pro kazde obaleni), proto je nonce pevny.
//
// Obal nerika, kdo ho vyrobil. Uzivatelsky klic se proto rozbaluje JEN funkci unwrapUserKey,
// ktera po rozbaleni povinne overi, ze verejny klic k rozbalenemu skalaru je user_public_key,
// ktery zarizeni zna (z parovaciho kodu). Obaluje se JEN na dohodovy klic, jehoz
// key_agreement_signature plati pro ucet (ap-ka/2; wrapUserKey s realm to overi sam).
// Vlakno: libovolne mimo RT (ECDH v cipu smi blokovat).
#pragma once

#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ithaca::ap::secure {

// Meze obalu (schema wrapped_secret): 82 .. 4096 B, tj. tajemstvi 1 .. 4015 B.
inline constexpr size_t kWrapOverhead = crypto::kP256PublicKeySize + 16;
inline constexpr size_t kWrappedSecretMaxSize = 4096;
// Obaleny uzivatelsky klic (skalar 32 B): 113 B. Tvar souboru ap.user_key.wrapped i pole wrapped_user_key.
inline constexpr size_t kWrappedUserKeySize = kWrapOverhead + crypto::kP256PrivateKeySize;
// Ucel obaleni uzivatelskeho klice.
inline constexpr std::string_view kWrapPurposeUserKey = "user-key";

// Obali tajemstvi pro zarizeni s danym id a dohodovym klicem. Ucel: text [a-z0-9./-], 1-64 znaku;
// user_id ASCII. Nahoda z portu da jednorazovy klic (nullptr = system).
// POZOR: volajici musi mit overeny key_agreement_signature prijemce pro ucet
// (verifyKeyAgreementSignatureForAccount).
// Chyba: InvalidArgument (prazdne nebo prilis dlouhe tajemstvi, spatny ucel nebo user_id,
// dohodovy klic neni platny bod), Internal.
Result<std::vector<uint8_t>> wrapSecret(ByteView secret, std::string_view user_id, const DeviceId& recipient_device_id,
                                        std::string_view purpose, const crypto::P256PublicKey& key_agreement_key,
                                        RandomSource* random = nullptr);

// Rozbali tajemstvi dohodovym klicem tohoto zarizeni (port cipu); device_id prijemce = otisk
// jeho podpisoveho klice. Chyba: VerificationFailed (neplatna znacka nebo jednorazovy klic neni
// platny bod - obal se zahodi), InvalidArgument (delka obalu, ucel, user_id), Device, Internal.
Result<crypto::SecretBytes> unwrapSecret(ByteView wrapped, std::string_view user_id, std::string_view purpose,
                                         crypto::DeviceKeys& device_keys);

// Obali soukromy uzivatelsky klic (skalar 32 B) pro zarizeni uctu (realm, user_id); predtim overi jeho
// key_agreement_signature pro tento ucet (ap-ka/2, verifyKeyAgreementSignatureForAccount). Vystup ma
// 113 B. Chyba: VerificationFailed (podpis neplati, i podpis bez uctu ap-ka/1 nebo pro jiny ucet - nic
// se neobali), InvalidArgument (delka klice, tvar realm nebo user_id), Internal.
Result<std::vector<uint8_t>> wrapUserKey(ByteView user_private_key, std::string_view realm, std::string_view user_id,
                                         const crypto::P256PublicKey& recipient_signing_key,
                                         const crypto::P256PublicKey& recipient_key_agreement_key,
                                         const crypto::P256Signature& recipient_key_agreement_signature,
                                         RandomSource* random = nullptr);

// ZASTARALE (bez realm): podpis bez uctu uz neplati, proto vraci vzdy VerificationFailed a nic
// neobali. Pouzijte pretizeni s realm.
Result<std::vector<uint8_t>> wrapUserKey(ByteView user_private_key, std::string_view user_id,
                                         const crypto::P256PublicKey& recipient_signing_key,
                                         const crypto::P256PublicKey& recipient_key_agreement_key,
                                         const crypto::P256Signature& recipient_key_agreement_signature,
                                         RandomSource* random = nullptr);

// Rozbali uzivatelsky klic a POVINNE overi, ze jeho verejna cast je `expected_user_public_key`.
// Chyba: VerificationFailed (obal nejde otevrit, nebo klic neodpovida - vse se zahodi),
// InvalidArgument (obal nema 113 B), Device, Internal.
Result<crypto::SecretBytes> unwrapUserKey(ByteView wrapped_user_key, std::string_view user_id,
                                          crypto::DeviceKeys& device_keys,
                                          const crypto::P256PublicKey& expected_user_public_key);

}  // namespace ithaca::ap::secure
