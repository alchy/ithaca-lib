// @component tasks
// @purpose   Sluzba: dlouho zijici objekt s vlastni smyckou, prikazy dovnitr za behu a nemennymi snimky stavu ven.
// @depends   core, hooks
// @thread    any
//
// NENI RT-SAFE: Mailbox zamyka a alokuje, Published meni shared_ptr, pauza spi na podminkove
// promenne. Na audio ceste se sluzba NESMI pouzit (docs/architecture.md, kap. 7.4).
//
// Sluzba zije UVNITR jednoho modulu. Jeji smycka bezi jako uloha spravce uloh (dedicated_thread),
// takze je videt v seznamu uloh a jde zastavit stejne, ale nedrzi zadne zamky dat - prikazy
// prijima za behu, proto se jeji ovladace nezamykaji vubec.
//
// Smycka sluzby (cela - nic skryteho v ni neni):
//
//   onStart()
//   opakuj, dokud neprisel stop():
//       prikazy = schranka.take()   -> pro kazdy onCommand(prikaz)
//       kdyz uplynul interval       -> onTick()        (i behem pauzy a cekani)
//       kdyz je pauza               -> spi, dokud neprijde prikaz, resume nebo tik; pokracuj
//       vysledek = step()
//           Continue -> dal
//           Wait     -> hotovo pro ted; spi, dokud neprijde prikaz nebo tik
//           Finished / Failed -> konec smycky
//   onStop()
//
// Kdyz sluzba spi (pauza, Wait), vraci sva vlakna do rozpoctu spravce uloh (JobContext::idleBegin)
// a pred dalsim krokem si je vezme zpet - strop vlaken (rozhodnuti D7) tak plati i pro sluzby.
//
// ZIVOTNOST: trida odvozena od Service MUSI ve svem destruktoru zavolat stopAndWait(). Smycka
// vola virtualni metody odvozene tridy; kdyby bezela jeste v destruktoru zakladni tridy, volala
// by uz zanikly objekt.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/hooks/command.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/service.h>
#include <ithaca/hooks/state.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/mailbox.h>
#include <ithaca/tasks/published.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::tasks {

// Co ma smycka udelat po jednom kroku.
enum class StepResult : uint8_t {
    Continue,   // hned dalsi krok
    Wait,       // neni co pocitat; spi, dokud neprijde prikaz
    Finished,   // prace je hotova, smycka skonci (faze Stopped)
    Failed,     // chyba, smycka skonci (faze Failed; text nastav pres setError)
};

// Nastaveni sluzby.
struct ServiceOptions {
    std::string label;                   // popisek v seznamu uloh, anglicky
    std::string kind = "service";        // druh ulohy (filtr, limity)
    int threads = 1;                     // kolik vlaken ze stropu sluzba zabira, kdyz pocita
    int tick_interval_ms = 0;            // > 0: onTick() nejvys jednou za tento interval
};

// Zivotni cyklus a smycka sluzby bez typu stavu a prikazu. Aplikace pouziva sablonu Service nize.
class ServiceCore : public hooks::IServiceControl {
public:
    // Sluzbu jen pripravi, nic nespousti. `jobs` musi sluzbu prezit. Vlakno: libovolne. Chybu nehlasi.
    ServiceCore(JobManager& jobs, ServiceOptions options);
    // Smycka uz musi byt zastavena (odvozena trida vola stopAndWait() ve svem destruktoru).
    ~ServiceCore() override;

    ServiceCore(const ServiceCore&) = delete;
    ServiceCore& operator=(const ServiceCore&) = delete;

    // Pozada o spusteni smycky (zaradi ji jako ulohu). Vlakno: libovolne, neblokuje.
    // Chyby: Busy (uz bezi nebo jeste dobiha), Cancelled (spravce uloh se ukoncuje).
    Status start() override;
    // Pozada o pozastaveni: step() se nevola, prikazy se dal prijimaji (onCommand).
    // Vlakno: libovolne, neblokuje. Chybu nehlasi.
    void pause() override;
    // Pozada o pokracovani po pauze. Vlakno: libovolne, neblokuje. Chybu nehlasi.
    void resume() override;
    // Pozada o zastaveni; na dobeh smycky NECEKA. Vlakno: libovolne, neblokuje. Chybu nehlasi.
    void stop() override;
    // Aktualni stav. Vlakno: libovolne (GUI jednou za snimek), kratky zamek. Chybu hlasi polem error.
    hooks::ServiceStatus status() const override;

    // Pozada o zastaveni a POCKA, az smycka skonci (nejdele timeout_ms; zaporne = bez limitu).
    // Vraci true, kdyz smycka nebezi. NE Z GUI VLAKNA uprostred prace (ceka na dobeh kroku).
    bool stopAndWait(int timeout_ms = -1);

    // Cislo ulohy, pod kterou smycka bezi (0 = jeste nebyla spustena). Vlakno: libovolne. Chybu nehlasi.
    hooks::JobId jobId() const;

protected:
    // -- pise autor sluzby; vse bezi na vlakne sluzby --

