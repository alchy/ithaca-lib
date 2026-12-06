// @component artifact
// @purpose   Omezeni cetnosti prubezneho zapisu artefaktu: nejvys jednou za interval, posledni stav se zapise vzdy.
// @depends   -
// @thread    worker
//
// Modul svuj vystup prubezne prepisuje (rozhodnuti D5), ale ne po kazde iteraci vypoctu: mezi
// dvema zapisy musi ubehnout nejkratsi odstup (vychozi 2 s). Sluzba modulu vola offer() po kazde
// iteraci a tick() ve sve smycce; na konci prace flushFinal().
//
//   ThrottledWriter writer(vfs, path);
//   while (pracuji) {
//       ...iterace...
//       writer.offer(make);     // zapise hned, nebo si `make` odlozi
//       writer.tick();          // zapise odlozeny stav, jakmile odstup uplyne
//   }
//   writer.flushFinal(make);    // posledni stav, status = final
//
// Funkce `make` pripravi hlavicku a prilohy a zavola se JEN kdyz se opravdu zapisuje - data se
// zbytecne nepripravuji. Odlozena `make` se vola pozdeji (tick / flush), proto musi cist stav,
// ktery v te chvili plati (typicky posledni snimek sluzby), a nesmi drzet odkazy na docasne objekty.
//
// Vsechny metody: JEDNO vlakno (vlakno sluzby), mimo audio a GUI. Objekt neni urceny pro
// soubezne volani z vice vlaken.
#pragma once

#include <ithaca/artifact/artifact.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ithaca::artifact {

class ThrottledWriter {
public:
    // Pripravi obsah k zapisu: vyplni hlavicku (format, version, producer, inputs, data) a prilohy.
    // Chyba z funkce zapis zrusi a vrati se volajicimu.
    using MakeFn = std::function<Status(Header& header, std::vector<Attachment>& attachments)>;
    // Hodiny: milisekundy od libovolneho pocatku, nesmi jit zpet. Testy dosazuji falesne.
    using ClockFn = std::function<uint64_t()>;

    // Vychozi nejkratsi odstup dvou zapisu.
    static constexpr int kDefaultIntervalMs = 2000;

    // `clock` prazdny = monotonni hodiny systemu. Nic nezapisuje. Chybu nehlasi.
    ThrottledWriter(io::Vfs& vfs, std::string path, int min_interval_ms = kDefaultIntervalMs, ClockFn clock = {});

    // Kdyz zustane odlozeny stav, zapise varovani do logu (nezapisuje - `make` uz muze
    // ukazovat na zanikle objekty). Spravne ukonceni: flushFinal() nebo flush().
    ~ThrottledWriter();

    ThrottledWriter(const ThrottledWriter&) = delete;
    ThrottledWriter& operator=(const ThrottledWriter&) = delete;

    // Nabidne novy stav. Prvni zapis a zapis po uplynuti odstupu probehne hned (status = draft);
    // jinak se `make` odlozi a nahradi drive odlozenou.
    // Chyba: z `make` nebo z artifact::write (stav zustava odlozeny - dalsi pokus pri tick()).
    Status offer(const MakeFn& make);

    // Zapise odlozeny stav, pokud nejaky je a odstup uz uplynul. Volat pravidelne ze smycky sluzby.
    // Chyba: jako offer().
    Status tick();

    // Zapise odlozeny stav hned bez ohledu na odstup (status = draft). Bez odlozeneho stavu nic nedela.
    // Chyba: jako offer().
    Status flush();

    // Zapise stav hned se statusem final (konec prace modulu). Odlozeny stav se zahodi.
    // Chyba: z `make` nebo z artifact::write.
    Status flushFinal(const MakeFn& make);

    // Ceka nejaky stav na zapis? Chybu nehlasi.
    bool pending() const { return static_cast<bool>(pending_); }
    // Revize posledniho uspesneho zapisu (0 = jeste se nezapisovalo). Chybu nehlasi.
    uint64_t revision() const { return revision_; }
    // Hlavicka posledniho uspesneho zapisu. Chybu nehlasi.
    const Header& lastHeader() const { return last_header_; }
    // Pocet uspesnych zapisu. Chybu nehlasi.
    uint64_t writeCount() const { return write_count_; }

private:
    // Zavola `make` a zapise revizi s danym statusem.
    Status writeNow(const MakeFn& make, State status);
    // Uplynul od posledniho zapisu nejkratsi odstup?
    bool due() const;

    io::Vfs&    vfs_;
    std::string path_;
    uint64_t    min_interval_ms_;
    ClockFn     clock_;
    MakeFn      pending_;                 // odlozeny stav (prazdna = nic neceka)
    bool        written_once_ = false;
    uint64_t    last_write_ms_ = 0;
    uint64_t    revision_ = 0;
    uint64_t    write_count_ = 0;
    Header      last_header_;
};

}  // namespace ithaca::artifact
