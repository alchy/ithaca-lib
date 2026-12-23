// @component ap_secure-tests
// @purpose   Test Noise NN / NK proti verejnym vektorum (cacophony) a proti vektorum ap: zpravy handshaku, hash, klice smeru, rekey.
// @depends   ap_secure
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/frame.h>
#include <ithaca/ap/secure/noise.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

struct Pair {
    NoiseHandshake initiator;
    NoiseHandshake responder;
};

// Obe strany handshaku z klicu ve vektoru (pole pojmenovana stejne ve vsech souborech).
Pair makePair(NoisePattern pattern, const std::vector<uint8_t>& prologue, const std::vector<uint8_t>& initiator_ephemeral,
              const std::vector<uint8_t>& responder_ephemeral, const std::vector<uint8_t>& responder_static_private) {
    std::vector<uint8_t> responder_static_public;
    if (pattern == NoisePattern::NK) {
        const auto pair = crypto::x25519KeyPairFromPrivateKey(responder_static_private);
        REQUIRE(pair.ok());
        responder_static_public.assign(pair.value().public_key.begin(), pair.value().public_key.end());
    }
    NoiseHandshake::Config initiator_config;
    initiator_config.pattern = pattern;
    initiator_config.initiator = true;
    initiator_config.prologue = prologue;
    initiator_config.ephemeral_private_key = initiator_ephemeral;
    initiator_config.responder_static_key = responder_static_public;
    NoiseHandshake::Config responder_config;
    responder_config.pattern = pattern;
    responder_config.initiator = false;
    responder_config.prologue = prologue;
    responder_config.ephemeral_private_key = responder_ephemeral;
    responder_config.static_private_key = responder_static_private;
    Result<NoiseHandshake> initiator = NoiseHandshake::create(initiator_config);
    Result<NoiseHandshake> responder = NoiseHandshake::create(responder_config);
    REQUIRE_MESSAGE(initiator.ok(), errorText(initiator.error()));
    REQUIRE_MESSAGE(responder.ok(), errorText(responder.error()));
    return Pair{initiator.take(), responder.take()};
}

}  // namespace

TEST_CASE("verejne vektory Noise (cacophony): NN a NK, handshake s payloadem i transportni zpravy") {
    const io::Json fixture = ap_test::loadFixture("noise-public.json");
    REQUIRE(fixture.at("vectors").size() == 2);
    for (const io::Json& vector : fixture.at("vectors")) {
        const std::string name = vector.at("protocol_name").get<std::string>();
        CAPTURE(name);
        const bool nk = name == "Noise_NK_25519_ChaChaPoly_SHA256";
        REQUIRE((nk || name == "Noise_NN_25519_ChaChaPoly_SHA256"));
        Pair pair = makePair(nk ? NoisePattern::NK : NoisePattern::NN, hexBytes(vector.at("prologue")),
                             hexBytes(vector.at("initiator_ephemeral_private_key")),
                             hexBytes(vector.at("responder_ephemeral_private_key")),
                             nk ? hexBytes(vector.at("responder_static_private_key")) : std::vector<uint8_t>());
        const io::Json& payloads = vector.at("payloads");
        const io::Json& ciphertexts = vector.at("ciphertexts");
        REQUIRE(payloads.size() == ciphertexts.size());
        REQUIRE(payloads.size() >= 4);

        CHECK(pair.initiator.isMyTurn());
        CHECK_FALSE(pair.responder.isMyTurn());
        const auto first = pair.initiator.writeMessage(hexBytes(payloads.at(0)));
        REQUIRE(first.ok());
        CHECK(toHex(first.value()) == ciphertexts.at(0).get<std::string>());
        const auto first_read = pair.responder.readMessage(first.value());
        REQUIRE(first_read.ok());
        CHECK(toHex(first_read.value()) == payloads.at(0).get<std::string>());

        const auto second = pair.responder.writeMessage(hexBytes(payloads.at(1)));
        REQUIRE(second.ok());
        CHECK(toHex(second.value()) == ciphertexts.at(1).get<std::string>());
        const auto second_read = pair.initiator.readMessage(second.value());
        REQUIRE(second_read.ok());
        CHECK(toHex(second_read.value()) == payloads.at(1).get<std::string>());

        CHECK(pair.initiator.finished());
        CHECK(pair.responder.finished());
        CHECK(toHex(pair.initiator.handshakeHash()) == vector.at("handshake_hash").get<std::string>());
        CHECK(toHex(pair.responder.handshakeHash()) == vector.at("handshake_hash").get<std::string>());

        Result<NoiseTransport> initiator_transport = pair.initiator.split();
        Result<NoiseTransport> responder_transport = pair.responder.split();
        REQUIRE(initiator_transport.ok());
        REQUIRE(responder_transport.ok());
        // Transportni zpravy jdou stridave, prvni od iniciatora.
        for (size_t i = 2; i < payloads.size(); ++i) {
            const bool from_initiator = (i % 2) == 0;
            NoiseCipher& sender = from_initiator ? initiator_transport.value().initiator_to_responder
                                                 : responder_transport.value().responder_to_initiator;
            NoiseCipher& receiver = from_initiator ? responder_transport.value().initiator_to_responder
                                                   : initiator_transport.value().responder_to_initiator;
            const auto sealed = sender.encrypt({}, hexBytes(payloads.at(i)));
            REQUIRE(sealed.ok());
            CHECK(toHex(sealed.value()) == ciphertexts.at(i).get<std::string>());
            const auto opened = receiver.decrypt({}, sealed.value());
            REQUIRE(opened.ok());
            CHECK(toHex(opened.value()) == payloads.at(i).get<std::string>());
        }
    }
}

