// @component ap_secure-tests
// @purpose   Test ramcu obalu: delkovy prefix, skladani z proudu po kouscich, meze delky otevreneho textu a sifroveho ramce.
// @depends   ap_secure
#include <doctest.h>

#include <ithaca/ap/secure/frame.h>

#include <algorithm>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;

namespace {

FrameCipher cipherWithKey(uint8_t fill) {
    return FrameCipher(NoiseCipher(crypto::SecretBytes(std::vector<uint8_t>(32, fill))));
}

// Zprava Noise z ramce na drate (bez delky 2 B).
std::vector<uint8_t> messageOf(const std::vector<uint8_t>& wire) { return std::vector<uint8_t>(wire.begin() + 2, wire.end()); }

}  // namespace

TEST_CASE("encodeFrame: delka 2 B big-endian pred zpravou") {
    const std::vector<uint8_t> message(300, 0xAB);
    const Result<std::vector<uint8_t>> frame = encodeFrame(message);
    REQUIRE(frame.ok());
    REQUIRE(frame.value().size() == 302);
    CHECK(frame.value()[0] == 0x01);
    CHECK(frame.value()[1] == 0x2C);
    CHECK(encodeFrame(std::vector<uint8_t>(65535, 1)).ok());
    CHECK(encodeFrame(std::vector<uint8_t>(65536, 1)).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("FrameAssembler: ramce z proudu po libovolnych kouscich") {
    std::vector<uint8_t> stream;
    for (const size_t size : {size_t{1}, size_t{48}, size_t{700}}) {
        const std::vector<uint8_t> frame = encodeFrame(std::vector<uint8_t>(size, static_cast<uint8_t>(size))).value();
        stream.insert(stream.end(), frame.begin(), frame.end());
    }
    for (const size_t chunk : {size_t{1}, size_t{3}, size_t{50}, stream.size()}) {
        CAPTURE(chunk);
        FrameAssembler assembler;
        std::vector<size_t> sizes;
        for (size_t position = 0; position < stream.size(); position += chunk) {
            const size_t size = (std::min)(chunk, stream.size() - position);
            assembler.append(ByteView(stream.data() + position, size));
            while (const auto message = assembler.next()) {
                sizes.push_back(message->size());
                CHECK((*message)[0] == static_cast<uint8_t>(message->size()));
            }
        }
        CHECK(sizes == std::vector<size_t>{1, 48, 700});
        CHECK(assembler.pendingSize() == 0);
    }

    FrameAssembler assembler;
    const std::vector<uint8_t> partial = {0x00, 0x05, 0x01};
    assembler.append(partial);
    CHECK_FALSE(assembler.next().has_value());
    CHECK(assembler.pendingSize() == 3);
    assembler.clear();
    CHECK(assembler.pendingSize() == 0);
    // Ramec delky 0 se vyda jako prazdna zprava - odmitne ho az sifra (delka mimo meze).
    const std::vector<uint8_t> empty_frame = {0x00, 0x00};
    assembler.append(empty_frame);
    const auto message = assembler.next();
    REQUIRE(message.has_value());
    CHECK(message->empty());
}

TEST_CASE("FrameAssembler::appendChecked: nejvys dva ramce cekajicich bajtu (NEON-32)") {
    FrameAssembler assembler;
    const std::vector<uint8_t> chunk(FrameAssembler::kFrameChunkMax, 0xFF);   // delka 0xFFFF: ramec se nedoplni
    REQUIRE(assembler.appendChecked(chunk).ok());
    REQUIRE(assembler.appendChecked(chunk).ok());
    CHECK(assembler.pendingSize() == FrameAssembler::kPendingMax);
    const std::vector<uint8_t> one = {0x00};
    CHECK(assembler.appendChecked(one).code == ErrorCode::Format);
    CHECK(assembler.pendingSize() == FrameAssembler::kPendingMax);   // odmitnuty vstup se neprida
    assembler.clear();
    CHECK(assembler.appendChecked(std::vector<uint8_t>(FrameAssembler::kPendingMax + 1, 0)).code == ErrorCode::Format);
    CHECK(assembler.pendingSize() == 0);
    // Po append bez meze nad kPendingMax: kontrola nepodtece, odmitne i jediny bajt.
    assembler.append(std::vector<uint8_t>(FrameAssembler::kPendingMax + 10, 0xFF));
    CHECK(assembler.appendChecked(one).code == ErrorCode::Format);
}

TEST_CASE("FrameCipher: meze otevreneho textu 1 .. 65 519 B") {
    FrameCipher sender = cipherWithKey(7);
    FrameCipher receiver = cipherWithKey(7);
    CHECK(sender.seal({}).error().code == ErrorCode::InvalidArgument);
    CHECK(sender.seal(std::vector<uint8_t>(kFramePlaintextMax + 1, 1)).error().code == ErrorCode::InvalidArgument);
    CHECK(sender.counter() == 0);   // odmitnuty ramec citac neposune

    const Result<std::vector<uint8_t>> smallest = sender.seal(std::vector<uint8_t>(1, 0x55));
    REQUIRE(smallest.ok());
    CHECK(smallest.value().size() == 2 + 17);
    const Result<std::vector<uint8_t>> largest = sender.seal(std::vector<uint8_t>(kFramePlaintextMax, 0x66));
    REQUIRE(largest.ok());
    CHECK(largest.value().size() == 2 + 65535);
    CHECK(largest.value()[0] == 0xFF);
    CHECK(largest.value()[1] == 0xFF);

    REQUIRE(receiver.open(messageOf(smallest.value())).ok());
    const Result<std::vector<uint8_t>> opened = receiver.open(messageOf(largest.value()));
    REQUIRE(opened.ok());
    CHECK(opened.value().size() == kFramePlaintextMax);
    CHECK(receiver.counter() == 2);
}

TEST_CASE("FrameCipher: sifrovy ramec mimo meze, pozmeneny a prehrany") {
    FrameCipher sender = cipherWithKey(9);
    FrameCipher receiver = cipherWithKey(9);
    // Kratsi nez 17 B (jen znacka = prazdny otevreny text) je chyba delky, ne znacky.
    CHECK(receiver.open({}).error().code == ErrorCode::Format);
    CHECK(receiver.open(std::vector<uint8_t>(16, 0)).error().code == ErrorCode::Format);
    CHECK(receiver.open(std::vector<uint8_t>(65536, 0)).error().code == ErrorCode::Format);
    CHECK(receiver.counter() == 0);

    const std::vector<uint8_t> first = messageOf(sender.seal(std::vector<uint8_t>{1, 2, 3}).value());
    std::vector<uint8_t> tampered = first;
    tampered[1] ^= 0x04;
    CHECK(receiver.open(tampered).error().code == ErrorCode::VerificationFailed);
    REQUIRE(receiver.open(first).ok());
    CHECK(receiver.open(first).error().code == ErrorCode::VerificationFailed);   // prehrani

    // Ramec jineho smeru (jiny klic) se neotevre.
    FrameCipher other = cipherWithKey(10);
    const std::vector<uint8_t> foreign = messageOf(other.seal(std::vector<uint8_t>{1}).value());
    CHECK(receiver.open(foreign).error().code == ErrorCode::VerificationFailed);

    FrameCipher empty;
    CHECK(empty.seal(std::vector<uint8_t>{1}).error().code == ErrorCode::InvalidArgument);
    CHECK(empty.open(first).error().code == ErrorCode::InvalidArgument);
}
