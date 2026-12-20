// @component crypto
// @purpose   Krivka P-256: par klicu, deterministicky podpis ECDSA-SHA256 (r||s), overeni, ECDH, validace bodu.
// @depends   core
// @thread    any
//
// Tvary na drate (stejne jako v protokolu ap):
//   verejny klic  nekomprimovany SEC1, 65 bajtu: 0x04 || X || Y
//   soukromy klic skalar, 32 bajtu big-endian
//   podpis        surovy r || s, 64 bajtu (zadne DER)
// Podpis je deterministicky (RFC 6979): stejny klic a zprava daji vzdy stejne bajty.
// Vlakno: libovolne mimo RT (alokace, zamek komponenty).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace ithaca::crypto {

inline constexpr size_t kP256PrivateKeySize   = 32;
inline constexpr size_t kP256PublicKeySize    = 65;
inline constexpr size_t kP256SignatureSize    = 64;
inline constexpr size_t kP256SharedSecretSize = 32;

using P256PublicKey = std::array<uint8_t, kP256PublicKeySize>;
using P256Signature = std::array<uint8_t, kP256SignatureSize>;

struct P256KeyPair {
    SecretBytes   private_key;    // 32 bajtu
    P256PublicKey public_key{};
};

// Novy nahodny par. Chyba: Internal.
Result<P256KeyPair> p256GenerateKeyPair();

// Par ze zadaneho soukromeho klice (ulozeny uzivatelsky klic, testy, zlate vektory).
// Chyba: InvalidArgument (klic nema 32 bajtu nebo skalar neni v rozsahu 1 .. n-1), Internal.
Result<P256KeyPair> p256KeyPairFromPrivateKey(ByteView private_key);

// Overi verejny klic z drate: presne 65 bajtu, zacina 0x04 a bod lezi na krivce (neni to bod
// v nekonecnu). Vraci ho jako pole pevne delky. Chyba: InvalidArgument.
Result<P256PublicKey> p256ParsePublicKey(ByteView encoded);

// Podpis ECDSA-P256-SHA256 zpravy (hash pocita funkce sama), deterministicky podle RFC 6979,
// vzdy kanonicky normalizovany na Low-S (s <= n / 2).
// Chyba: InvalidArgument (neplatny soukromy klic), Internal.
Result<P256Signature> p256Sign(ByteView private_key, ByteView message);

// Kanonicka normalizace suroveho podpisu P-256 (r || s, 64 B) na Low-S:
// pokud r == 0 || s == 0 || r >= n || s >= n, vrati VerificationFailed;
// pokud s > n / 2, nahradi s = n - s.
Result<P256Signature> p256NormalizeLowS(const P256Signature& signature);

// Prisny prevod podpisu ECDSA-P256 z ASN.1 DER (SEQUENCE { INTEGER r, INTEGER s }, bez koncovych
// bajtu a bez nadbytecnych nul) na kanonicky 64B surovy podpis r || s s Low-S normalizaci.
// Chyba: Format (neplatny ASN.1 DER tvar), VerificationFailed (r nebo s mimo 1 .. n-1).
Result<P256Signature> p256DerToRaw64LowS(ByteView der_signature);

// Overi kanonicky surovy podpis r || s zpravy (vyzaduje 1 <= r < n a Low-S: 1 <= s <= n / 2;
// tvarne High-S podpisy s > n / 2 se odmitaji).
// Chyba: VerificationFailed (podpis nesouhlasi nebo ma High-S / mimo rozsah),
// InvalidArgument (podpis nema 64 bajtu, neplatny verejny klic), Internal.
// Pozn.: Skutecny cip nemusi podepisovat deterministicky - podpisy nikdy neporovnavej
// ani nehashuj jako identifikator.
Status p256Verify(ByteView public_key, ByteView message, ByteView signature);

// ECDH: sdilene tajemstvi = souradnice X spolecneho bodu (32 bajtu). Vystup neni klic - vzdy ho
// prozen HKDF. Verejny klic protejsku se pred vypoctem overi (bod na krivce).
// Chyba: InvalidArgument (neplatny soukromy nebo verejny klic), Internal.
Result<SecretBytes> p256SharedSecret(ByteView private_key, ByteView peer_public_key);

}  // namespace ithaca::crypto