TEST_CASE("vektory ap: zpravy handshaku, hash a klice smeru obalu relay (NK) i ap obalu (NN)") {
    for (const char* file : {"noise-nk.json", "noise-nn.json"}) {
        CAPTURE(file);
        const io::Json fixture = ap_test::loadFixture(file);
        const bool nk = std::string(file) == "noise-nk.json";
        Pair pair = makePair(nk ? NoisePattern::NK : NoisePattern::NN, hexBytes(fixture.at("prologue")),
                             hexBytes(fixture.at("initiator_ephemeral_private_key")),
                             hexBytes(fixture.at("responder_ephemeral_private_key")),
                             nk ? hexBytes(fixture.at("service_private_key")) : std::vector<uint8_t>());

        const auto first = pair.initiator.writeMessage({});
        REQUIRE(first.ok());
        CHECK(toHex(first.value()) == fixture.at("handshake_messages").at(0).at("message").get<std::string>());
        const auto first_wire = encodeFrame(first.value());
        REQUIRE(first_wire.ok());
        CHECK(toHex(first_wire.value()) == fixture.at("handshake_messages").at(0).at("wire").get<std::string>());
        REQUIRE(pair.responder.readMessage(first.value()).ok());
        const auto second = pair.responder.writeMessage({});
        REQUIRE(second.ok());
        CHECK(toHex(second.value()) == fixture.at("handshake_messages").at(1).at("message").get<std::string>());
        REQUIRE(pair.initiator.readMessage(second.value()).ok());
        CHECK(toHex(pair.initiator.handshakeHash()) == fixture.at("handshake_hash").get<std::string>());
        CHECK(toHex(pair.responder.handshakeHash()) == fixture.at("handshake_hash").get<std::string>());

        // Klice smeru nejsou z objektu citelne: overi se tim, ze sifra z handshaku i sifra
        // zalozena primo klicem z vektoru daji stejny sifrovy text ramcu z vektoru.
        Result<NoiseTransport> transport = pair.initiator.split();
        REQUIRE(transport.ok());
        NoiseCipher known_forward{crypto::SecretBytes(hexBytes(fixture.at("key_initiator_to_responder")))};
        NoiseCipher known_backward{crypto::SecretBytes(hexBytes(fixture.at("key_responder_to_initiator")))};
        size_t frames = 0;
        for (const io::Json& frame : fixture.at("frames")) {
            const std::string direction = frame.at("direction").get<std::string>();
            const bool forward = direction == "device_to_relay" || direction == "initiator_to_responder";
            NoiseCipher& derived = forward ? transport.value().initiator_to_responder : transport.value().responder_to_initiator;
            NoiseCipher& known = forward ? known_forward : known_backward;
            CHECK(derived.nonce() == frame.at("nonce").get<uint64_t>());
            const std::vector<uint8_t> plaintext = hexBytes(frame.at("plaintext"));
            const auto from_handshake = derived.encrypt({}, plaintext);
            const auto from_key = known.encrypt({}, plaintext);
            REQUIRE(from_handshake.ok());
            REQUIRE(from_key.ok());
            CHECK(toHex(from_handshake.value()) == frame.at("ciphertext").get<std::string>());
            CHECK(toHex(from_key.value()) == frame.at("ciphertext").get<std::string>());
            const auto wire = encodeFrame(from_handshake.value());
            REQUIRE(wire.ok());
            CHECK(toHex(wire.value()) == frame.at("wire").get<std::string>());
            ++frames;
        }
        CHECK(frames >= 6);
    }
}

