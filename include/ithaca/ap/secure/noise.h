// @component ap_secure
// @purpose   Noise rev. 34 pro ap: handshake NN a NK (25519, ChaChaPoly, SHA256) a sifra smeru s REKEY.
// @depends   core, crypto
// @thread    any
//
// Presne podle specifikace Noise, bez uprav; stavebni kameny (X25519, ChaCha20-Poly1305, SHA-256,
// HMAC) jsou z komponenty crypto. Jednorazovy klic se predava zvenku (nahoda z portu, ve vektorech
// pevny). Trida nezna ramce ani podpisy - ty jsou ve frame.h a v obalech.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT.
#pragma once

#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/x25519.h>

#include <cstdint>
#include <vector>

namespace ithaca::ap::secure {

// Vzor handshaku. NN: oba jen s jednorazovymi klici. NK: iniciator zna staticky klic odpovidajiciho.
enum class NoisePattern : uint8_t { NN, NK };

// Sifra jednoho smeru (CipherState): klic 32 B a citac n. Nonce ChaCha20-Poly1305 = 4 nulove
// bajty || n jako 8 B little-endian.
class NoiseCipher {
public:
    // Bez klice: encrypt / decrypt vraceji vstup beze zmeny (stav pred prvnim MixKey).
    NoiseCipher() noexcept = default;
    // Se zadanym klicem (32 bajtu) a citacem 0. Jina delka = sifra bez klice.
    explicit NoiseCipher(crypto::SecretBytes key) noexcept;

    bool     hasKey() const noexcept { return !key_.empty(); }
    uint64_t nonce() const noexcept { return nonce_; }

    // Zasifruje a zvysi citac. Vystup: sifrovy text || znacka (16 B).
    // Chyba: Internal (citac vycerpan, selhani knihovny).
    Result<std::vector<uint8_t>> encrypt(ByteView associated_data, ByteView plaintext);
    // Overi znacku, desifruje a zvysi citac. Chyba: VerificationFailed (neplatna znacka - citac se
    // nezmeni a sifra se uz nema pouzit), InvalidArgument (vstup kratsi nez znacka), Internal.
    Result<std::vector<uint8_t>> decrypt(ByteView associated_data, ByteView ciphertext);
    // REKEY podle Noise: k = prvnich 32 B z ENCRYPT(k, 2^64-1, prazdna AD, 32 nul). Citac se nemeni.
    // Chyba: InvalidArgument (sifra nema klic), Internal.
    Status rekey();

private:
    crypto::SecretBytes key_;
    uint64_t            nonce_ = 0;
};

// Dvojice sifer po handshaku (Split).
struct NoiseTransport {
    NoiseCipher initiator_to_responder;   // prvni vystup Split
    NoiseCipher responder_to_initiator;   // druhy vystup Split
};

// Jedna strana handshaku (HandshakeState). Zpravy se pisou a ctou stridave podle vzoru:
//   NN:  -> e            <- e, ee
//   NK:  <- s (predzprava)   -> e, es      <- e, ee
class NoiseHandshake {
public:
    struct Config {
        NoisePattern pattern = NoisePattern::NN;
        bool         initiator = true;
        ByteView     prologue;
        ByteView     ephemeral_private_key;   // 32 B, jednorazovy klic teto strany
        ByteView     responder_static_key;    // NK: verejny klic odpovidajiciho (32 B) - zadava iniciator
        ByteView     static_private_key;      // NK: soukromy staticky klic (32 B) - zadava odpovidajici
    };

    // Chyba: InvalidArgument (delka klice; u NK chybi staticky klic), Internal.
    static Result<NoiseHandshake> create(const Config& config);

    NoiseHandshake(NoiseHandshake&&) noexcept = default;
    NoiseHandshake& operator=(NoiseHandshake&&) noexcept = default;

    // Je na rade tato strana se zapisem zpravy?
    bool isMyTurn() const noexcept;
    // Probehly obe zpravy handshaku?
    bool finished() const noexcept { return step_ == 2; }
    // Selhalo uz writeMessage/readMessage po zmene stavu (napr. neplatna znacka)? Takovy objekt je
    // poskozeny: kazde dalsi writeMessage/readMessage vrati InvalidArgument. Po chybe objekt zahodit.
    bool failed() const noexcept { return failed_; }

    // Dalsi zprava handshaku s danym payloadem (v ap prazdny).
    // Chyba: InvalidArgument (neni na rade, handshake skoncil nebo uz selhal - failed()), Internal.
    Result<std::vector<uint8_t>> writeMessage(ByteView payload);
    // Precte zpravu protejsku a vrati payload. Chyba: VerificationFailed (neplatna znacka nebo
    // klic protejsku maleho radu), Format (zprava kratsi nez klic), InvalidArgument (neni na rade nebo
    // handshake uz selhal - failed()), Internal. Chyba VerificationFailed/Internal nastavi failed().
    Result<std::vector<uint8_t>> readMessage(ByteView message);

    // Hash handshaku h; konecny je po posledni zprave (finished()).
    const HandshakeHash& handshakeHash() const noexcept { return hash_; }

    // Sifry obou smeru. Chyba: InvalidArgument (handshake jeste neskoncil), Internal.
    Result<NoiseTransport> split();

private:
    NoiseHandshake() = default;

    Status mixHash(ByteView data);
    Status mixKey(ByteView input_key_material);
    Result<std::vector<uint8_t>> encryptAndHash(ByteView plaintext);
    Result<std::vector<uint8_t>> decryptAndHash(ByteView ciphertext);
    Status mixDh(bool static_exchange);

    NoisePattern            pattern_ = NoisePattern::NN;
    bool                    initiator_ = true;
    int                     step_ = 0;   // pocet zprav, ktere uz probehly
    bool                    failed_ = false;   // chyba po zmene stavu: dalsi zpravy se odmitnou
    HandshakeHash           hash_{};
    crypto::SecretBytes     chaining_key_;
    NoiseCipher             cipher_;
    crypto::X25519KeyPair   ephemeral_;
    crypto::SecretBytes     static_private_key_;
    crypto::X25519PublicKey remote_static_{};
    crypto::X25519PublicKey remote_ephemeral_{};
};

}  // namespace ithaca::ap::secure
