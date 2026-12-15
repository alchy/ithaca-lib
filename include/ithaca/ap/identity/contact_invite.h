// @component ap_identity
// @purpose   Osobni pozvanka do kontaktu: kod (uchyt, tajemstvi, kontrolni soucet), klice a boxy, balik s klicem a seznamem, kod bezpecnosti dvojice.
// @depends   core, crypto, ap_secure
// @thread    any
//
// Pomocnici pro aplikaci, ktera pozvanky nabizi (knihovna nezna jmeno aplikace - ta se predava jako
// `label`). Relay nic z toho nezna: vidi jen uchyt a boxy (docs/protocols/ap-messages.md, kap. 8).
//
//   kod       = Crockford base32 z h || k || c || 000: h 64 b nahodny uchyt, k 128 b tajemstvi, c 10 b
//               kontrolni soucet (jen proti preklepu pri opisu), 3 nadbytecne bity nulove. 41 znaku,
//               skupiny po 4 a posledni znak (formatInviteCode); rozbor ignoruje velikost pismen,
//               mezery a pomlcky a bere O jako 0 a I / L jako 1 (Crockford).
//   klice     K_a = HKDF-SHA256(salt = 32 x 0, ikm = k, info = label || "-invite-a/1" || h)
//             K_b = HKDF-SHA256(salt = 32 x 0, ikm = k, info = label || "-invite-b/1" || h || SHA-256(box_a))
//   box       = nonce (12 B nahodnych) || AES-256-GCM(K, nonce, aad = "", bundle) vcetne znacky 16 B;
//               kazdy klic zasifruje prave jeden box.
//   bundle    = deterministicke CBOR {v: 1, user_public_key: bstr 65, signed_device_list: bstr, name: tstr 1-64 B},
//               dekodovane prisne. `user_id` a `realm` se berou z podepsaneho seznamu, ne z baliku.
//   kod bezpecnosti dvojice = min(fpA, fpB)[0..16] || max(fpA, fpB)[0..16] (32 B), fp = otisk uzivatelskeho klice.
//
// Vlakno: libovolne mimo RT (alokace, crypto). Chyby: Format (tvar), VerificationFailed (box se
// nerozsifruje: jine tajemstvi, jiny uchyt, pozmeneny box, zameneny box_a), InvalidArgument, Internal.
#pragma once

#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::identity {

inline constexpr size_t kInviteHandleBytes = 8;
inline constexpr size_t kInviteSecretBytes = 16;
inline constexpr size_t kInviteCodeChars = 41;
inline constexpr size_t kInviteNameMaxBytes = 64;
// Nejvetsi box (shodne s ap-messages.cddl invite_box).
inline constexpr size_t kInviteBoxMaxBytes = 4096;

using InviteHandleBytes = std::array<uint8_t, kInviteHandleBytes>;
using InviteSecretBytes = std::array<uint8_t, kInviteSecretBytes>;

// Obsah kodu pozvanky. `secret` je tajemstvi: nikdy do logu, na disk ani k relay.
struct InviteCode {
    InviteHandleBytes handle{};
    InviteSecretBytes secret{};
    bool operator==(const InviteCode&) const = default;
};

// Novy kod z nahody (`random` nullptr = systemova). Chyba: Internal.
Result<InviteCode> createInviteCode(secure::RandomSource* random = nullptr);
// 41 znaku Crockford base32 velkymi pismeny ve skupinach po 4 oddelenych pomlckou
// ("0123-4567-...-X"); pro QR i text pod nim. Chybu nehlasi.
std::string formatInviteCode(const InviteCode& code);
// Rozebere kod z QR, vlozeni nebo opisu. Chyba: Format (spatna delka, znak mimo abecedu, nenulove
// nadbytecne bity, neshodny kontrolni soucet = preklep).
Result<InviteCode> parseInviteCode(std::string_view text);

// Co zakladatel (A) a ten, kdo kod nacetl (B), si v boxech predavaji: uzivatelsky klic, podepsany seznam
// zarizeni (bajty signed_device_list) a jmeno, ktere si dotycny zadal (jen navrh).
struct InviteBundle {
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
    std::string           name;
    bool operator==(const InviteBundle&) const = default;
};
// Deterministicke CBOR baliku. Chyba: InvalidArgument (klic neni bod P-256, seznam prazdny nebo pres mez, jmeno mimo schema).
Result<std::vector<uint8_t>> encodeInviteBundle(const InviteBundle& bundle);
// Prisne dekoduje balik. Chyba: Format.
Result<InviteBundle> decodeInviteBundle(const std::vector<uint8_t>& encoded);

// box_a (A -> B): zasifruje A klicem K_a. `label` = jmeno aplikace (cast `info` HKDF), 1-32 znaku [a-z0-9].
Result<std::vector<uint8_t>> sealInviteBoxA(std::string_view label, const InviteCode& code, const InviteBundle& bundle,
                                            secure::RandomSource* random = nullptr);
Result<InviteBundle> openInviteBoxA(std::string_view label, const InviteCode& code, const std::vector<uint8_t>& box_a);
// box_b (B -> A): klic K_b je vazany na hash box_a, takze box_b patri prave k tomuto box_a.
Result<std::vector<uint8_t>> sealInviteBoxB(std::string_view label, const InviteCode& code,
                                            const std::vector<uint8_t>& box_a, const InviteBundle& bundle,
                                            secure::RandomSource* random = nullptr);
Result<InviteBundle> openInviteBoxB(std::string_view label, const InviteCode& code, const std::vector<uint8_t>& box_a,
                                    const std::vector<uint8_t>& box_b);

// Kod bezpecnosti dvojice z otisku obou uzivatelskych klicu (secure::userKeyFingerprint): oba vidi totez.
secure::Fingerprint inviteSecurityCode(const secure::Fingerprint& first, const secure::Fingerprint& second) noexcept;
// Zobrazeni (64 hex velkymi pismeny, 16 skupin po 4; viz secure::fingerprintDisplay).
std::string inviteSecurityCodeDisplay(const secure::Fingerprint& code);

}  // namespace ithaca::ap::identity
