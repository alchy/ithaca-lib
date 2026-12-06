# MIDI (`ithaca::midi_port`, `ithaca::midi`)

## Účel

MIDI vstup ve třech patrech (architecture.md, kap. 4):

```
aplikace
   |  C++ port:   midi::IMidiBackend, midi::IMidiSink               cíl ithaca::midi_port (jen hlavičky)
   |  obecné MIDI: midi::Event, parse, maskAccepts, Queue, jména portů
   v
C++ obal:         midi::makeInput()                                 cíl ithaca::midi
   |  ploché C:   ithaca_midi_*  (hw_midi.h)
   v
RtMidi            3rd-party, vkládá jediný soubor src/midi/hw_midi_rtmidi.cpp
```

- **Port** (`ithaca::midi_port`) je čistá hlavičková část bez cizího kódu: událost, rozbor syrové zprávy,
  kanálová maska, bezzámková fronta pro předání událostí zvukovému vláknu, jména portů a rozhraní
  adaptéru. Přeloží se i s `ITHACA_LIB_WITH_MIDI=OFF`. Součástí je falešný adaptér pro testy.
- **Adaptér** (`ithaca::midi`, staví se s `ITHACA_LIB_WITH_MIDI=ON`) je záměrně jednoduchý kód: C vrstva
  nad RtMidi a tenký C++ obal.

MIDI výstup knihovna nemá (a nenavrhuje se).

## Závislosti

| Cíl | Smí vkládat | Cizí kód |
|---|---|---|
| `ithaca::midi_port` | nic (jen standardní knihovnu) | – |
| `ithaca::midi` | `midi_port` (podle `docs/layers.json` později i `core`, `log`, `util`) | `RtMidi` – jen `src/midi/hw_midi_rtmidi.cpp` |

