// @component tasks
// @purpose   Pravidla vlaken: strop pracovnich vlaken projektu (polovina jader) a oznaceni GUI vlakna.
// @depends   -
// @thread    any
//
// NENI RT-SAFE (cte promennou prostredi). Na audio vlakne se nepouziva.
//
// STROP VLAKEN (rozhodnuti D7): vsechny procesy projektu dohromady smeji pouzit nejvys polovinu
// jader. Spravce uloh (tasks::JobManager) ma proto strop soucasne pocitajicich vlaken a kazda
// uloha rika, kolik vlaken ze stropu zabere. Stejne cislo se predava podprocesum (Python) v
// promenne prostredi ITHACA_THREADS (process/process.h).
//
// GUI VLAKNO: aplikace ho pri startu oznaci (markGuiThread). Blokujici volani knihovny
// (Process::wait, JobManager::waitShutdown uprostred prace, ServiceCore::stopAndWait) pak v ladicim
// sestaveni hlida assert, ze nebezi na vlakne GUI.
#pragma once

namespace ithaca::tasks {

// Jmeno promenne prostredi, ktera prepise vychozi strop vlaken (stejna jako u wrapperu prekladu).
inline constexpr const char* kThreadLimitEnv = "ITHACA_JOBS";

// Spocita strop vlaken z textu promenne prostredi a z poctu jader. Platne cislo >= 1 v `env_value`
// ma prednost; jinak polovina jader, nejmene 1 (nezname jadra, tj. 0, daji 1).
// Vlakno: libovolne, cista funkce. Chybu nehlasi (neplatny text se ignoruje).
int threadLimitFrom(const char* env_value, unsigned hardware_cores) noexcept;

// Vychozi strop vlaken tohoto procesu: ITHACA_JOBS, jinak hardware_concurrency() / 2, nejmene 1.
// Vlakno: libovolne mimo RT. Chybu nehlasi.
int defaultThreadLimit() noexcept;

// Oznaci volajici vlakno jako vlakno GUI (vola aplikace jednou pri startu).
// Vlakno: GUI. Chybu nehlasi.
void markGuiThread() noexcept;

// Zrusi oznaceni GUI vlakna (testy; konec aplikace). Vlakno: libovolne. Chybu nehlasi.
void clearGuiThread() noexcept;

// true = volajici vlakno je oznacene vlakno GUI. Bez oznaceni vraci vzdy false.
// Vlakno: libovolne. Chybu nehlasi.
bool isGuiThread() noexcept;

}  // namespace ithaca::tasks
