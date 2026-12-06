// @component process
// @purpose   Trvaly pracovni proces pro sluzbu: prikazy s potvrzenim dovnitr, udalosti ven, detekce padu a zaseknuti.
// @depends   core
// @thread    worker
//
// NENI RT-SAFE. Vsechny metody vola JEDNO vlakno - vlakno sluzby, ktera proces vlastni
// (tasks::Service: onStart -> start, onCommand -> send, step -> poll, onStop -> stop).
//
// Co hlida:
//   PAD        proces skonci -> poll() vyda udalost Exited s kodem. Znovu se sam nespousti (zadna
//              smycka restartu): sluzba prejde do Failed, uzivatel da Start a sluzba posle novemu
//              procesu CELY svuj stav prikazem sync - pravdu o parametrech drzi sluzba v C++.
//   ZASEKNUTI  kazdy prikaz ma `id` a proces ho musi potvrdit udalosti ack. Kdyz potvrzeni neprijde
//              do ack_timeout_ms, poll() vyda udalost Stalled ("ack_timeout"). Kdyz se nic nedeje,
//              posila poll() sam prikaz ping, takze zaseknuti se pozna i bez prikazu od uzivatele.
//              Chybejici hello do hello_timeout_ms = Stalled ("hello_timeout").
//   PROTOKOL   jina verze protokolu v hello -> udalost Error s kodem "protocol_mismatch" a proces
//              se ukonci.
//
// Potvrzeni x zapracovani: `ack` rika "prikaz jsem precetl". Ze se prikaz PROJEVIL ve vypoctu,
// rika az udalost `state` polem `applied` (id posledniho zapracovaneho prikazu). Sluzba posila
// prikazy se ZNACKOU (cislo prikazu ze sve schranky) a v udalosti state dostane zpet
// `applied_tag` = znacku posledniho zapracovaneho prikazu; tu preda do Service::publish(state, tag).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/process/json_lines.h>
#include <ithaca/process/process.h>

#include <cstdint>
#include <deque>
#include <string>

namespace ithaca::process {

// Casove limity trvaleho procesu. Vychozi hodnoty podle protokolu; testy dosazuji kratke.
struct WorkerOptions {
    int hello_timeout_ms = 10000;        // do kdy musi prijit hello
    int ack_timeout_ms = 5000;           // do kdy musi proces potvrdit prikaz (i ping)
    int ping_interval_ms = 2000;         // po jak dlouhem tichu poslat ping; 0 = neposilat
    int stop_timeout_ms = 5000;          // jak dlouho stop() ceka na dobrovolny konec
};

class WorkerProcess {
public:
    // Nic nespousti. Vlakno: libovolne. Chybu nehlasi.
    WorkerProcess();
    // Bezici proces ukonci natvrdo (cely strom). NE Z GUI VLAKNA.
    ~WorkerProcess();

    WorkerProcess(const WorkerProcess&) = delete;
    WorkerProcess& operator=(const WorkerProcess&) = delete;

    // Spusti proces s otevrenym stdin. Vlakno: sluzby. Chyby: jako Process::start.
    Status start(const ProcessSpec& spec, const WorkerOptions& options = {});

    // Posle prikaz: doplni rostouci "id" a vrati ho. `tag` (nepovinna znacka volajiciho, typicky
    // cislo prikazu ze schranky sluzby) se vrati v JobEvent::applied_tag, az proces prikaz zapracuje.
    // Vlakno: sluzby. Chyby: InvalidArgument (proces nebezi, prikaz neni objekt), Io, Timeout
    // (proces necte vstup).
    Result<uint64_t> send(Json command, uint64_t tag = 0);

    // Dalsi udalost, nebo false. Ceka nejdele `timeout_ms` (0 = jen co je pripraveno). Vydava i
    // udalosti knihovny: Exited (jednou, po ni uz jen false), Stalled (jednou) a Error
    // "protocol_mismatch". NE Z GUI VLAKNA. Vlakno: sluzby. Chybu nehlasi.
    bool poll(JobEvent& out, int timeout_ms);

    // Posle {"cmd":"stop"}, pocka nejdele stop_timeout_ms na dobrovolny konec a pak ukonci strom
    // procesu. Udalosti, ktere proces mezitim vydal (posledni state, result), zustanou k vyzvednuti
    // pres poll(). NE Z GUI VLAKNA (blokuje). Vlakno: sluzby. Chybu nehlasi.
    void stop();

    // Ukonci strom procesu hned, bez prikazu stop (zaseknuty proces). Dobehnuti zajisti dalsi
    // poll() nebo destruktor. Vlakno: sluzby. Chybu nehlasi.
    void kill();

    // Bezi proces? Vlakno: sluzby. Chybu nehlasi.
    bool alive() const;
    // Prislo uz hello se spravnym protokolem? Vlakno: sluzby. Chybu nehlasi.
    bool ready() const { return hello_ok_; }
    // Udalost hello (schopnosti procesu, pripadne udaj o navazani na rozpracovany stav v `raw`).
    // Plati, kdyz ready(). Vlakno: sluzby. Chybu nehlasi.
    const JobEvent& hello() const { return hello_; }
    // Znacka posledniho zapracovaneho prikazu (0 = zadny). Vlakno: sluzby. Chybu nehlasi.
    uint64_t appliedTag() const { return applied_tag_; }
    // Pocet prikazu, ktere jeste proces nepotvrdil. Vlakno: sluzby. Chybu nehlasi.
    int pendingAcks() const { return static_cast<int>(pending_acks_.size()); }
    // Jak proces skoncil; plati po udalosti Exited. Vlakno: sluzby. Chybu nehlasi.
    ProcessExit exitInfo() const { return process_.exitInfo(); }

private:
    class Sink;                              // prijemce radku (worker_process.cpp)
    struct PendingAck { uint64_t id = 0; int64_t sent_ms = 0; };
    struct Tagged { uint64_t id = 0; uint64_t tag = 0; };

    // Zpracuje udalost od procesu (hello, ack, state) a zaradi ji do fronty.
    void handleEvent(JobEvent event);
    // Jedno kolo obsluhy procesu a hlidacu.
    void service(int timeout_ms);

    Process                process_;
    WorkerOptions          options_;
    std::string            channel_ = "proc";
    std::deque<JobEvent>   events_;          // pripravene udalosti pro poll()
    std::deque<PendingAck> pending_acks_;    // odeslane prikazy bez potvrzeni, v poradi odeslani
    std::deque<Tagged>     tagged_;          // odeslane prikazy se znackou, ktere jeste nejsou zapracovane
    uint64_t               next_id_ = 1;
    uint64_t               applied_tag_ = 0;
    int64_t                start_ms_ = 0;
    int64_t                last_traffic_ms_ = 0;   // posledni prijaty radek nebo odeslany prikaz
    JobEvent               hello_;
    bool                   started_ = false;
    bool                   hello_ok_ = false;
    bool                   hello_seen_ = false;
    bool                   exited_reported_ = false;
    bool                   stalled_reported_ = false;
};

}  // namespace ithaca::process