Adaptér zatím **nezávisí na `ithaca::core`**: chyby vrací kódem, hlášení posílá přes háček (viz
[Hooky](#hooky)).

Platformy: macOS (CoreMIDI) je ověřený včetně virtuálního portu. Windows (WinMM, bez virtuálních portů)
a Linux (ALSA; cíl `ithaca::3p_rtmidi` tam dnes staví prázdný backend) **zatím nejsou ověřené**.

## Vlákna a real-time

| Vlákno | Co na něm běží | Pravidla |
|---|---|---|
| **MIDI adaptér** (vlastní ho ovladač) | `IMidiSink::onMidi` | nesmí blokovat; typicky `parse` → `maskAccepts` → `Queue::push` |
| **zvukové** | `Queue::pop` (jediný čtenář) | RT-SAFE: žádný zámek, alokace ani výjimka |
| **GUI, CLI, testy** | `Queue::push` (další zapisovatelé), `ports`, `open`, `close` | `close()` blokuje – přepnutí portu patří na úlohu, ne do snímku |

Cesta události do zvukového vlákna: `onMidi` (vlákno adaptéru) → `midi::parse` → `midi::maskAccepts` →
`midi::Queue::push` → `midi::Queue::pop` na začátku bloku ve zvukovém vlákně. Na této cestě knihovna
nealokuje, nezamyká a nevyhazuje; `parse`, `maskAccepts`, `push` a `pop` jsou `noexcept`.

Záruky:

1. `midi::Queue` je bezzámková fronta pro **více zapisovatelů a jednoho čtenáře** (1024 událostí). Plná
   fronta událost zahodí (`push` vrátí `false`); zvukové vlákno nikdy nečeká. Pořadí událostí jednoho
   zapisovatele se zachovává.
2. **Výčet portů není levný** (staví se klient ovladače). `ports()` volejte při startu nebo na žádost
   uživatele (RESCAN), **nikdy každý snímek**. C vrstva proto vrací všechna jména jedním voláním.
3. Port se vybírá a ukládá **jménem**; shoda je přesná, žádný podřetězec. Dva porty stejného jména
   dostanou příponu ` #2`, ` #3` (`midi::uniqueNames`).
4. `IMidiBackend::close()` je blokující (ovladač umí zavírání zdržet o sekundy); po návratu se už
   `onMidi` nevolá. Knihovna rychlost neslibuje.
5. SysEx, časování a active sensing adaptér ignoruje (na Windows by povolený SysEx mohl zavírání zablokovat).
6. Adaptér vlastní aplikace (`unique_ptr` z továrny). Příjemce (`IMidiSink`) musí žít až do `close()`.

## Hlavičky

| Hlavička | Komponenta | K čemu je |
|---|---|---|
| `ithaca/midi/midi_event.h` | `midi_port` | `midi::Event` – jediná měna mezi zdroji MIDI a enginy |
| `ithaca/midi/midi_parse.h` | `midi_port` | `parse`, `maskAccepts`, `channelMask`, `pitchBendValue`, `kChannelMaskOmni` |
| `ithaca/midi/midi_queue.h` | `midi_port` | `midi::Queue` – bezzámková fronta událostí pro zvukové vlákno |
| `ithaca/midi/port_names.h` | `midi_port` | `uniqueNames`, `findPort` – jména portů bez ovladače |
| `ithaca/midi/midi_backend.h` | `midi_port` | port vstupu: `IMidiSink`, `IMidiBackend` |
| `ithaca/midi/fake_midi.h` | `midi_port` | falešný vstup v paměti pro testy (`FakeMidiBackend`) |
| `ithaca/midi/midi_factory.h` | `midi` | továrna skutečného adaptéru `makeInput()` |
| `ithaca/midi/hw_midi.h` | `midi` | ploché C rozhraní (C11) nad RtMidi: výčet, otevření, virtuální port, kódy chyb |

## Klíčové typy

- **`midi::Event`** – `{type, data1, data2, channel, frame, t_us}` s vnořeným výčtem `Event::Type`
  (`NoteOn`, `NoteOff`, `Sustain`, `AllNotesOff`, `ControlChange`, `PitchBend`, `ChannelPressure`,
  `PolyPressure`). Výčet i pořadí polí jsou součást kontraktu (aplikace používají agregátní inicializaci).
- **`midi::parse`** – jediné místo, kde se vykládá MIDI: Note On s velocity 0 = Note Off, CC64 = `Sustain`,
  CC120 a CC123 = `AllNotesOff`; SysEx, program change a časování odmítne.
- **`midi::maskAccepts(mask, channel)`**, **`midi::channelMask(channel)`** – kanálová maska (bit n = kanál n,
  `0xFFFF` = OMNI).
- **`midi::Queue`** – `push` z libovolného vlákna, `pop` jen zvukové vlákno.
- **`midi::IMidiBackend`** – `ports`, `open(name, sink)`, `openVirtual(name, sink)`, `close`, `isOpen`,
  `portName` (virtuální port má příponu ` (virtual)`).
- **`midi::FakeMidiBackend`** – vstup bez ovladače: test nastaví porty (`setPorts`) a zprávy doručuje
  metodou `send()` / `sendMessage()`.
- **C vrstva**: `ithaca_midi_in` (neprůhledný), `ithaca_midi_in_fn`; pracuje se **surovými** jmény ovladače.

## Chyby

Knihovna nevyhazuje výjimky; výjimky RtMidi se zachytí uvnitř C vrstvy.

- **Port**: `open()` a `openVirtual()` vrací `false` (port neexistuje, platforma virtuální port neumí,
  ovladač selhal); `ports()` při chybě vrátí prázdný seznam. Důvod jde do hlášení adaptéru.
- **Rozbor a fronta**: `parse` vrací `false` pro neznámou nebo krátkou zprávu; `Queue::push` vrací `false`
  při plné frontě, `Queue::pop` při prázdné.
- **C vrstva**: každá funkce vrací kód (`ITHACA_MIDI_OK` = 0, jinak `ITHACA_MIDI_ERR_*`); text ke kódu dá
  `ithaca_midi_error_text(code)`.

| Kód | Kdy |
|---|---|
| `ITHACA_MIDI_ERR_INVALID_ARGUMENT` | `NULL`, záporný index, prázdné jméno |
| `ITHACA_MIDI_ERR_DRIVER` | ovladač MIDI nejde inicializovat nebo selhal |
| `ITHACA_MIDI_ERR_NO_PORT` | port s daným indexem nebo jménem neexistuje |
| `ITHACA_MIDI_ERR_OPEN_FAILED` | port nejde otevřít |
| `ITHACA_MIDI_ERR_UNSUPPORTED` | platforma to neumí (virtuální port na Windows) |
| `ITHACA_MIDI_ERR_BUFFER_TOO_SMALL` | seznam jmen se nevešel do bufferu (v `count` je počet portů) |
| `ITHACA_MIDI_ERR_OUT_OF_MEMORY` | nedostatek paměti |

## Příklad

Úplný soubor je `tests/docs/example_midi.cpp` (překládá se a běží jako test `test_midi_docs_example`).
Příklad používá falešný adaptér, aby běžel i bez MIDI zařízení; v aplikaci stačí místo něj
`auto backend = ithaca::midi::makeInput();` z `<ithaca/midi/midi_factory.h>`.

```cpp
#include <ithaca/midi/fake_midi.h>     // v aplikaci: <ithaca/midi/midi_factory.h> a midi::makeInput()
#include <ithaca/midi/midi_backend.h>
#include <ithaca/midi/midi_parse.h>
#include <ithaca/midi/midi_queue.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace example {

using namespace ithaca;

// Prijemce zprav z MIDI portu. Bezi na vlakne adapteru: rozebere zpravu, pouzije masku
// kanalu a vlozi udalost do fronty. Zadna alokace, zamek ani vyjimka.
class MidiInput final : public midi::IMidiSink {
public:
    void setChannelMask(uint16_t mask) { mask_.store(mask); }

    void onMidi(const uint8_t* bytes, size_t count, double /*delta_s*/) override {
        midi::Event event;
        if (!midi::parse(bytes, count, event)) return;         // SysEx apod. se zahodi
        if (!midi::maskAccepts(mask_.load(), event.channel)) return;
        queue_.push(event);                                    // plna fronta = udalost se zahodi
    }

    // Vola ZVUKOVE vlakno na zacatku bloku: vybere cekajici udalosti.
    int drain(midi::Event* out, int capacity) noexcept {
        int count = 0;
        while (count < capacity && queue_.pop(out[count])) ++count;
        return count;
    }

private:
    midi::Queue queue_;
    std::atomic<uint16_t> mask_{midi::kChannelMaskOmni};
};

// Otevre port PRESNYM jmenem (jmeno si aplikace uklada do nastaveni, ne index).
inline bool connect(midi::IMidiBackend& backend, const std::string& saved_name, MidiInput& input) {
    // ports() je draha operace: volat pri startu nebo na tlacitko RESCAN, ne kazdy snimek.
    for (const std::string& name : backend.ports()) {
        if (name == saved_name) return backend.open(name, input);
    }
    return false;
}

} // namespace example
```

## Hooky

MIDI s GUI nemluví přímo; seznam portů dodává stránkám hook vrstva aplikace (`gui` MIDI nezná).

- **`IMidiSink::onMidi`** – háček příjemce syrových zpráv (vlákno adaptéru, nesmí blokovat).
- **Hlášení adaptéru** – `ithaca_midi_set_log_hook(fn, user)` z `hw_midi.h`. Adaptér přes něj hlásí
  otevřený port (`ITHACA_MIDI_LOG_INFO`) a důvody selhání (`_WARN`, `_ERROR`). Volá se na vlákně, které
  volá funkce adaptéru, **nikdy z vlákna MIDI adaptéru ani ze zvukového vlákna**. Bez nastaveného příjemce
  se hlášení zahazují. Všechna hlášení uvnitř adaptéru jdou jedinou funkcí `ithaca_midi_report()`
  (`src/midi/hw_midi_report.h`); po začlenění loggeru z `ithaca::core` se na ni napojí `LOG_INFO` /
  `LOG_WARN` / `LOG_ERROR` jedním krokem.
