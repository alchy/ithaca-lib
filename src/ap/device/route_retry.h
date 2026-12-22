// @component ap_device
// @purpose   Odklad dalsi vymeny `route` s protejskem po nezdaru: kratky a rostouci, at cerstve pripojeny pocitac uctu nececka cely interval.
// @depends   -
// @thread    any
//
// Nezdar hned po pripojeni protejsku je bezny (relay ho jeste nema jako registrovane zarizeni,
// handshake nedobehl): dalsi pokus za 1 s, pak 2, 4, ... s, nejvys `cap_ms` (bezny interval vymeny,
// takze trvale odmitajici protejsek se nezkousi casteji nez drive; nikdy pod 1 s).
#pragma once

#include <algorithm>

namespace ithaca::ap::device {

inline constexpr int kExchangeRetryFirstMs = 1000;

// Odklad po `failures` (>= 1) nezdarech za sebou v ms.
inline int exchangeRetryDelayMs(int failures, int cap_ms) {
    const int cap = std::max(kExchangeRetryFirstMs, cap_ms);
    int       delay = kExchangeRetryFirstMs;
    for (int index = 1; index < failures && delay < cap; ++index) delay = delay > cap / 2 ? cap : delay * 2;
    return std::min(delay, cap);
}

}  // namespace ithaca::ap::device
