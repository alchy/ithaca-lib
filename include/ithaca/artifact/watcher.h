// @component artifact
// @purpose   Sledovani zmen artefaktu: pracovni vlakno se pta na hlavicky, GUI si zmeny jen vyzveda.
// @depends   -
// @thread    any
//
// Navazujici modul sleduje vystup predchoziho modulu (rozhodnuti D5). Watcher ma vlastni
// pracovni vlakno, ktere jednou za interval (vychozi 500 ms) precte male hlavicky sledovanych
// artefaktu a zmenu zaradi do fronty. Zadne systemove notifikace - stejne chovani na macOS i
// Windows. Volajici (GUI vlakno, sluzba) vola poll(), ktere NIKDY neceka na disk.
//
// Co je zmena:
//   Updated - artefakt se objevil nebo ma jinou revizi ci otisk nez posledne,
//   Removed - artefakt, ktery uz byl videt, zmizel,
//   Invalid - hlavicka nejde precist (poskozeny soubor); `error` rika proc.
// Kazdy stav se ohlasi jednou. Kdyz se artefakt zmeni vickrat, nez si volajici zmenu vyzvedne,
// dostane jen posledni stav (fronta drzi nejvys jednu zmenu na cestu).
#pragma once

#include <ithaca/artifact/artifact.h>

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace ithaca::artifact {

enum class ChangeKind : uint8_t { Updated, Removed, Invalid };

struct Change {
    std::string path;
    ChangeKind  kind = ChangeKind::Updated;
    Header      header;   // jen pro Updated
    Error       error;    // jen pro Invalid
};

class Watcher {
public:
    // Vychozi odstup dotazu pracovniho vlakna.
    static constexpr int kDefaultPollIntervalMs = 500;

    // Spusti pracovni vlakno. `vfs` musi prezit Watcher a snest volani z jineho vlakna.
    // Vlakno: libovolne. Chybu nehlasi.
    explicit Watcher(io::Vfs& vfs, int poll_interval_ms = kDefaultPollIntervalMs);

    // Zastavi pracovni vlakno a pocka na nej (nejdele po dobu jednoho cteni hlavicky).
    ~Watcher();

    Watcher(const Watcher&) = delete;
    Watcher& operator=(const Watcher&) = delete;

    // Zacne sledovat artefakt. Existujici artefakt se ohlasi jako Updated pri nejblizsim dotazu
    // (pracovni vlakno se probudi hned). Vlakno: libovolne, neblokuje na disku. Chybu nehlasi.
    void watch(const std::string& path);

    // Prestane sledovat; cekajici zmena teto cesty se zahodi. Vlakno: libovolne. Chybu nehlasi.
    void unwatch(const std::string& path);

    // Vyzvedne dalsi zmenu. Vraci false, kdyz zadna neceka. Vlakno: libovolne (i GUI) -
    // jen kratky zamek fronty, zadne cteni disku. Chybu nehlasi.
    bool poll(Change& out);

    // Jeden pruchod sledovanymi artefakty na VOLAJICIM vlakne (cte disk - ne z GUI).
    // Pro testy a pro modul, ktery chce stav hned po startu. Vlakno: libovolne mimo audio a GUI.
    // Chybu nehlasi (necitelna hlavicka je zmena Invalid).
    void scanNow();

private:
    // Posledni ohlaseny stav jedne cesty.
    struct Watched {
        enum class Seen : uint8_t { Nothing, Valid, Missing, Invalid };
        Seen        seen = Seen::Nothing;
        uint64_t    revision = 0;
        std::string fingerprint;
        uint64_t    size = 0;       // pro Invalid: aby se jiny poskozeny soubor ohlasil znovu
        uint64_t    mtime_ns = 0;
    };

    void threadMain();
    // Zaradi zmenu do fronty; drivejsi cekajici zmenu teze cesty nahradi. Vola se se zamkem.
    void pushLocked(Change change);

    io::Vfs& vfs_;
    int      poll_interval_ms_;

    std::mutex                     mutex_;        // chrani watched_, queue_, stop_, wake_
    std::condition_variable        wake_cv_;
    std::map<std::string, Watched> watched_;
    std::deque<Change>             queue_;
    bool                           stop_ = false;
    bool                           wake_ = false;
    std::mutex                     scan_mutex_;   // jen jeden pruchod naraz (vlakno x scanNow)
    std::thread                    thread_;
};

}  // namespace ithaca::artifact
