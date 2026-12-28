// @component ap_secure
// @purpose   Podpisy s kontextem vrstvy L2: vstup podpisu handshaku, podpis dohodoveho klice vazany na ucet (ap-ka/2, starsi ap-ka/1) a podpis uctu pri pridani zarizeni (ap-add-account/1).
// @depends   core, crypto
// @thread    any
//
// Kazdy podpis zacina kontextem, takze stejny klic nikdy nepodepise stejne bajty pro dva ucely
// (ap-protocol.md, kap. 3):
//   handshake obalu relay   "ap/1 relay" || 0x00 || role || 0x00 || h      (51 B)
//   handshake ap obalu   "ap/1 e2e"   || 0x00 || role || 0x00 || h      (49 B)
//   key_agreement_signature "ap-ka/1" || device_id || key_agreement_key    (104 B, zastarale)
//   key_agreement_signature "ap-ka/2" || device_id || key_agreement_key || L(realm) || L(user_id)
//   podpis uctu pri pridani "ap-add-account/1" || pairing_id || nonce_a || nonce_b || signing_key
//                           || key_agreement_key || L(realm) || L(user_id)
// L(x) = delka 2 B big-endian || bajty x. Klice jsou SEC1 nekomprimovane (65 B), device_id 32 B,
// pairing_id 16 B, nonce 32 B. Uzivatelsky klic podepisuje jen dva kontexty: "ap-list/1" (seznam
// zarizeni, identity/device_list.h) a "ap-add-account/1"; zadny neni predponou druheho.
// Podpisy se jen overuji, nikdy neporovnavaji ani nehashuji (cip podepisuje nahodne).
// Vlakno: libovolne mimo RT.
#pragma once

#include <ithaca/ap/secure/pairing.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>

#include <cstdint>
#include <string_view>
#include <vector>

namespace ithaca::ap::secure {

// Presne bajty, ktere se podepisuji v handshaku daneho obalu a role. Chybu nehlasi.
std::vector<uint8_t> handshakeSignatureInput(Envelope envelope, HandshakeRole role, const HandshakeHash& handshake_hash);

// Presne bajty podpisu dohodoveho klice. Chybu nehlasi.
std::vector<uint8_t> keyAgreementSignatureInput(const DeviceId& device_id, const crypto::P256PublicKey& key_agreement_key);

// Podepise dohodovy klic zarizeni jeho podpisovym klicem (dela nove zarizeni pri registraci a
// pridani). Chyba: Device, Internal.
Result<crypto::P256Signature> signKeyAgreementKey(crypto::DeviceKeys& device_keys);

// Overi key_agreement_signature: podpis klicem `signing_key` nad dohodovym klicem a device_id =
// otisk `signing_key`. Chyba: VerificationFailed (podpis neplati), InvalidArgument (klic neni
// platny bod P-256), Internal.
Status verifyKeyAgreementSignature(const crypto::P256PublicKey& signing_key,
                                   const crypto::P256PublicKey& key_agreement_key,
                                   const crypto::P256Signature& key_agreement_signature);


// --- ap-ka/2: podpis dohodoveho klice vazany na ucet -------------------------------------------
// Podpis rika "tento dohodovy klic patri zarizeni device_id v uctu (realm, user_id)". Zaznam
// podepsany pro jiny ucet tak v seznamu zarizeni neprojde.
// realm: [a-z][a-z0-9-]{0,31}; user_id: "u_" + 32 hex malymi pismeny (jako v seznamu zarizeni).

// Presne bajty podpisu ap-ka/2. Chyba: InvalidArgument (realm nebo user_id nesplnuje format).
Result<std::vector<uint8_t>> keyAgreementSignatureInputForAccount(const DeviceId& device_id,
                                                                  const crypto::P256PublicKey& key_agreement_key,
                                                                  std::string_view realm, std::string_view user_id);
// Podepise dohodovy klic zarizeni pro ucet (realm, user_id) jeho podpisovym klicem.
// Chyba: InvalidArgument (realm, user_id), Device, Internal.
Result<crypto::P256Signature> signKeyAgreementKeyForAccount(crypto::DeviceKeys& device_keys, std::string_view realm,
                                                            std::string_view user_id);
// Overi ap-ka/2: podpis klicem `signing_key` nad dohodovym klicem, device_id = otisk `signing_key`
// a uctem (realm, user_id). Chyba: VerificationFailed (podpis neplati, i podpis ap-ka/1 nebo pro
// jiny ucet), InvalidArgument (klic neni bod P-256, realm nebo user_id nesplnuje format), Internal.
Status verifyKeyAgreementSignatureForAccount(const crypto::P256PublicKey& signing_key,
                                             const crypto::P256PublicKey& key_agreement_key, std::string_view realm,
                                             std::string_view user_id,
                                             const crypto::P256Signature& key_agreement_signature);

// --- ap-add-account/1: ucet pro nove zarizeni pri parovani -------------------------------------
// Zarizeni A (uz v uctu) po potvrzenem SAS podepise uzivatelskym klicem, ktery ucet nove zarizeni
// B ma. B vstup sestavi z VLASTNIHO stavu parovani (pairing_id, nonce_a z vyzvy, nonce_b, sve
// klice); ze zpravy bere jen realm a user_id. Overuje klicem uzivatele, ktery vstoupil do SAS,
// a teprve pak podepise ap-ka/2.

// Udaje parovani, na ktere se podpis vaze.
struct AddAccountBinding {
    PairingId pairing_id{};
    PairingNonce nonce_a{};
    PairingNonce nonce_b{};
    crypto::P256PublicKey signing_key{};         // noveho zarizeni B
    crypto::P256PublicKey key_agreement_key{};   // noveho zarizeni B
};

// Presne bajty podpisu ap-add-account/1. Chyba: InvalidArgument (realm, user_id).
Result<std::vector<uint8_t>> addAccountSignatureInput(const AddAccountBinding& binding, std::string_view realm,
                                                      std::string_view user_id);
// Podepise ucet pro nove zarizeni soukromym klicem uzivatele (32 B skalar).
// Chyba: InvalidArgument (realm, user_id, klic), Internal.
Result<crypto::P256Signature> signAddAccount(ByteView user_private_key, const AddAccountBinding& binding,
                                             std::string_view realm, std::string_view user_id);
// Overi podpis ap-add-account/1 verejnym klicem uzivatele. Chyba: VerificationFailed (podpis
// neplati), InvalidArgument (klic neni bod P-256, realm, user_id), Internal.
Status verifyAddAccount(const crypto::P256PublicKey& user_public_key, const AddAccountBinding& binding,
                        std::string_view realm, std::string_view user_id, const crypto::P256Signature& signature);

}  // namespace ithaca::ap::secure
