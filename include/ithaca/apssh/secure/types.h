// @component apssh_secure
// @purpose   Spolecne typy vrstvy L2 protokolu apssh: id zarizeni, role, obal, duvody selhani, meze ramcu.
// @depends   crypto
// @thread    any
//
// Vrstva L2 (apssh::secure) drzi vsechny kryptograficke konstrukce protokolu a je bez I/O:
// zadne sokety, vlakna ani hodiny - bajty dovnitr, bajty a udalosti ven, cas a nahoda se
// predavaji. Zavazny format: docs/protocols/apssh-protocol.md.
#pragma once

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace ithaca::apssh::secure {

using crypto::ByteView;

// Otisk klice nebo parovaci kod: SHA-256, 32 bajtu.
using Fingerprint = crypto::Sha256Digest;
// Id zarizeni = otisk podpisoveho klice zarizeni (role "apssh-device/1").
using DeviceId = Fingerprint;
// Konecny hash handshaku Noise (h), 32 bajtu.
using HandshakeHash = crypto::Sha256Digest;
// Id spojeni (session_id z ridicich zprav), 16 bajtu; L2 ho jen uvadi v logu.
using SessionId = std::array<uint8_t, 16>;

// Verze obalu, ve ktere bezi handshake (prolog a kontext "apssh/1").
inline constexpr uint16_t kProtocolVersion = 1;

// Ktery obal: obal relay (zarizeni <-> relay) nebo apssh obal (zarizeni <-> zarizeni).
enum class Envelope : uint8_t { Relay, EndToEnd };

// Role v handshaku: Initiator ("init") handshake zacal, Responder ("resp") odpovida.
enum class HandshakeRole : uint8_t { Initiator, Responder };

// "init" / "resp" (text do podpisu a logu). Vlakno: libovolne, RT-SAFE.
const char* handshakeRoleName(HandshakeRole role) noexcept;

// Proc obal selhal. Hodnoty a jmena = vycet handshake_failure katalogu logu.
enum class HandshakeFailure : uint8_t {
    None = 0,
    MessageLength,      // zprava handshaku nebo ramec ma delku mimo meze
    DecryptFailed,      // neplatna znacka (handshake i ramec)
    AuthFrameInvalid,   // kontrola 1: overovaci ramec neni platne CBOR podle schematu
    PeerIsSelf,         // kontrola 2: protejsek poslal muj podpisovy klic
    PeerMismatch,       // kontrola 3: otisk klice neni device_id z prologu
    SignatureInvalid,   // kontrola 4: podpis handshaku neplati
    VersionMismatch,    // kontrola 5: verze z prologu neni nejvyssi spolecna
    PeerUnknown,        // kontrola 6: protejsek neni v seznamu zarizeni
    ListFork,           // stejna verze seznamu, jiny hash
    ListRejected,       // seznam protejsku neprosel pravidly prijeti nebo neodpovida ohlasenemu stavu
    Closed,             // spojeni skoncilo driv, nez byl protejsek overen (zavreni transportu, vnitrni chyba)
    Timeout,            // protejsek nebyl overen do 30 s od otevreni spojeni
    ListStateInvalid,   // ramec stavu seznamu neni platne CBOR podle schematu
};

// Jmeno duvodu podle katalogu ("message_length", ...); pro None prazdny text.
// Vlakno: libovolne, RT-SAFE.
const char* handshakeFailureName(HandshakeFailure failure) noexcept;

// Stav obalu.
enum class ChannelState : uint8_t {
    Handshake,   // handshake nebo overovani protejsku; data aplikace nejdou
    Open,        // protejsek je overeny, data aplikace jdou obema smery
    Closed,      // obal skoncil (selhani nebo zavreni); stav sifry se dal nepouzije
};

// ---- Ramce (apssh-protocol.md, kap. 6) ---------------------------------------------------------

inline constexpr size_t kFrameLengthSize = 2;                 // delka zpravy Noise, big-endian
inline constexpr size_t kFrameTagSize = 16;                   // znacka AEAD
inline constexpr size_t kFramePlaintextMax = 65519;           // otevreny text ramce: 1 .. 65 519 B
inline constexpr size_t kFrameMessageMin = 1 + kFrameTagSize; // zprava Noise sifrovaneho ramce: 17 .. 65 535 B
inline constexpr size_t kFrameMessageMax = 65535;
inline constexpr size_t kClosingMessageSize = kFrameTagSize;  // zaviraci ramec apssh obalu: prazdny otevreny text, jen znacka
inline constexpr uint64_t kRekeyInterval = 65536;             // vymena klice smeru po tolika ramcich
inline constexpr uint64_t kHandshakeTimeoutMs = 30000;        // od otevreni spojeni do overeni protejsku

}  // namespace ithaca::apssh::secure
