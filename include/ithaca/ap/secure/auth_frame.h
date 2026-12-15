// @component apssh_secure
// @purpose   Overovaci ramec {signing_key, signature, protocol_versions}, jeho kontroly v zavaznem poradi a ramec stavu seznamu.
// @depends   core, crypto
// @thread    any
//
// Overovaci ramec je prvni sifrovany ramec kazdym smerem (apssh-protocol.md, kap. 5.2). Kontroly
// prijemce (kap. 5.3) v tomto poradi; prvni neuspech = zavrit bez odpovedi:
//   1 platne deterministicke CBOR podle schematu, signing_key je platny bod   auth_frame_invalid
//   2 signing_key != vlastni podpisovy klic (jen apssh obal)                  peer_is_self
//   3 otisk signing_key = device_id protejsku z prologu (jen apssh obal)      peer_mismatch
//   4 podpis plati pro kontext obalu, roli protejsku a vlastni h              signature_invalid
//   5 verze z prologu (1) = nejvyssi spolecna verze obou stran                version_mismatch
// Kontrolu 6 (protejsek je v seznamu zarizeni) dela DeviceChannel po vymene stavu seznamu.
// Vlakno: libovolne mimo RT.
#pragma once

#include <ithaca/apssh/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>

#include <cstdint>
#include <span>
#include <vector>

namespace ithaca::apssh::secure {

struct AuthFrame {
    crypto::P256PublicKey signing_key{};       // podpisovy klic odesilatele
    crypto::P256Signature signature{};         // podpis handshaku roli odesilatele
    std::vector<uint16_t> protocol_versions;   // 1-8 cisel 1..65535, vzestupne, bez opakovani
};

// Splnuje seznam verzi schema: 1-8 cisel 1..65535, vzestupne, bez opakovani?
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
bool validProtocolVersions(std::span<const uint16_t> versions) noexcept;

// Zakoduje overovaci ramec (deterministicke CBOR). Chyba: InvalidArgument (protocol_versions
// nesplnuji schema).
Result<std::vector<uint8_t>> encodeAuthFrame(const AuthFrame& frame);

// Kontrola 1: prisne dekoduje ramec a overi schema a bod klice. Chyba: Format.
Result<AuthFrame> decodeAuthFrame(ByteView plaintext);

// Co prijemce o handshaku vi.
struct AuthFrameExpectation {
    Envelope                     envelope = Envelope::EndToEnd;
    HandshakeRole                peer_role = HandshakeRole::Initiator;   // role odesilatele ramce
    HandshakeHash                handshake_hash{};                        // vlastni h
    std::span<const uint16_t>    own_protocol_versions;                   // verze, ktere umi prijemce
    // Jen apssh obal (u obalu relay nullptr - kontroly 2 a 3 se nedelaji):
    const crypto::P256PublicKey* own_signing_key = nullptr;
    const DeviceId*              expected_peer_device_id = nullptr;
};

struct AuthFrameVerdict {
    HandshakeFailure failure = HandshakeFailure::None;   // None = ramec prosel kontrolami 1-5
    DeviceId         peer_device_id{};                    // plati jen pri None
    AuthFrame        frame;                               // plati jen pri None
};

// Provede kontroly 1-5 v zavaznem poradi. Chyba (Result): Internal - selhani kryptograficke
// knihovny; vysledek kontrol je v AuthFrameVerdict::failure.
Result<AuthFrameVerdict> checkAuthFrame(ByteView plaintext, const AuthFrameExpectation& expectation);

// ---- Stav seznamu zarizeni (kap. 5.4) -----------------------------------------------------------

// Verze a hash seznamu, ktery strana drzi: {device_list_version, device_list_hash}.
struct ListState {
    uint32_t             version = 0;   // 1 .. 2^32-1
    crypto::Sha256Digest hash{};        // SHA-256 nad list_bytes

    bool operator==(const ListState&) const = default;
};

// Zakoduje list_state_frame. Chyba: InvalidArgument (verze 0).
Result<std::vector<uint8_t>> encodeListStateFrame(const ListState& state);
// Prisne dekoduje list_state_frame. Chyba: Format.
Result<ListState> decodeListStateFrame(ByteView plaintext);

}  // namespace ithaca::apssh::secure
