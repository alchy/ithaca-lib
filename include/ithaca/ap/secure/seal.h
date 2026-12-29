// @component ap_secure
// @purpose   Zapeceteni dat pro jedno zarizeni (offline schranka): jednorazovy P-256 + dohodovy klic prijemce, HKDF-SHA256, AES-256-GCM s pridruzenymi daty.
// @depends   core, crypto
// @thread    any
//
// ap-protocol.md, kap. 8.1:
//   Z      = ECDH(e, key_agreement_key prijemce)
//   info   = "ap-seal/1" || L(device_id prijemce) || L(E) || L(key_agreement_key)
//   klic   = HKDF-SHA256(sul prazdna, Z, info, 32 B)
//   vystup = 0x01 || E (65 B) || AES-256-GCM(klic, nonce = 12 nul, AAD = associated_data, data) || znacka (16 B)
// Pro kazde zapeceteni novy jednorazovy par e/E, proto je nonce pevny. Velikost vystupu je vzdy
// presne velikost dat + kSealToDeviceOverheadBytes (aplikace z toho pocita limity schranky).
//
// Rozdil proti wrapSecret (kap. 8): data libovolne delky vcetne prazdnych (az 16 MiB), pridruzena
// data od volajiciho (napr. id odesilatele a prijemce - relay je nemuze zamenit) a vlastni
// oddeleni domen "ap-seal/1". Zapeceteni nerika, kdo ho vyrobil - odesilatele musi overit obsah
// (napr. podpis uvnitr dat); bez dopredne bezpecnosti u prijemce (klic prijemce je dlouhodoby).
// Vlakno: libovolne mimo RT (ECDH v cipu smi blokovat).
#pragma once

#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ithaca::ap::secure {

// Prvni bajt vystupu: verze tvaru. Jina hodnota se pri otevreni odmitne.
inline constexpr uint8_t kSealToDeviceVersion = 1;
// Rezie zapeceteni: verze (1 B) + jednorazovy verejny klic (65 B) + znacka AES-GCM (16 B) = 82 B.
// velikost(sealToDevice(x)) == velikost(x) + kSealToDeviceOverheadBytes pro kazde x.
inline constexpr size_t kSealToDeviceOverheadBytes = 1 + crypto::kP256PublicKeySize + crypto::kAeadTagSize;
static_assert(kSealToDeviceOverheadBytes == 82, "tvar zapeceteni je zmrazeny (limity schranky)");
// Nejvetsi zapecetitelna data (pojistka proti nechtenym obrim alokacim).
inline constexpr size_t kSealToDeviceMaxPlaintextBytes = 16u * 1024u * 1024u;

// Zapeceti data pro zarizeni s danym id a dohodovym klicem. `associated_data` se nesifruje, ale
// je chranena znackou: prijemce musi predat presne stejne bajty. Nahoda z portu da jednorazovy
// klic (nullptr = system).
// POZOR: volajici musi mit overeny key_agreement_signature prijemce pro jeho ucet
// (verifyKeyAgreementSignatureForAccount).
// Chyba: InvalidArgument (data nad kSealToDeviceMaxPlaintextBytes, dohodovy klic neni platny bod),
// Internal.
Result<std::vector<uint8_t>> sealToDevice(ByteView plaintext, ByteView associated_data, const DeviceId& recipient_device_id,
                                          const crypto::P256PublicKey& recipient_key_agreement_key,
                                          RandomSource* random = nullptr);

// Otevre zapeceteni dohodovym klicem tohoto zarizeni (port cipu); device_id prijemce = otisk jeho
// podpisoveho klice. Otevrena data vraci jako SecretBytes.
// Chyba: InvalidArgument (vstup kratsi nez rezie nebo delsi nez mez), Format (neznama verze),
// VerificationFailed (neplatna znacka, jina pridruzena data, jiny prijemce nebo jednorazovy klic
// neni platny bod - nic se nevyda), Device, Internal.
Result<crypto::SecretBytes> openFromDevice(ByteView sealed, ByteView associated_data, crypto::DeviceKeys& device_keys);

}  // namespace ithaca::ap::secure
