// @component apssh_secure
// @purpose   Ramce obalu: delka 2 B + zprava Noise, skladani ramcu z proudu bajtu a sifra smeru s mezemi a vymenou klice.
// @depends   core
// @thread    any
//
// ramec = delka (2 B, big-endian) || zprava Noise           apssh-protocol.md, kap. 6
// Sifrovany ramec: otevreny text 1 .. 65 519 B, pridana data prazdna, citac se neprenasi.
// Po ramci s citacem n, pro ktery (n + 1) mod 65536 = 0, odesilatel i prijemce vymeni klic
// smeru (REKEY); citac bezi dal. Vlakno: jedna instance patri jednomu vlaknu; mimo RT.
#pragma once

#include <ithaca/apssh/secure/noise.h>
#include <ithaca/apssh/secure/types.h>
#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ithaca::apssh::secure {

// Bajty ramce na drate: delka || zprava. Chyba: InvalidArgument (zprava delsi nez 65 535 B).
Result<std::vector<uint8_t>> encodeFrame(ByteView noise_message);

// Sklada ramce z proudu bajtu (hranice cteni ze site nenesou vyznam).
class FrameAssembler {
public:
    // Prida prijate bajty.
    void append(ByteView bytes);
    // Dalsi uplna zprava Noise (bez delky), nebo nullopt, kdyz jeste cela neprisla. Zprava smi
    // mit delku 0 - meze hlida volajici.
    std::optional<std::vector<uint8_t>> next();
    // Pocet bajtu, ktere cekaji na doplneni ramce.
    size_t pendingSize() const noexcept { return buffer_.size() - position_; }
    // Zahodi vse (po selhani obalu).
    void clear() noexcept;

private:
    std::vector<uint8_t> buffer_;
    size_t               position_ = 0;
};

// Sifra jednoho smeru s pravidly ramcu: meze delky a vymena klice po 65 536 ramcich.
// Jedna instance bud jen sifruje (odchozi smer), nebo jen desifruje (prichozi smer).
class FrameCipher {
public:
    FrameCipher() noexcept = default;
    explicit FrameCipher(NoiseCipher cipher) noexcept;

    // Citac pristiho ramce.
    uint64_t counter() const noexcept { return cipher_.nonce(); }

    // Zasifruje otevreny text (1 .. 65 519 B) a vrati cely ramec na drat (delka || sifrovy text).
    // Chyba: InvalidArgument (delka mimo meze, sifra bez klice), Internal.
    Result<std::vector<uint8_t>> seal(ByteView plaintext);
    // Desifruje zpravu Noise jednoho ramce (bez delky; 17 .. 65 535 B).
    // Chyba: Format (delka mimo meze), VerificationFailed (neplatna znacka - sifru uz nepouzivat), Internal.
    Result<std::vector<uint8_t>> open(ByteView noise_message);

    // Zaviraci ramec apssh obalu (apssh-protocol.md, kap. 5.5): sifrovany ramec s prazdnym
    // otevrenym textem - zprava Noise je jen znacka (16 B), citac jako u kazdeho jineho ramce.
    // Vraci cely ramec na drat (18 B). Chyba: InvalidArgument (sifra bez klice), Internal.
    Result<std::vector<uint8_t>> sealClosing();
    // Overi zaviraci ramec (zprava Noise presne 16 B). Chyba: Format (jina delka),
    // VerificationFailed (neplatna znacka), Internal.
    Status openClosing(ByteView noise_message);

private:
    Status afterFrame();

    NoiseCipher cipher_;
};

}  // namespace ithaca::apssh::secure
