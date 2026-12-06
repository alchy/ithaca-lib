// @component tasks
// @purpose   Spravce uloh na pozadi: soubeh se stropem vlaken, fronta, priority, zamky dat, doruceni vysledku v pump().
// @depends   core, hooks
// @thread    any
//
// NENI RT-SAFE: zamyka a alokuje. Na audio vlakne se nic odtud nevola.
//
// Zakladni pravidlo: VLAKNO GUI NIKDY NECEKA NA VYPOCET. Vse, co GUI vola (submit, cancel, list,
// lockOf, pump), drzi nejvys kratky zamek nad malou strukturou.
//
// Jak to funguje:
//   - submit() zaradi ulohu do fronty. Uloha se spusti na vlastnim vlakne, jakmile (1) nikdo
//     nedrzi jeji klice dat, (2) neni vycerpan limit jejiho druhu a (3) je volny ROZPOCET VLAKEN.
//   - Rozpocet vlaken (rozhodnuti D7): soucet JobSpec::threads vsech prave pocitajicich uloh
//     nikdy neprekroci strop maxParallel() (vychozi polovina jader). Uloha, ktera spi a nepocita
//     (sluzba cekajici na prikaz), rozpocet docasne vraci pres JobContext::idleBegin/idleEnd.
//   - Poradi ve fronte: nejdriv sluzby (dedicated_thread), pak vyssi priorita, pak poradi podani.
//     Uloha cekajici na zamek NEBRZDI pozdejsi ulohy nad jinymi daty. Uloha cekajici na rozpocet
//     pozdejsi ulohy brzdi (jinak by velka uloha nikdy neprisla na radu).
//   - Zamky (JobSpec::locks) jsou vylucne klice dat s presnou shodou. Jediny ucel: dve ulohy
//     nesmeji soucasne pracovat nad stejnymi daty. GUI podle lockOf() zamkne JEN ovladace nad
//     temito daty; cele okno se nezamyka nikdy.
//   - Konec ulohy: stav (Succeeded / Failed / Cancelled) je v list() videt HNED, jak uloha
//     dobehne, a hned se uvolni jeji zamky. Funkce on_done se ale vola az v pump() - na vlakne,
//     ktere pump() vola (GUI) - v poradi, v jakem ulohy skoncily, a pro kazdou ulohu prave jednou
//     (i pro zrusenou ve fronte a pro nahrazenou pres replace_key).
//   - Po doruceni zmizi ze seznamu ulohy Succeeded a Cancelled; uloha Failed zustava, dokud ji
//     uzivatel neodklidi (dismiss).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/progress.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace ithaca::tasks {

class JobManager;

// Dostane funkce ulohy. Metody smi volat vlakno ulohy (prubeh) a spravce (zruseni).
// Samostatne vytvoreny objekt (bez spravce) slouzi testum a programum prikazove radky.
class JobContext {
public:
    // `threads` = kolik vlaken ma uloha pridelenych (viz threads()). Chybu nehlasi.
    explicit JobContext(int threads = 1);
    ~JobContext();
    JobContext(const JobContext&) = delete;
    JobContext& operator=(const JobContext&) = delete;

    // -- prubeh (vlakno ulohy); vse jen kratky zamek, chybu nehlasi --

    // Nastavi celkovy rozsah prace (0 = neznamy). Vlakno: ulohy.
    void setTotal(int64_t total);
    // Nastavi pocet hotovych jednotek. Vlakno: ulohy.
    void setDone(int64_t done);
    // Pricte hotove jednotky. Vlakno: ulohy.
    void step(int64_t count = 1);
    // Nastavi kratke jmeno faze, anglicky ("decode"). Vlakno: ulohy.
    void setPhase(const std::string& phase);
    // Nastavi zpravu pro uzivatele, anglicky. Vlakno: ulohy.
    void setMessage(const std::string& message);
    // Nastavi doplnkovy udaj prubehu; `key` musi byt staticky retezec. Vlakno: ulohy.
    void setValue(const char* key, double value);
    // Nastavi cestu k uplnemu vystupu ulohy (JobInfo::log_path). Vlakno: ulohy.
    void setLogPath(const std::string& path);
    // Kopie prubehu. Vlakno: libovolne. Chybu nehlasi.
    hooks::Progress progress() const;
    // Cesta k logu ulohy. Vlakno: libovolne. Chybu nehlasi.
    std::string logPath() const;

    // -- zruseni --