TEST_CASE("vektor rekey: po 65 536 ramcich se klic smeru vymeni a citac bezi dal") {
    const io::Json fixture = ap_test::loadFixture("noise-nk.json");
    const io::Json& rekey = fixture.at("rekey");
    REQUIRE(rekey.at("key_before").get<std::string>() == fixture.at("key_initiator_to_responder").get<std::string>());

    // REKEY primo: novy klic = prvnich 32 B ENCRYPT(k, 2^64-1, "", 32 nul); citac se nemeni.
    NoiseCipher cipher{crypto::SecretBytes(hexBytes(rekey.at("key_before")))};
    REQUIRE(cipher.rekey().ok());
    CHECK(cipher.nonce() == 0);
    NoiseCipher after{crypto::SecretBytes(hexBytes(rekey.at("key_after")))};
    const std::vector<uint8_t> probe = {1, 2, 3};
    CHECK(toHex(cipher.encrypt({}, probe).value()) == toHex(after.encrypt({}, probe).value()));

    // Cela cesta: 65 536 ramcich puvodnim klicem, ramec s citacem 65 536 uz novym.
    FrameCipher sender{NoiseCipher(crypto::SecretBytes(hexBytes(rekey.at("key_before"))))};
    FrameCipher receiver{NoiseCipher(crypto::SecretBytes(hexBytes(rekey.at("key_before"))))};
    const std::vector<uint8_t> filler = {0x00};
    // seal() vraci ramec na drate (delka 2 B || zprava Noise); open() bere zpravu Noise.
    const auto messageOf = [](const std::vector<uint8_t>& wire) { return std::vector<uint8_t>(wire.begin() + 2, wire.end()); };
    for (uint64_t i = 0; i < kRekeyInterval; ++i) {
        const auto sealed = sender.seal(filler);
        REQUIRE(sealed.ok());
        REQUIRE(receiver.open(messageOf(sealed.value())).ok());
    }
    CHECK(sender.counter() == rekey.at("frame").at("nonce").get<uint64_t>());
    const auto sealed = sender.seal(hexBytes(rekey.at("frame").at("plaintext")));
    REQUIRE(sealed.ok());
    CHECK(toHex(sealed.value()) == rekey.at("frame").at("wire").get<std::string>());
    CHECK(toHex(messageOf(sealed.value())) == rekey.at("frame").at("ciphertext").get<std::string>());
    const auto opened = receiver.open(messageOf(sealed.value()));
    REQUIRE(opened.ok());
    CHECK(toHex(opened.value()) == rekey.at("frame").at("plaintext").get<std::string>());
    CHECK(receiver.counter() == kRekeyInterval + 1);
}

