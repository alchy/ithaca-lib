// @component crypto
// @purpose   X25519 (RFC 7748): par klicu a sdilene tajemstvi, s odmitnutim nuloveho vysledku.
// @depends   core
// @thread    any
//
// Pouziva se pro jednorazove klice handshaku (Noise). Klice jsou surovych 32 bajtu.
// Vlakno: libovolne mimo RT (alokace, zamek komponenty).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace ithaca::crypto {

inline constexpr size_t kX25519KeySize = 32;
using X25519PublicKey = std::array<uint8_t, kX25519KeySize>;

struct X25519KeyPair {
    SecretBytes     private_key;    // 32 bajtu
    X25519PublicKey public_key{};
};

// Novy nahodny par. Chyba: Internal.
Result<X25519KeyPair> x25519GenerateKeyPair();

// Par ze zadaneho soukromeho klice (testy a zlate vektory s pevnymi klici).
// Chyba: InvalidArgument (klic nema 32 bajtu), Internal.
Result<X25519KeyPair> x25519KeyPairFromPrivateKey(ByteView private_key);

// Sdilene tajemstvi (32 bajtu) = X25519(private_key, peer_public_key). Vystup neni klic - vzdy
// ho prozen HKDF. Chyba: InvalidArgument (delka klice; verejny klic protejsku je bod maleho radu,
// tj. vysledek by byl same nuly), Internal.
Result<SecretBytes> x25519SharedSecret(ByteView private_key, ByteView peer_public_key);

}  // namespace ithaca::crypto
