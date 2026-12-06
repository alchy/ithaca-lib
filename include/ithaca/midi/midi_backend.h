// @component midi_port
// @purpose   Port MIDI vstupu: rozhrani, za kterym je ovladac (adapter RtMidi) nebo test.
// @depends   -
// @thread    any
//
// Adapter predava SYROVE zpravy. Rozbor (midi_parse.h), kanalova maska a smerovani do
// fronty (midi_queue.h) jsou veci aplikace - typicky: onMidi -> parse -> maskAccepts ->
// Queue::push, a zvukove vlakno si udalosti vybere pres Queue::pop.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::midi {

// Prijemce syrovych zprav.
struct IMidiSink {
    virtual ~IMidiSink() = default;
    // Prijme jednu zpravu (stavovy bajt + data); delta_s = cas od predchozi zpravy [s].
    // Vlakno: vlakno MIDI adapteru (ne zvukove, ne GUI). Nesmi blokovat.
    // Chyba: zadna navratova hodnota; vyjimka nesmi uniknout.
    virtual void onMidi(const uint8_t* bytes, size_t count, double delta_s) = 0;
};

struct IMidiBackend {
    virtual ~IMidiBackend() = default;

    // Vrati jmena vstupnich portu, jak je hlasi system (duplicity " #2", " #3").
    // DRAHA operace (stavi se klient ovladace): volat na zadost uzivatele nebo pri startu,
    // NIKDY kazdy snimek. Vlakno: libovolne, ne zvukove. Chyba: prazdny seznam.
    virtual std::vector<std::string> ports() = 0;

    // Otevre port s PRESNYM jmenem (ze seznamu ports()); pripadny otevreny port nejdriv zavre.
    // Vlakno: libovolne, ne zvukove; muze blokovat. Chyba: false = port neexistuje nebo
    // ovladac selhal (duvod jde do hlaseni adapteru).
    virtual bool open(const std::string& name, IMidiSink& sink) = 0;

    // Vytvori virtualni vstupni port, do ktereho mohou posilat jine aplikace (macOS, Linux).
    // Vlakno: libovolne, ne zvukove. Chyba: false = platforma to neumi nebo ovladac selhal.
    virtual bool openVirtual(const std::string& name, IMidiSink& sink) = 0;

    // Zavre port. BLOKUJE - ovladac muze zavirani zdrzet o sekundy; po navratu uz se
    // onMidi nevola. Vlakno: libovolne, ne zvukove a radeji ne GUI. Chyba: zadna.
    virtual void close() = 0;

    // Rekne, zda je port otevreny. Vlakno: to, ktere port otevira a zavira. Chyba: zadna.
    virtual bool isOpen() const = 0;

    // Vrati jmeno otevreneho portu (virtualni port ma priponu " (virtual)"); prazdne, kdyz
    // port otevreny neni. Vlakno: to, ktere port otevira a zavira. Chyba: zadna.
    virtual std::string portName() const = 0;
};

} // namespace ithaca::midi
