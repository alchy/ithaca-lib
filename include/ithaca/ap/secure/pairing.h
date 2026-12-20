// @component ap_secure
// @purpose   Parovaci kod se zavazkem: zavazek noveho zarizeni, kratky overovaci kod (SAS, 6 cislic) a obsah QR pro overeni skenem.
// @depends   core, crypto
// @thread    any
//
// Pridani zarizeni (docs/protocols/ap-messages.md, kap. 5.1; rozbor hrozeb docs/ap/pairing.md).
// B = nove zarizeni, A = schvalujici zarizeni uctu; relay je neduveryhodny prostrednik.
//
//   zavazek (commit) = SHA-256("ap-pair-commit/1" || signing_key_B || key_agreement_key_B || nonce_b)
//   SAS digest       = SHA-256("ap-pair-sas/1" || pairing_id || signing_key_B || key_agreement_key_B ||
//                              user_public_key || nonce_a || nonce_b)
//   pairing_sas      = prvnich 8 B SAS digestu jako u64 big-endian mod 1 000 000, 6 cislic s nulami
//   znacka QR (tag)  = SHA-256("ap-pair-qr/1" || pairing_id || signing_key_B || key_agreement_key_B ||
//                              user_public_key || commit)
//   text QR          = "AP-PAIR:1:" + 32 hex (pairing_id) + ":" + 64 hex (znacka), hex velkymi pismeny
//
// Retezce domen jsou ASCII bez koncove nuly; vsechny dalsi casti maji pevnou delku, takze spojeni
// je jednoznacne. Klice jsou P-256 nekomprimovane (65 B), nonce 32 B, pairing_id 16 B.
// Nic z toho neni tajemstvi (nonce se posilaji pres relay); bezpecnost stoji na poradi: relay musi
// vydat zavazek drive, nez zna nonce_a, a nonce_a drive, nez zna nonce_b. Kod se presto nikdy
// neloguje (je urceny k zobrazeni uzivateli).
//
// QR je hlavni cesta: B ho ukaze hned, jak zna user_public_key (po kodu z telefonu); A ho naskenuje
// a overi proti zadosti, kterou dostal od relay. Znacka ma 256 bitu, takze uspech podvrhu je
// zanedbatelny (proti 10^-6 u sesti cislic). SAS je zaloha pro porovnani ocima.
// Vlakno: libovolne mimo RT (alokace, zamek komponenty crypto). Chyba Internal = selhani
// kryptograficke knihovny.
#pragma once

#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ithaca::ap::secure {

inline constexpr size_t kPairingNonceSize = 32;
inline constexpr size_t kPairingIdSize = 16;
inline constexpr size_t kPairingSasDigits = 6;
inline constexpr uint8_t kPairingQrVersion = 1;
// Delka textu QR verze 1: "AP-PAIR:1:" (10) + 32 + ":" (1) + 64.
inline constexpr size_t kPairingQrTextSize = 107;

using PairingNonce = std::array<uint8_t, kPairingNonceSize>;
using PairingId = std::array<uint8_t, kPairingIdSize>;
using PairingCommit = crypto::Sha256Digest;

// Zavazek noveho zarizeni B ke klicum a nonce_b (posila se v `device_add_request`).
Result<PairingCommit> pairingCommit(const crypto::P256PublicKey& signing_key, const crypto::P256PublicKey& key_agreement_key,
                                    const PairingNonce& nonce_b);
// Overi zavazek po odhaleni nonce_b. Chyba: VerificationFailed (zavazek nesedi), Internal.
Status verifyPairingCommit(const PairingCommit& commit, const crypto::P256PublicKey& signing_key,
                           const crypto::P256PublicKey& key_agreement_key, const PairingNonce& nonce_b);

// SAS digest (32 B) z transkriptu vymeny.
Result<crypto::Sha256Digest> pairingSasDigest(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                                              const crypto::P256PublicKey& key_agreement_key,
                                              const crypto::P256PublicKey& user_public_key, const PairingNonce& nonce_a,
                                              const PairingNonce& nonce_b);
// Sest cislic z digestu (prvnich 8 B big-endian mod 1 000 000, vedouci nuly). Chybu nehlasi.
std::string pairingSasFromDigest(const crypto::Sha256Digest& digest);
// Kratky overovaci kod: 6 cislic "0"-"9" (S05 bod 9 kanonu). Chyba: Internal.
Result<std::string> pairingSas(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                               const crypto::P256PublicKey& key_agreement_key, const crypto::P256PublicKey& user_public_key,
                               const PairingNonce& nonce_a, const PairingNonce& nonce_b);
// Zobrazeni kodu "123 456". Vstup jinych nez 6 cislic vrati beze zmeny. Chybu nehlasi.
std::string pairingSasDisplay(std::string_view sas);
// Je text platny kod (presne 6 cislic)? Vlakno: libovolne, RT-SAFE.
bool validPairingSas(std::string_view sas) noexcept;

// ---- QR -----------------------------------------------------------------------------------------

// Rozebrany obsah QR.
struct PairingQr {
    uint8_t              version = kPairingQrVersion;
    PairingId            pairing_id{};
    crypto::Sha256Digest tag{};
    bool operator==(const PairingQr&) const = default;
};

// Znacka QR: vaze pairing_id, klice B, uzivatelsky klic, jak ho vidi B, a zavazek.
Result<crypto::Sha256Digest> pairingQrTag(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                                          const crypto::P256PublicKey& key_agreement_key,
                                          const crypto::P256PublicKey& user_public_key, const PairingCommit& commit);
// Kanonicky text QR (107 znaku, jen znaky alfanumerickeho rezimu QR). Chyba: Internal.
Result<std::string> pairingQrText(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                                  const crypto::P256PublicKey& key_agreement_key,
                                  const crypto::P256PublicKey& user_public_key, const PairingCommit& commit);
// Text QR z hotove znacky. Chybu nehlasi.
std::string pairingQrTextFromTag(const PairingId& pairing_id, const crypto::Sha256Digest& tag);
// Prisne rozebere text QR (presna delka, velka pismena, zadne mezery).
// Chyba: Format (neni to QR parovani nebo je poskozene), Unsupported (jina verze nez 1).
Result<PairingQr> parsePairingQr(std::string_view text);
// Overi naskenovany text proti zadosti, kterou zna schvalujici zarizeni A.
// Chyba: Format / Unsupported (jako parsePairingQr), InvalidArgument (QR patri jine zadosti -
// jine pairing_id), VerificationFailed (stejna zadost, ale klice, uzivatelsky klic nebo zavazek
// se lisi - mozny podvrh relay), Internal.
Status verifyPairingQr(std::string_view text, const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                       const crypto::P256PublicKey& key_agreement_key, const crypto::P256PublicKey& user_public_key,
                       const PairingCommit& commit);

}  // namespace ithaca::ap::secure
