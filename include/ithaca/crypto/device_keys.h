// @component crypto
// @purpose   Port identity zarizeni DeviceKeys ("cip"): podpisovy a dohodovy klic P-256, soukrome klice nevychazeji.
// @depends   core
// @thread    any
//
// Zarizeni ma dva klice P-256 (docs/ap/design.md, A6):
//   podpisovy  = identita zarizeni (id a otisk, podpisy handshaku),
//   dohodovy   = jen k odemceni tajemstvi zamcenych pro toto zarizeni (ECDH).
// Port je vse, co vrstvy nad nim o cipu vedi. Implementace: SoftwareDeviceKeys (klice v pameti,
// testy a M1a); skutecny cip (TPM / CNG, Secure Enclave) prijde pozdeji za stejny port.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

namespace ithaca::crypto {

// Vlakno: jedna instance se vola z jednoho vlakna (implementace nemusi byt soubezne bezpecna);
// volani smi blokovat (skutecny cip odpovida desitky milisekund) - nikdy z RT ani z GUI vlakna.
class DeviceKeys {
public:
    virtual ~DeviceKeys() = default;

    // Podpis ECDSA-P256-SHA256 zpravy podpisovym klicem, surovy r || s (64 bajtu).
    // Softwarova implementace podepisuje deterministicky (RFC 6979); skutecny cip to zarucit
    // nemusi, proto se podpisy nikdy neporovnavaji ani nehashuji.
    // Chyba: Device (cip neodpovida nebo operaci odmitl), Internal.
    virtual Result<P256Signature> sign(ByteView message) = 0;

    // Verejny podpisovy klic, nekomprimovany SEC1 (65 bajtu). Chybu nehlasi.
    virtual P256PublicKey signingPublicKey() const = 0;

    // ECDH dohodovym klicem: sdilene tajemstvi (souradnice X, 32 bajtu). Vystup vzdy prozen HKDF.
    // Chyba: InvalidArgument (klic protejsku neni platny bod P-256), Device, Internal.
    virtual Result<SecretBytes> agree(ByteView peer_public_key) = 0;

    // Verejny dohodovy klic, nekomprimovany SEC1 (65 bajtu). Chybu nehlasi.
    virtual P256PublicKey keyAgreementPublicKey() const = 0;

    // Smaze klice ulozene ve vnejsim / hardwarovem ulozisti (Secure Enclave, TPM, Keystore).
    // Vychozi implementace vraci Unsupported (softwarove klice nebo uloziste bez podpory mazani).
    virtual Status deleteStoredKeys() {
        return makeError(ErrorCode::Unsupported, "device keys do not support hardware key deletion");
    }

    // Smaze stavajici klice ve vnejsim ulozisti a na stejnem slotu vygeneruje novou dvojici P-256.
    // Pouziva se vyhradne u neregistrovaneho profilu po bye_revoked z nedokonceneho parovani.
    virtual Status rotateStoredKeys() {
        return makeError(ErrorCode::Unsupported, "device keys do not support hardware key rotation");
    }
};

}  // namespace ithaca::crypto
