// @component ap_transport
// @purpose   LinkRunner: vlakno jednoho spojeni - otevira linku, preleva bajty mezi ni a automatem bez I/O, vola casovace, opakuje pokusy s rostouci prodlevou.
// @depends   core, crypto
// @thread    any
//
// Jedine misto pod L6, kde protokol ap vytvari vlakno (docs/ap/design.md, A1 bod 3: sit a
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

#include <ithaca/ap/transport/link.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/x25519.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace ithaca::ap::transport {

// Milisekundy od 1. 1. 1970 UTC z hodin systemu - cas, ktery runner predava automatum.
uint64_t systemNowMs() noexcept;

// Opakovani pokusu o spojeni (docs/ap/design.md, A3: 1 -> 2 -> 4 ... nejvys 30 s).
struct ReconnectPolicy {
    bool   enabled = false;        // false = jediny pokus, po konci linky runner skonci
    int    first_delay_ms = 1000;
    int    max_delay_ms = 30000;
    double jitter = 0.2;           // skutecna prodleva = zaklad * (1 +- jitter), nahodne
};

// Aktivni role relay uzlu v Active-Passive rezimu.
enum class RelayRole : uint8_t { Primary, Secondary };
// "primary" / "secondary". Vlakno: libovolne, RT-SAFE.
const char* relayRoleName(RelayRole role) noexcept;

// Koncovy bod jednoho relay serveru s vlastnim pripnutym klicem sluzby (nikdy nesdilenym).
struct RelayEndpoint {
    std::string                            host;
    std::optional<crypto::X25519PublicKey> service_key;
};

// Politika Active-Passive prepinani mezi primarnim a volitelnym sekundarnim relayem.
// Primarni relay ma vzdy prioritu; po `failover_after_failures` selhanich primaru v rade
// prepne na sekundar a po `primary_probe_ms` na sekundaru oznaci navrat na primarni uzel.
struct RelayFailoverPolicy {
    int      failover_after_failures = 3;   // pocet selhani primaru v rade pred prepnutim
    uint64_t primary_probe_ms = 300000;     // interval navratove sondy na primar (5 min)
};

// Stavovy automat Active-Passive failoveru bez I/O (sdileny LinkRunnerem i unit testy).
class RelayFailover {
public:
    explicit RelayFailover(RelayEndpoint primary = {}, std::optional<RelayEndpoint> secondary = std::nullopt,
                           RelayFailoverPolicy policy = {});

    bool                                hasSecondary() const noexcept { return secondary_.has_value(); }
    RelayRole                           activeRole() const noexcept { return active_; }
    const RelayEndpoint&                activeEndpoint() const noexcept;
    const RelayEndpoint&                primary() const noexcept { return primary_; }
    const std::optional<RelayEndpoint>& secondary() const noexcept { return secondary_; }
    const RelayFailoverPolicy&          policy() const noexcept { return policy_; }
    int                                 consecutivePrimaryFailures() const noexcept { return consecutive_primary_failures_; }
    uint64_t                            secondarySinceMs() const noexcept { return secondary_since_ms_; }
    bool                                isPrimaryUntrusted() const noexcept { return primary_untrusted_; }

    void     onConnectSuccess(uint64_t now_ms) noexcept;
    void     onConnectFailure(uint64_t now_ms) noexcept;
    void     markPrimaryUntrusted(uint64_t now_ms) noexcept;
    bool     shouldProbePrimary(uint64_t now_ms) const noexcept;
    uint64_t nextPrimaryProbeMs() const noexcept;
    void     beginPrimaryProbe() noexcept;
    void     startOnSecondary(uint64_t now_ms) noexcept;

private:
    RelayEndpoint                primary_;
    std::optional<RelayEndpoint> secondary_;
    RelayFailoverPolicy          policy_;
    RelayRole                    active_ = RelayRole::Primary;
    int                          consecutive_primary_failures_ = 0;
    uint64_t                     secondary_since_ms_ = 0;
    bool                         primary_untrusted_ = false;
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
    // Zmena aktivniho relay uzlu (Primary / Secondary) pri Active-Passive failoveru.
    virtual void relayRoleChanged(RelayRole role) { (void)role; }
    // true = primarni relay selhal pri kryptografickem overeni pinu/DNS a nesmi se dale pouzivat.
    virtual bool isPrimaryUntrusted() { return false; }
};

class LinkRunner {
public:
    // `handler` musi runner prezit. Nic nespousti.
    LinkRunner(LinkOpener opener, LinkHandler& handler, ReconnectPolicy policy);
    // Varianta s Active-Passive sekundarnim relayem (vlastni otvirak a politika failoveru).
    LinkRunner(LinkOpener primary_opener, LinkOpener secondary_opener, LinkHandler& handler, ReconnectPolicy policy,
               RelayFailoverPolicy failover = {}, bool start_on_secondary = false, bool primary_untrusted = false);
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
    // Aktualne aktivni uzel (Primary nebo Secondary). Vlakno: libovolne.
    RelayRole activeRelayRole() const noexcept { return active_role_.load(); }

private:
    void run();
    void serve(Link& link, int attempt);
    void runTasks();
    bool waitForRetry(int delay_ms);

    LinkOpener      opener_;
    LinkOpener      secondary_opener_;
    LinkHandler&    handler_;
    ReconnectPolicy policy_;
    RelayFailover   failover_;
    std::atomic<RelayRole> active_role_{RelayRole::Primary};
    bool            probing_primary_ = false;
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

}  // namespace ithaca::ap::transport
