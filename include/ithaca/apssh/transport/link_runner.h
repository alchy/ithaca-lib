// @component apssh_transport
// @purpose   LinkRunner: vlakno jednoho spojeni - otevira linku, preleva bajty mezi ni a automatem bez I/O, vola casovace, opakuje pokusy s rostouci prodlevou.
// @depends   core
// @thread    any
//
// Jedine misto pod L6, kde protokol apssh vytvari vlakno (docs/apssh/design.md, A1 bod 3: sit a
// vlakna jen L1 a L6). Automaty nad nim (ControlClient, DeviceSession) zustavaji bez I/O: runner
// je obsluhuje pres rozhrani LinkHandler - vsechna jeho volani prichazeji z vlakna runneru, takze
// automat nepotrebuje zamky. Aplikace do vlakna posila ulohy (post) a vysledky cte z front, ktere
// plni handler; z vlakna runneru se do aplikace nic nevola.
//
// Proc vlastni vlakno a ne tasks::Service: smycka musi cekat zaroven na soket a na prikazy
// aplikace (budik soketu); smycka sluzby spi na podminkove promenne schranky a soket by musela
// obchazet dotazovanim. Sprava uloh (rozpocet vlaken, seznam uloh) pro spojeni, ktere vetsinu casu
// spi v poll(), smysl nema. Az L6 dostane vlakno sluzby, bude spojeni ridit pres post().
//
// Smycka (cela):
//   opakuj: linkConnecting -> otevri linku -> (neuspech: linkConnectFailed)
//           uspech: linkOpened; dokud linka zije: ulohy, tick podle nextWakeMs, takeOutput -> send,
//                   poll -> linkMessage / linkClosed
//           konec bez opakovani (politika, wantsReconnect, stop) -> runnerStopped
//           jinak retryScheduled a cekani: 1, 2, 4 ... nejvys 30 s, s nahodnou odchylkou
#pragma once

#include <ithaca/apssh/transport/link.h>
#include <ithaca/core/result.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ithaca::apssh::transport {

// Milisekundy od 1. 1. 1970 UTC z hodin systemu - cas, ktery runner predava automatum.
uint64_t systemNowMs() noexcept;

// Opakovani pokusu o spojeni (docs/apssh/design.md, A3: 1 -> 2 -> 4 ... nejvys 30 s).
struct ReconnectPolicy {
    bool   enabled = false;        // false = jediny pokus, po konci linky runner skonci
    int    first_delay_ms = 1000;
    int    max_delay_ms = 30000;
    double jitter = 0.2;           // skutecna prodleva = zaklad * (1 +- jitter), nahodne
};

// Co runner potrebuje od automatu nad linkou. Vsechna volani z vlakna runneru.
class LinkHandler {
public:
    virtual ~LinkHandler() = default;

    // Zacina pokus cislo `attempt` (od 1; po navazanem spojeni se pocita znovu od 1).
    virtual void linkConnecting(int attempt) = 0;
    virtual void linkConnectFailed(int attempt, ConnectFailure failure, const Error& error) = 0;
    // Linka je otevrena: priprav automat (kazde spojeni zacina novym handshakem). Chyba = linka
    // se hned zavre a prijde linkClosed.
    virtual Status linkOpened(int attempt, const std::string& description, uint64_t now_ms) = 0;
    virtual void linkMessage(ByteView message, uint64_t now_ms) = 0;
    // Zpravy k odeslani (prida do `messages`); vola se po kazde udalosti a uloze.
    virtual void takeOutput(std::vector<std::vector<uint8_t>>& messages) = 0;
    // Kdy nejpozdeji zavolat tick (ms od epochy); 0 = zadny casovac.
    virtual uint64_t nextWakeMs() = 0;
    virtual void tick(uint64_t now_ms) = 0;
    // true = automat skoncil; runner odesle zbyly vystup a linku zavre.
    virtual bool finished() = 0;
    // Aplikace konci (requestStop): rozluc se (vystup se jeste odesle), pak se linka zavre.
    virtual void stopRequested(uint64_t now_ms) = 0;
    // Linka skoncila (po kazdem uspesnem linkOpened prave jednou).
    virtual void linkClosed(const LinkClosed& closed, uint64_t now_ms) = 0;
    // Po konci linky: bylo spojeni navazane az do protokolu nad linkou (pocitadlo pokusu se
    // vynuluje) a ma se zkouset znovu?
    virtual bool wasEstablished() = 0;
    virtual bool wantsReconnect() = 0;
    // Dalsi pokus cislo `attempt` za `delay_ms` (`base_delay_ms` = zaklad bez odchylky).
    virtual void retryScheduled(int attempt, int base_delay_ms, int delay_ms) = 0;
    // Runner konci; dalsi volani uz neprijdou.
    virtual void runnerStopped() = 0;

    // false = pozastavit prijem (zpetny tlak); obnovu ohlas pres LinkRunner::wake().
    virtual bool acceptsInput() { return true; }
    // Kolik bajtu ceka v lince na odeslani (po kazdem kroku smycky).
    virtual void outputBacklog(size_t pending_bytes) { (void)pending_bytes; }
};

class LinkRunner {
public:
    // `handler` musi runner prezit. Nic nespousti.
    LinkRunner(LinkOpener opener, LinkHandler& handler, ReconnectPolicy policy);
    // Pozada o konec a pocka na vlakno.
    ~LinkRunner();
    LinkRunner(const LinkRunner&) = delete;
    LinkRunner& operator=(const LinkRunner&) = delete;

    // Spusti vlakno. Chyba: Busy (uz bezi), Io (budik nebo vlakno nejde vytvorit).
    Status start();
    // Uloha pro vlakno runneru (spusti se pri nejblizsim kroku smycky; behem otevirani linky az
    // po nem). Vraci false, kdyz runner uz skoncil - uloha se pak nespusti. Vlakno: libovolne.
    bool post(std::function<void()> task);
    // Probudi smycku (napr. po uvolneni mista ve fronte prijmu). Vlakno: libovolne.
    void wake() noexcept;
    // Pozada o radny konec; neceka. Vlakno: libovolne.
    void requestStop() noexcept;
    // Pocka na konec vlakna. NE z vlakna runneru.
    void join();
    // Preskoci cekani na dalsi pokus (zmena site); bezici pokus ukonci a zacne novy.
    void reconnectNow() noexcept;
    bool isRunnerThread() const noexcept;

private:
    void run();
    void serve(Link& link, int attempt);
    void runTasks();
    bool waitForRetry(int delay_ms);

    LinkOpener      opener_;
    LinkHandler&    handler_;
    ReconnectPolicy policy_;
    std::thread     thread_;
    std::unique_ptr<net::Waker> cancel_;   // ukonci otevirani linky a cekani na dalsi pokus
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> reconnect_now_{false};
    std::atomic<bool> waiting_{false};     // runner ceka na dalsi pokus (post ho smi probudit)
    std::mutex      mutex_;                // tasks_, accepting_, link_
    std::vector<std::function<void()>> tasks_;
    bool            accepting_ = false;
    bool            started_ = false;
    Link*           link_ = nullptr;
};

}  // namespace ithaca::apssh::transport