    // Priprava pred prvnim krokem (nacteni vstupu, spusteni pracovniho procesu).
    // Chyba = sluzba prejde do Failed a onStop() se nevola.
    virtual Status onStart(JobContext& context) = 0;
    // JEDNA iterace vypoctu; ma byt kratka (mezi kroky se prijimaji prikazy a hlida stop).
    virtual StepResult step(JobContext& context) = 0;
    // Uklid po skonceni smycky (posledni zapis vystupu, zastaveni pracovniho procesu).
    virtual void onStop() {}
    // Pravidelny tik (ServiceOptions::tick_interval_ms), i behem pauzy a cekani - napr. zapis
    // odlozeneho stavu vystupniho souboru.
    virtual void onTick() {}

    // Text chyby pro ServiceStatus::error; volat pred `return StepResult::Failed`.
    // Vlakno: sluzby. Chybu nehlasi.
    void setError(std::string message);
    // Probudi spici smycku (vola post() sablony). Vlakno: libovolne, neblokuje. Chybu nehlasi.
    void wake();
    // Poradove cislo posledniho prikazu predaneho do onCommand(); UVNITR onCommand() je to cislo
    // prave zpracovavaneho prikazu. Vlakno: sluzby. Chybu nehlasi.
    uint64_t takenCommand() const { return taken_command_; }
    // Zapamatuje cislo prikazu, ktery se prave predava do onCommand() (vola sablona Service).
    // Vlakno: sluzby. Chybu nehlasi.
    void noteCommand(uint64_t number) { taken_command_ = number; }
    // Zapise do stavu verzi noveho snimku a cislo prikazu, ktery snimek odrazi. Vlakno: sluzby.
    void notePublished(uint64_t version, uint64_t applied_command);

private:
    // Vybere prikazy ze schranky, preda je onCommand() a vrati cislo posledniho (0 = nic neprislo).
    // Implementuje sablona Service, ktera zna typ prikazu.
    virtual uint64_t drainCommands() = 0;

    struct Shared;                              // stav sdileny se smyckou a hackem zruseni
    // Smycka sluzby; bezi jako funkce ulohy.
    JobResult run(JobContext& context);
    // Uspi smycku do probuzeni nebo do dalsiho tiku.
    void sleepUntilWake(JobContext& context);

    JobManager&             jobs_;
    ServiceOptions          options_;
    std::shared_ptr<Shared> shared_;
    uint64_t                taken_command_ = 0;   // jen vlakno sluzby
    std::string             pending_error_;       // jen vlakno sluzby
};

// Sluzba s typem stavu a prikazu. Typy State a Command definuje modul a NESMEJI modul opustit;
// ven mluvi sluzba jen souborem (workflow::ArtifactOutput).
template <class State, class Command>
class Service : public ServiceCore, public hooks::IStateStream<State>, public hooks::ICommandQueue<Command> {
public:
    // Viz ServiceCore. Vlakno: libovolne. Chybu nehlasi.
    Service(JobManager& jobs, ServiceOptions options) : ServiceCore(jobs, std::move(options)) {}

    // Odesle prikaz dovnitr sluzby ZA BEHU (zmena parametru bez restartu) a vrati jeho poradove
    // cislo. Prikaz odeslany zastavene sluzbe pocka ve schrance na dalsi start.
    // Vlakno: libovolne, neblokuje. Chybu nehlasi.
    uint64_t post(Command command) override {
        const uint64_t number = mailbox_.post(std::move(command));
        wake();
        return number;
    }

    // Posledni publikovany nemenny snimek (nullptr, dokud sluzba nic nepublikovala).
    // Vlakno: libovolne; nikdy neceka na vypocet. Chybu nehlasi.
    std::shared_ptr<const State> latest() const override { return published_.latest(); }
    // Verze posledniho snimku (0 = jeste nic). Vlakno: libovolne. Chybu nehlasi.
    uint64_t version() const override { return published_.version(); }

protected:
    // Uprav vnitrni stav sluzby podle prikazu (napr. cil kotvy). Vlakno: sluzby.
    virtual void onCommand(const Command& command) = 0;

    // Vyda novy snimek. Stav ohlasi, ze snimek odrazi vsechny prikazy predane do onCommand().
    // Vlakno: sluzby. Chybu nehlasi.
    void publish(std::shared_ptr<const State> state) { publish(std::move(state), takenCommand()); }
    // Vyda novy snimek a rekne, ktery prikaz uz odrazi (sluzba nad pracovnim procesem: cislo,
    // ktere proces potvrdil v udalosti `state`). Vlakno: sluzby. Chybu nehlasi.
    void publish(std::shared_ptr<const State> state, uint64_t applied_command) {
        const uint64_t version = published_.publish(std::move(state));
        notePublished(version, applied_command);
    }

private:
    uint64_t drainCommands() final {
        std::vector<Command> commands;
        uint64_t last_number = 0;
        if (!mailbox_.take(commands, last_number)) return 0;
        // Cisla prikazu jdou po sobe; posledni vybrany ma cislo last_number.
        uint64_t number = last_number - commands.size() + 1;
        for (const Command& command : commands) {
            noteCommand(number++);
            onCommand(command);
        }
        return last_number;
    }

    Mailbox<Command> mailbox_;
    Published<State> published_;
};

}  // namespace ithaca::tasks