TEST_CASE("handshake: spatne poradi, delky a pozmenene zpravy") {
    const io::Json fixture = ap_test::loadFixture("noise-nk.json");
    const std::vector<uint8_t> prologue = hexBytes(fixture.at("prologue"));
    const std::vector<uint8_t> initiator_key = hexBytes(fixture.at("initiator_ephemeral_private_key"));
    const std::vector<uint8_t> responder_key = hexBytes(fixture.at("responder_ephemeral_private_key"));
    const std::vector<uint8_t> service_key = hexBytes(fixture.at("service_private_key"));

    SUBCASE("cteni a zapis mimo poradi, split pred koncem") {
        Pair pair = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        CHECK(pair.responder.writeMessage({}).error().code == ErrorCode::InvalidArgument);
        CHECK(pair.initiator.readMessage(std::vector<uint8_t>(48, 0)).error().code == ErrorCode::InvalidArgument);
        CHECK(pair.initiator.split().error().code == ErrorCode::InvalidArgument);
        CHECK_FALSE(pair.responder.failed());   // chyba poradi stav nemeni
        CHECK_FALSE(pair.initiator.failed());
    }
    SUBCASE("pozmeneny bajt zpravy 1 (NK ma znacku uz v prvni zprave)") {
        Pair pair = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        std::vector<uint8_t> first = pair.initiator.writeMessage({}).value();
        const std::vector<uint8_t> good = first;
        first.back() ^= 0x01;
        CHECK_FALSE(pair.responder.failed());
        CHECK(pair.responder.readMessage(first).error().code == ErrorCode::VerificationFailed);
        // NEON-26: objekt po chybe je poskozeny - ani spravna zprava uz neprojde, zapis taky ne.
        CHECK(pair.responder.failed());
        CHECK(pair.responder.readMessage(good).error().code == ErrorCode::InvalidArgument);
        CHECK(pair.responder.writeMessage({}).error().code == ErrorCode::InvalidArgument);
        CHECK_FALSE(pair.responder.finished());
    }
    SUBCASE("pozmeneny bajt zpravy 2") {
        Pair pair = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        const std::vector<uint8_t> first = pair.initiator.writeMessage({}).value();
        REQUIRE(pair.responder.readMessage(first).ok());
        std::vector<uint8_t> second = pair.responder.writeMessage({}).value();
        second[40] ^= 0x80;
        CHECK(pair.initiator.readMessage(second).error().code == ErrorCode::VerificationFailed);
    }
    SUBCASE("jiny prolog na jedne strane: zprava 1 neprojde") {
        Pair pair = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        std::vector<uint8_t> other_prologue = prologue;
        other_prologue.back() ^= 0x01;
        Pair other = makePair(NoisePattern::NK, other_prologue, initiator_key, responder_key, service_key);
        const std::vector<uint8_t> first = pair.initiator.writeMessage({}).value();
        CHECK(other.responder.readMessage(first).error().code == ErrorCode::VerificationFailed);
    }
    SUBCASE("jiny staticky klic sluzby: zprava 1 neprojde") {
        Pair pair = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        Pair other = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, responder_key);
        const std::vector<uint8_t> first = pair.initiator.writeMessage({}).value();
        CHECK(other.responder.readMessage(first).error().code == ErrorCode::VerificationFailed);
    }
    SUBCASE("zkracena zprava") {
        Pair pair = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        CHECK_FALSE(pair.responder.readMessage(std::vector<uint8_t>(31, 1)).ok());
        Pair second = makePair(NoisePattern::NK, prologue, initiator_key, responder_key, service_key);
        CHECK_FALSE(second.responder.readMessage(std::vector<uint8_t>(40, 1)).ok());
    }
    SUBCASE("spatna delka klice v konfiguraci") {
        NoiseHandshake::Config config;
        config.pattern = NoisePattern::NN;
        const std::vector<uint8_t> short_key(31, 1);
        config.ephemeral_private_key = short_key;
        CHECK(NoiseHandshake::create(config).error().code == ErrorCode::InvalidArgument);
        config.pattern = NoisePattern::NK;
        config.ephemeral_private_key = initiator_key;
        CHECK(NoiseHandshake::create(config).error().code == ErrorCode::InvalidArgument);   // chybi klic sluzby
    }
}

TEST_CASE("sifra smeru: znacka, poradi a prehrani") {
    const std::vector<uint8_t> key(32, 0x42);
    NoiseCipher sender{crypto::SecretBytes(key)};
    NoiseCipher receiver{crypto::SecretBytes(key)};
    const std::vector<uint8_t> first = sender.encrypt({}, ap_test::bytesOf("prvni")).value();
    const std::vector<uint8_t> second = sender.encrypt({}, ap_test::bytesOf("druhy")).value();
    CHECK(sender.nonce() == 2);

    // Zprava mimo poradi (druha pred prvni) se neotevre a citac prijemce se neposune.
    CHECK(receiver.decrypt({}, second).error().code == ErrorCode::VerificationFailed);
    CHECK(receiver.nonce() == 0);
    REQUIRE(receiver.decrypt({}, first).ok());
    // Prehrani uz prijate zpravy.
    CHECK(receiver.decrypt({}, first).error().code == ErrorCode::VerificationFailed);
    REQUIRE(receiver.decrypt({}, second).ok());

    // Sifra bez klice (zacatek handshaku) podle Noise vraci otevreny text beze zmeny.
    NoiseCipher empty;
    CHECK_FALSE(empty.hasKey());
    CHECK(empty.encrypt({}, first).value() == first);
    CHECK(empty.rekey().code == ErrorCode::InvalidArgument);
}
