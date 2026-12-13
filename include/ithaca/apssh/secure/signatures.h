// @component apssh_secure
// @purpose   Podpisy s kontextem vrstvy L2: vstup podpisu handshaku a podpis dohodoveho klice (apssh-ka/1).
// @depends   core, crypto
// @thread    any
//
// Kazdy podpis zacina kontextem, takze stejny klic nikdy nepodepise stejne bajty pro dva ucely
// (apssh-protocol.md, kap. 3):
//   handshake obalu relay   "apssh/1 relay" || 0x00 || role || 0x00 || h      (51 B)
//   handshake apssh obalu   "apssh/1 e2e"   || 0x00 || role || 0x00 || h      (49 B)
//   key_agreement_signature "apssh-ka/1" || device_id || key_agreement_key    (107 B)
// Podpisy se jen overuji, nikdy neporovnavaji ani nehashuji (cip podepisuje nahodne).
// Vlakno: libovolne mimo RT.
#pragma once

#include <ithaca/apssh/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>

#include <cstdint>
#include <vector>

namespace ithaca::apssh::secure {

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

}  // namespace ithaca::apssh::secure