    // true = nekdo pozadal o zruseni. Uloha se MUSI ptat pravidelne (zruseni je kooperativni)
    // a po zruseni se co nejdriv vratit. Vlakno: libovolne. Chybu nehlasi.
    bool cancelled() const noexcept { return cancel_.load(std::memory_order_acquire); }
    // Ukazatel na priznak zruseni pro funkce, ktere ho chteji sledovat samy (Process::wait).
    // Plati po dobu zivota kontextu. Vlakno: libovolne. Chybu nehlasi.
    const std::atomic<bool>* cancelFlag() const noexcept { return &cancel_; }
    // Pozada o zruseni a zavola hacek zruseni. Vola spravce uloh; primo jen testy a programy
    // bez spravce. Vlakno: libovolne, neblokuje (hacek musi byt kratky). Chybu nehlasi.
    void requestCancel();
    // Hacek zruseni: zavola se (na vlakne, ktere rusi) hned pri zadosti o zruseni, aby se uloha
    // spici na podminkove promenne probudila. Hacek musi byt kratky a nesmi blokovat. Prazdna
    // funkce hacek zrusi; volani pocka na prave bezici hacek, takze po navratu uz se stary
    // hacek nezavola. Vlakno: ulohy. Chybu nehlasi.
    void setCancelHook(std::function<void()> hook);

    // -- rozpocet vlaken --

    // Kolik vlaken ma uloha pridelenych (JobSpec::threads orezane stropem spravce). Tolik vlaken
    // smi uloha sama pouzit a toto cislo preda podprocesu (ITHACA_THREADS).
    // Vlakno: libovolne. Chybu nehlasi.
    int threads() const noexcept { return threads_.load(std::memory_order_acquire); }
    // Uloha jde spat a nepocita (ceka na prikaz, na data): vrati sva vlakna do rozpoctu.
    // Vlakno: ulohy. Chybu nehlasi. Bez spravce nic nedela.
    void idleBegin();
    // Uloha se budi a chce znovu pocitat: POCKA, az budou jeji vlakna v rozpoctu volna (ma prednost
    // pred ulohami ve fronte). NE Z GUI VLAKNA - blokuje. Chybu nehlasi. Bez spravce nic nedela.
    void idleEnd();

    // Cislo ulohy (0 u samostatneho kontextu). Vlakno: libovolne. Chybu nehlasi.
    hooks::JobId id() const noexcept { return id_; }

private:
    friend class JobManager;
    struct ManagerLink;                       // spojeni se spravcem (job_manager.cpp)

    mutable std::mutex    mutex_;             // chrani progress_ a log_path_
    hooks::Progress       progress_;
    std::string           log_path_;
    std::atomic<bool>     cancel_{false};
    std::atomic<int>      threads_{1};
    hooks::JobId          id_ = 0;
    std::mutex            hook_mutex_;        // chrani hook_ a drzi se po dobu jeho volani
    std::function<void()> hook_;
    std::unique_ptr<ManagerLink> link_;       // nullptr = samostatny kontext
};

// Vysledek ulohy. error.ok() = uspech.
struct JobResult {
    Error       error;
    std::string result_path;   // kam uloha zapsala vysledek (nepovinne)
    std::string data_json;     // mala data vysledku jako text JSON (nepovinne)
};

// Vysledek "zruseno" pro ulohu, ktera zjistila cancelled(). Vlakno: libovolne. Chybu nehlasi.
JobResult cancelledResult();
// Vysledek s chybou. Vlakno: libovolne. Chybu nehlasi.
JobResult failedResult(ErrorCode code, std::string message);

// Popis podavane ulohy.
struct JobSpec {
    std::string label;                   // "Fit head" - anglicky, GUI prelozi
    std::string kind;                    // "fit", "export" - pro filtr a limity druhu
    std::vector<std::string> locks;      // vylucne klice dat; sluzby je nechavaji prazdne
    int  priority = 0;                   // vyssi cislo jde ve fronte driv
    int  threads = 1;                    // kolik vlaken ze stropu uloha zabere (orizne se na 1..strop)
    bool cancellable = true;             // false = BEZICI ulohu nejde prerusit (GUI neukaze Zrusit)
    std::string replace_key;             // "posledni vyhrava": nova uloha zrusi CEKAJICI ulohy se
                                         // stejnym klicem; bezici dobehne
    bool may_abandon = false;            // pri ukonceni se na ulohu neceka dele nez limit (zavreni MIDI portu)
    bool reject_if_busy = false;         // true = pri kolizi zamku hned vrat chybu Busy; false = cekej ve fronte
    bool dedicated_thread = false;       // dlouho zijici sluzba: ve fronte ma prednost pred ulohami
};

// Funkce ulohy: bezi na vlakne ulohy. Vyhozena vyjimka se zachyti a uloha skonci Failed (Internal).
using JobFn = std::function<JobResult(JobContext&)>;
// Doruceni vysledku: vola se v pump() na vlakne, ktere pump() vola. Smi podat dalsi ulohu.
using DoneFn = std::function<void(const hooks::JobInfo&, const JobResult&)>;

