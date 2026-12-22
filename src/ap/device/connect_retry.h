// @component ap_device
// @purpose   Opakovani v ap_device: odklad dalsi vymeny `route` po nezdaru a cekani na probihajici pokus o spojeni k temuz protejsku.
// @depends   -
// @thread    any
#pragma once

#include <ithaca/ap/device/device.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <thread>

namespace ithaca::ap::device {

inline constexpr int kExchangeRetryFirstMs = 1000;   // prvni odklad vymeny `route` po nezdaru
inline constexpr int kInProgressFirstMs = 25;         // prvni pauza pri InProgress
inline constexpr int kInProgressMaxMs = 400;          // strop pauzy pri InProgress

// Odklad dalsi vymeny `route` po `failures` (>= 1; mene = jako 1) nezdarech za sebou v ms: 1 s, 2 s,
// 4 s ... nejvys max(1 s, cap_ms) - cap_ms je bezny interval vymeny, takze trvale odmitajici protejsek
// se nezkousi casteji nez drive. Nezdar hned po pripojeni protejsku je bezny (PeerOffline, Timeout,
// nebo k nemu prave bezi jiny pokus o spojeni, napr. zkouska `punch`).
inline int exchangeRetryDelayMs(int failures, int cap_ms) {
    const int cap = std::max(kExchangeRetryFirstMs, cap_ms);
    int       delay = kExchangeRetryFirstMs;
    for (int index = 1; index < failures && delay < cap; ++index) delay = delay > cap / 2 ? cap : delay * 2;
    return std::min(delay, cap);
}

// Odmitnuti relay nebo neplatny cil (NotAllowed, Invalid, Throttled, Unavailable): kratky odklad by jen
// spotreboval limity relay, dalsi vymena az za cely interval.
inline bool isRelayRefusal(ConnectFailure failure) {
    return failure == ConnectFailure::NotAllowed || failure == ConnectFailure::Invalid ||
           failure == ConnectFailure::Throttled || failure == ConnectFailure::Unavailable;
}

// Odklad dalsi vymeny `route` v ms po vysledku pokusu: uspech = interval_ms; odmitnuti relay
// (isRelayRefusal) = interval_ms; jiny nezdar = exchangeRetryDelayMs(failures, interval_ms), kde
// `failures` uz zahrnuje tento nezdar.
inline int nextExchangeDelayMs(bool exchanged, ConnectFailure failure, int failures, int interval_ms) {
    if (exchanged || isRelayRefusal(failure)) return interval_ms;
    return exchangeRetryDelayMs(failures, interval_ms);
}

// Zavola `attempt(timeout_ms, failure)` (jako Device::connectTo s ConnectFailure) a dokud vraci
// ConnectFailure::InProgress (k protejsku uz bezi jiny pokus, napr. vymena `route`), pocka 25 ms,
// 50 ms ... nejvys 400 ms a zkusi znovu se zbytkem meze `timeout_ms`. `failure` se na zacatku nuluje
// a nese duvod posledniho pokusu; po vycerpani meze je vysledkem posledni pokus (Busy / InProgress),
// ne nova chyba. `pause(ms)` ceka (sleepMs; testy ho nahradi). Nic neloguje: InProgress je bezny
// soubeh a volajici hlasi jen konecny vysledek. Vlakno: volajiciho (blokuje).
template <typename Attempt, typename Pause>
Result<std::unique_ptr<Session>> connectWaitingInProgress(int timeout_ms, ConnectFailure& failure, Attempt attempt,
                                                          Pause pause) {
    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
    failure = ConnectFailure::None;
    Result<std::unique_ptr<Session>> opened = attempt(timeout_ms, failure);
    const auto left = [&] { return std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count(); };
    for (int delay_ms = kInProgressFirstMs; !opened.ok() && failure == ConnectFailure::InProgress;
         delay_ms = std::min(delay_ms * 2, kInProgressMaxMs)) {
        if (left() <= delay_ms) break;
        pause(delay_ms);
        const auto rest = left();   // po pauze znovu: pod zatizenim muze spanek trvat dele
        if (rest <= 0) break;
        failure = ConnectFailure::None;
        opened = attempt(static_cast<int>(rest), failure);
    }
    return opened;
}

// Vychozi `pause` pro connectWaitingInProgress.
inline void sleepMs(int delay_ms) { std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms)); }

}  // namespace ithaca::ap::device
