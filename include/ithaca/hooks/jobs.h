// @component hooks
// @purpose   Data o ulohach na pozadi, ktera vidi GUI: JobInfo (seznam uloh) a LockInfo (zamek ovladacu).
// @depends   -
// @thread    gui
//
// Tyto struktury plni spravce uloh (tasks::JobManager, milnik M4) a cte je GUI: widget seznamu uloh
// (view::Ui::jobList) a zamykani skupiny ovladacu (view::Ui::beginLocked). GUI spravce uloh nezna.
//
// Pravidlo: bezici uloha NIKDY nezamyka cele okno. Zamkne se jen skupina ovladacu nad daty,
// ktera uloha prave drzi (LockInfo); vse ostatni zustava zive.
#pragma once

#include <ithaca/hooks/progress.h>

#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::hooks {

// Cislo ulohy. 0 = zadna uloha.
using JobId = uint32_t;

// Stav ulohy. Hodnoty se smi jen pridavat na konec.
enum class JobState : uint8_t {
    Queued,       // ceka ve fronte (na volne vlakno nebo na zamek dat)
    Running,      // bezi
    Cancelling,   // uzivatel pozadal o zruseni, uloha jeste dobiha
    Succeeded,    // skoncila uspesne
    Failed,       // skoncila chybou (text v JobInfo::error)
    Cancelled,    // zrusena
};

// Jmeno stavu anglicky ("Running"). Vraci staticky retezec.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi (neznamy stav vrati "Unknown").
inline const char* jobStateName(JobState state) noexcept {
    switch (state) {
        case JobState::Queued:     return "Queued";
        case JobState::Running:    return "Running";
        case JobState::Cancelling: return "Cancelling";
        case JobState::Succeeded:  return "Succeeded";
        case JobState::Failed:     return "Failed";
        case JobState::Cancelled:  return "Cancelled";
    }
    return "Unknown";
}

// true = uloha uz skoncila (uspech, chyba nebo zruseni) a dal se nemeni.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline bool jobFinished(JobState state) noexcept {
    return state == JobState::Succeeded || state == JobState::Failed || state == JobState::Cancelled;
}

// Snimek jedne ulohy pro GUI. Kopii vydava spravce uloh jednou za snimek.
struct JobInfo {
    JobId       id = 0;
    std::string label;                   // "Fit head" - anglicky, GUI prelozi
    std::string kind;                    // "fit", "track", "export" - pro filtr a limity
    JobState    state = JobState::Queued;
    Progress    progress;                // done, total, phase, message
    std::string error;                   // vyplneno pri Failed
    std::string log_path;                // kde je uplny vystup ulohy
    std::vector<std::string> locks;      // klice dat, ktere uloha drzi ("head.anchors")
    bool        cancellable = true;      // false: seznam uloh neukaze tlacitko Zrusit
    std::string waiting_for;             // u Queued: proc ceka ("head.anchors locked by job 7")
};

// Odpoved na otazku "drzi nekdo tato data?". Stranka ji preda do view::Ui::beginLocked().
struct LockInfo {
    bool        locked = false;
    JobId       job = 0;                 // ktera uloha data drzi
    std::string job_label;               // jeji popisek (do tooltipu "Export is running")
};

// Najde zamek nad klicem dat v seznamu uloh: prvni NEDOKONCENA uloha, ktera klic drzi.
// Shoda klice je presna. Pomucka pro stranky a testy, ktere maji jen seznam uloh.
// Vlakno: GUI (cte seznam, ktery patri volajicimu). Chybu nehlasi (nenalezeno = locked false).
inline LockInfo lockFromJobs(const JobInfo* jobs, int count, const std::string& data_key) {
    LockInfo info;
    for (int i = 0; i < count; ++i) {
        const JobInfo& job = jobs[i];
        if (jobFinished(job.state) || job.state == JobState::Queued) continue;
        for (const std::string& key : job.locks) {
            if (key == data_key) {
                info.locked = true;
                info.job = job.id;
                info.job_label = job.label;
                return info;
            }
        }
    }
    return info;
}

}  // namespace ithaca::hooks
