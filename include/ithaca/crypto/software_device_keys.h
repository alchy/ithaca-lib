// @component crypto
// @purpose   SoftwareDeviceKeys: softwarova implementace portu DeviceKeys s klici v pameti (testy, M1a).
// @depends   core
// @thread    any
//
// POZOR - JEN PRO TESTY A MILNIK M1a. Soukrome klice lezi v pameti procesu a daji se vypsat
// (serializeForTests); neni to ochrana identity zarizeni. Skutecny cip (TPM / CNG, Secure
// Enclave) prijde pozdeji jako dalsi implementace portu DeviceKeys.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <memory>

namespace ithaca::crypto {

// Velikost serializovaneho tvaru: podpisovy soukromy klic (32) || dohodovy soukromy klic (32).
inline constexpr size_t kSoftwareDeviceKeysSerializedSize = 2 * kP256PrivateKeySize;

class SoftwareDeviceKeys final : public DeviceKeys {
public:
    // Dva nove nahodne klice. Vlakno: libovolne mimo RT. Chyba: Internal.
    static Result<std::unique_ptr<SoftwareDeviceKeys>> generate();

    // Klice odvozene z pevneho semena - stejne semeno da vzdy stejne klice (testy, zlate vektory).
    // Odvozeni (da se zopakovat v jinem jazyce): pro citac = 0, 1, 2 ... se vezme
    //   kandidat = HKDF-SHA256(salt = prazdne, ikm = semeno, info = popisek || bajt citace, 32 bajtu)
    // a pouzije se prvni kandidat, ktery je platny skalar P-256 (1 .. n-1; prakticky vzdy citac 0).
    // Popisek (ASCII): "ithaca-crypto/software-device-keys/1/signing" pro podpisovy klic,
    //                  "ithaca-crypto/software-device-keys/1/key-agreement" pro dohodovy.
    // Chyba: InvalidArgument (prazdne semeno), Internal.
    static Result<std::unique_ptr<SoftwareDeviceKeys>> fromSeed(ByteView seed);

    // Obnovi klice z tvaru serialize() / serializeForTests() (testy, softwarove uloziste klicu).
    // Chyba: InvalidArgument (spatna delka nebo neplatny klic), Internal.
    static Result<std::unique_ptr<SoftwareDeviceKeys>> fromSerialized(ByteView serialized);

    // Oba soukrome klice (64 bajtu, viz kSoftwareDeviceKeysSerializedSize). Jen pro testy -
    // skutecny cip nic takoveho neumi. Chybu nehlasi.
    SecretBytes serializeForTests() const;
    // Totez pro softwarove uloziste klicu (profil zarizeni bez cipu): volajici odpovida za to, ze
    // bajty skonci jen v souboru s pravy pro jedineho uzivatele (io::writePrivateFile). Chybu nehlasi.
    SecretBytes serialize() const { return serializeForTests(); }

    Result<P256Signature> sign(ByteView message) override;
    P256PublicKey         signingPublicKey() const override;
    Result<SecretBytes>   agree(ByteView peer_public_key) override;
    P256PublicKey         keyAgreementPublicKey() const override;

private:
    SoftwareDeviceKeys(P256KeyPair signing, P256KeyPair key_agreement) noexcept;

    P256KeyPair signing_;
    P256KeyPair key_agreement_;
};

}  // namespace ithaca::crypto