class JobManager {
public:
    // `max_parallel` <= 0 = vychozi strop (defaultThreadLimit(): polovina jader, nejmene 1).
    // Vlakno: libovolne. Chybu nehlasi.
    explicit JobManager(int max_parallel = 0);

    // Zrusi vse a pocka na vlakna uloh; na ulohy s may_abandon ceka nejvys abandonTimeoutMs()
    // a pak je opusti (dobehnou samy, vysledek se zahodi). Nedorucene vysledky se zahodi.
    // NE Z GUI VLAKNA uprostred prace (pri ukoncovani aplikace ano - viz requestShutdown).
    ~JobManager();

    JobManager(const JobManager&) = delete;
    JobManager& operator=(const JobManager&) = delete;

    // -- nastaveni; vlakno libovolne, neblokuje, chybu nehlasi --

    // Zmeni strop vlaken (nejmene 1). Bezici ulohy se neprerusi; nove startuji podle noveho stropu.
    void setMaxParallel(int max_parallel);
    // Aktualni strop vlaken.
    int  maxParallel() const;
    // Nejvys `max_running` soucasne bezicich uloh daneho druhu (napr. "nn" = 1: jeden model v pameti).
    // max_running <= 0 limit zrusi.
    void setKindLimit(const std::string& kind, int max_running);
    // Jak dlouho destruktor a waitShutdown cekaji na ulohy s may_abandon (vychozi 2000 ms).
    void setAbandonTimeoutMs(int timeout_ms);

    // -- vlakno GUI; nic z toho neblokuje --

    // Zaradi ulohu a vrati jeji cislo. Vlakno: libovolne (i z on_done a z jine ulohy).
    // Chyby: InvalidArgument (prazdna funkce), Busy (reject_if_busy a klic dat drzi nebo na nej
    // ceka jina uloha), Cancelled (spravce se ukoncuje).
    Result<hooks::JobId> submit(const JobSpec& spec, JobFn fn, DoneFn on_done = {});

    // Pozada o zruseni. Cekajici uloha se zrusi hned; bezici dostane priznak (stav Cancelling)
    // a skonci, az si ho precte. Bezici uloha s cancellable = false se neprerusi.
    // Vlakno: libovolne. Chybu nehlasi (nezname cislo se ignoruje).
    void cancel(hooks::JobId id);
    // Pozada o zruseni vsech uloh. Vlakno: libovolne. Chybu nehlasi.
    void cancelAll();

    // Odklidi DOKONCENOU a dorucenou ulohu ze seznamu (typicky Failed po precteni chyby).
    // Vlakno: libovolne. Chybu nehlasi (nedokoncena nebo neznama uloha se ignoruje).
    void dismiss(hooks::JobId id);

    // Snimek vsech uloh pro widget seznamu uloh, v poradi podani. `out` se prepise.
    // Vlakno: libovolne (GUI jednou za snimek). Chybu nehlasi.
    void list(std::vector<hooks::JobInfo>& out) const;

    // Drzi nekdo tento klic dat? Stejna odpoved jako hooks::lockFromJobs(list(), key): prvni
    // bezici uloha, ktera klic drzi. Vlakno: libovolne (GUI). Chybu nehlasi.
    hooks::LockInfo lockOf(const std::string& data_key) const;

    // Jednou za snimek: doruci vysledky dokoncenych uloh (zavola on_done na volajicim vlakne,
    // v poradi dokonceni) a vrati jejich pocet. Na zadnou ulohu neceka.
    // Vlakno: GUI (vzdy stejne vlakno). Chybu nehlasi.
    int pump();

    // -- konec aplikace --

    // true = zadna uloha neceka ani nebezi. Vlakno: libovolne. Chybu nehlasi.
    bool idle() const;
    // Zrusi vse a dalsi ulohy odmita; NECEKA. Vlakno: libovolne. Chybu nehlasi.
    void requestShutdown();
    // Ceka nejdele `timeout_ms` (zaporne = bez limitu), az dobehnou vlakna uloh. Vraci true, kdyz
    // zadne vlakno nezbylo. NE Z GUI VLAKNA behem prace; jen pri ukoncovani aplikace.
    bool waitShutdown(int timeout_ms);

    // -- mereni (testy, diagnostika); vlakno libovolne, chybu nehlasi --

    // Kolik vlaken rozpoctu je prave zabrano.
    int usedThreads() const;
    // Nejvyssi hodnota usedThreads() od vzniku spravce. Nikdy neprekroci nejvyssi strop, jaky platil.
    int peakThreads() const;

    // Vnitrni sdileny stav (definice v job_manager.cpp); drzi ho i vlakna uloh, takze prezije spravce.
    struct Core;

private:
    std::shared_ptr<Core> core_;
};

}  // namespace ithaca::tasks
