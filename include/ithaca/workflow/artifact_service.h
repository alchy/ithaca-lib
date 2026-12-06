// @component workflow
// @purpose   Sluzba, ktera sama prubezne zapisuje svuj vystupni artefakt: tasks::Service + artifact::ThrottledWriter s casovacem.
// @depends   core, io, artifact, tasks
// @thread    any
//
// NENI RT-SAFE. Sluzba zije uvnitr modulu a ven mluvi JEN souborem (rozhodnuti D5). Tato sablona
// spojuje sluzbu (tasks::Service) s omezovacem cetnosti zapisu (artifact::ThrottledWriter) tak,
// aby aplikace nemusela nikde rucne volat tick():
//   - autor po kazdem publish() zavola offerArtifact(): prvni stav a stav po uplynuti odstupu se
//     zapise hned, jinak se odlozi,
//   - casovac sluzby (tik po 250 ms, i behem cekani a pauzy) odlozeny stav zapise, jakmile
//     odstup uplyne - posledni stav se tedy na disk dostane vzdy,
//   - na konci onStop() autor zavola finishArtifact(final).
// Vse bezi na vlakne sluzby (ThrottledWriter je pro jedno vlakno).
//
// Pravidlo: rozpracovany vstup -> rozpracovany vystup. `final` smi sluzba vydat, jen kdyz byly
// final vsechny vstupy, ze kterych pocitala.
#pragma once

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/throttled_writer.h>
#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/service.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::workflow {

// Vychozi interval casovace, ktery zapisuje odlozeny stav.
inline constexpr int kArtifactTickMs = 250;

template <class State, class Command>
class ArtifactService : public tasks::Service<State, Command> {
public:
    // `output_path` = hlavicka vystupniho artefaktu; `min_write_interval_ms` = nejkratsi odstup
    // dvou zapisu (vychozi 2 s). Kdyz `options.tick_interval_ms` neni nastaven, pouzije se 250 ms.
    // `vfs` musi sluzbu prezit. Vlakno: libovolne. Chybu nehlasi.
    ArtifactService(tasks::JobManager& jobs, tasks::ServiceOptions options, io::Vfs& vfs, std::string output_path,
                    int min_write_interval_ms = artifact::ThrottledWriter::kDefaultIntervalMs,
                    artifact::ThrottledWriter::ClockFn clock = {})
        : tasks::Service<State, Command>(jobs, withTick(std::move(options))),
          vfs_(vfs), output_path_(output_path),
          writer_(vfs, std::move(output_path), min_write_interval_ms, std::move(clock)) {}

    // Revize posledniho uspesneho zapisu (0 = jeste se nezapisovalo). Vlakno: libovolne. Chybu nehlasi.
    uint64_t artifactRevision() const noexcept { return revision_.load(std::memory_order_acquire); }
    // Pocet uspesnych zapisu. Vlakno: libovolne. Chybu nehlasi.
    uint64_t artifactWrites() const noexcept { return writes_.load(std::memory_order_acquire); }
    // Posledni chyba zapisu (Ok = posledni zapis uspel). Vlakno: libovolne. Chybu nehlasi.
    Status artifactError() const {
        std::lock_guard<std::mutex> lock(error_mutex_);
        return last_error_;
    }

protected:
    // Pripravi obsah vystupu z AKTUALNIHO vnitrniho stavu sluzby: format, version, producer,
    // inputs, data a prilohy. Vola se jen kdyz se opravdu zapisuje. Vlakno: sluzby.
    // Chyba zapis zrusi (zkusi se znovu pri dalsim tiku).
    virtual Status makeArtifact(artifact::Header& header, std::vector<artifact::Attachment>& attachments) = 0;

    // Nabidne aktualni stav k zapisu (volat po publish()). Zapise hned, nebo odlozi.
    // Vlakno: sluzby. Chyba se ulozi do artifactError().
    void offerArtifact() {
        offered_ = true;
        note(writer_.offer(makeFn()));
    }

    // Zapise posledni stav hned: `final` = hotovy vystup (status final), jinak rozpracovany.
    // Volat v onStop(). Kdyz sluzba od startu nic nenabidla a na disku uz final vystup lezi,
    // NEZAPISUJE se nic: nova revize bez zmeny obsahu by zbytecne udelala zastaralymi vsechny
    // navazujici kroky (otisk obsahuje cislo revize). Vlakno: sluzby.
    // Chyba: z makeArtifact nebo ze zapisu.
    Status finishArtifact(bool final) {
        Status status = okStatus();
        if (final) {
            if (!offered_ && outputIsFinal()) return status;
            status = writer_.flushFinal(makeFn());
            if (status.ok()) offered_ = false;
        } else {
            // Rozpracovany konec: zapis, co ceka; kdyz nic neceka, je posledni stav uz na disku.
            status = writer_.flush();
        }
        note(status);
        return status;
    }

    // Casovac sluzby: zapise odlozeny stav, jakmile uplynul odstup. Kdo metodu prepise, musi
    // zavolat i tuto. Vlakno: sluzby.
    void onTick() override { note(writer_.tick()); }

private:
    static tasks::ServiceOptions withTick(tasks::ServiceOptions options) {
        if (options.tick_interval_ms <= 0) options.tick_interval_ms = kArtifactTickMs;
        return options;
    }
    artifact::ThrottledWriter::MakeFn makeFn() {
        return [this](artifact::Header& header, std::vector<artifact::Attachment>& attachments) {
            return makeArtifact(header, attachments);
        };
    }
    // Je posledni zapsany vystup final? Z teto sluzby, jinak z hlavicky na disku (minuly beh).
    bool outputIsFinal() {
        if (writer_.writeCount() > 0) return writer_.lastHeader().status == artifact::State::Final;
        Result<artifact::Header> header = artifact::readHeader(vfs_, output_path_);
        return header.ok() && header.value().status == artifact::State::Final;
    }
    // Zapamatuje vysledek zapisu pro ctenare z jinych vlaken.
    void note(const Status& status) {
        revision_.store(writer_.revision(), std::memory_order_release);
        writes_.store(writer_.writeCount(), std::memory_order_release);
        std::lock_guard<std::mutex> lock(error_mutex_);
        last_error_ = status;
    }

    io::Vfs&                  vfs_;
    std::string               output_path_;
    artifact::ThrottledWriter writer_;
    bool                      offered_ = false;   // od posledniho final zapisu prisla nabidka (vlakno sluzby)
    std::atomic<uint64_t>     revision_{0};
    std::atomic<uint64_t>     writes_{0};
    mutable std::mutex        error_mutex_;
    Status                    last_error_;
};

}  // namespace ithaca::workflow
