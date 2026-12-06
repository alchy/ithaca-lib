# Zvuk (`ithaca::audio_port`, `ithaca::audio`)

## Účel

Zvukový výstup a nahrávání ve třech patrech (architecture.md, kap. 4):

```
aplikace
   |  C++ port:   audio::IAudioBackend, audio::IAudioCapture        cíl ithaca::audio_port (jen hlavičky)
   v
C++ obal:         audio::makeOutput(), audio::makeCapture()         cíl ithaca::audio
   |  ploché C:   ithaca_audio_*  (hw_audio.h)
   v
miniaudio         3rd-party, vkládá jediný soubor src/audio/hw_audio_miniaudio.c
```

- **Port** (`ithaca::audio_port`) je čistá hlavičková část bez cizího kódu. Aplikace i moduly znají jen
  port; přeloží se i s `ITHACA_LIB_WITH_AUDIO=OFF`. Součástí je falešný adaptér pro testy.
- **Adaptér** (`ithaca::audio`, staví se s `ITHACA_LIB_WITH_AUDIO=ON`) je záměrně jednoduchý kód: C vrstva
  nad miniaudio a tenký C++ obal. Linkuje ho až spustitelný program.

Výstup je vždy prokládané stereo `float32`. Nahrávání má volitelný počet kanálů.

## Závislosti

| Cíl | Smí vkládat | Cizí kód |
|---|---|---|
| `ithaca::audio_port` | nic (jen standardní knihovnu) | – |
| `ithaca::audio` | `audio_port` (podle `docs/layers.json` později i `core`, `log`, `util`) | `miniaudio` – jen `src/audio/hw_audio_miniaudio.c` |

Adaptér zatím **nezávisí na `ithaca::core`**: chyby vrací kódem a textem, hlášení posílá přes háček
(viz [Hooky](#hooky)). Na macOS se s adaptérem linkují frameworky CoreAudio, AudioToolbox a CoreFoundation
(zařídí cíl `ithaca::3p_miniaudio`).

Platformy: macOS (Core Audio) je ověřený. Windows (WASAPI) a Linux obsluhuje miniaudio stejným kódem,
ale v tomto projektu **zatím nejsou ověřené**.

## Vlákna a real-time

| Vlákno | Co na něm běží | Pravidla |
|---|---|---|
| **zvukové** (vlastní ho adaptér) | `IAudioCallback::render`, `ICaptureSink::captured` | RT-SAFE: žádný zámek, alokace, I/O ani výjimka; jen atomiky a bezzámkové fronty |
| **řídicí** (vlákno aplikace, ne zvukové) | `start`, `stop`, `listDevices`, `info`, `deviceName`, továrny | smí blokovat; `start`/`stop` volá vždy stejné vlákno |

Záruky adaptéru:

1. `stop()` vrací **až po doběhu** posledního `render()` / `captured()`. Na nespuštěném proudu nedělá nic.
2. **Žádný mezibuffer.** Pevnou velikost bloku zajišťuje miniaudio; C vrstva i C++ obal jen přepošlou
   ukazatel na data. Proti přímému použití miniaudio jsou navíc dvě nepřímá volání, nic dalšího.
3. Změna velikosti bloku nebo zařízení: `stop()` a `start(nový spec)`. `start()` na běžícím proudu ho
   sám zastaví a zařízení otevře znovu.
4. `AudioSpec::variable_block` (blok, jaký dá zařízení) a `AudioSpec::periods` zůstávají pro měření latence.
5. **Výčet zařízení není levný** a může krátce zdržet běžící proud. `listDevices()` volejte při startu
   nebo na žádost uživatele (tlačítko RESCAN), **nikdy každý snímek**; výsledek si držte.
6. Zařízení se vybírá a ukládá **jménem** (`AudioSpec::device_name`, `CaptureSpec::device_name`); indexy
   se po připojení zařízení mění. Shoda jména je přesná, žádný podřetězec. Prázdné jméno = výchozí zařízení.
7. Adaptér vlastní aplikace (`unique_ptr` z továrny). Zdroj (`IAudioCallback`) musí žít až do `stop()`.

## Hlavičky

| Hlavička | Komponenta | K čemu je |
|---|---|---|
| `ithaca/audio/audio_backend.h` | `audio_port` | port výstupu: `AudioSpec`, `DeviceInfo`, `IAudioCallback`, `IAudioBackend` |
| `ithaca/audio/audio_capture.h` | `audio_port` | port nahrávání: `CaptureDevice`, `CaptureSpec`, `ICaptureSink`, `IAudioCapture` |
| `ithaca/audio/fake_audio.h` | `audio_port` | falešný výstup a vstup v paměti pro testy (`FakeAudioBackend`, `FakeAudioCapture`) |
| `ithaca/audio/audio_factory.h` | `audio` | továrny skutečných adaptérů `makeOutput()`, `makeCapture()` |
| `ithaca/audio/hw_audio.h` | `audio` | ploché C rozhraní (C11) nad miniaudio: výčet, otevření, start, stop, kódy chyb |

## Klíčové typy

- **`audio::AudioSpec`** – co aplikace od výstupu chce: `device_name` (prázdné = výchozí), `sample_rate`,
  `block_size`, `exclusive`, `variable_block`, `periods`.
- **`audio::DeviceInfo`** – položka výčtu i skutečné nastavení otevřeného zařízení (`name`, `backend`,
  `is_default`, `sample_rate`, `period_frames`, `periods`, `exclusive`, `bufferMs()`).
- **`audio::IAudioCallback`** – zdroj zvuku, `render(float* interleaved_stereo, uint32_t frames) noexcept`.
- **`audio::IAudioBackend`** – `listDevices`, `start`, `stop`, `running`, `deviceName` (platí i po `stop()`),
  `info` (prázdné, když proud neběží).
- **`audio::IAudioCapture`**, **`audio::ICaptureSink`**, **`audio::CaptureSpec`** – nahrávání; zařízení
  indexem z výčtu nebo jménem (jméno má přednost).
- **`audio::FakeAudioBackend`** – výstup bez zařízení a bez vlákna: test si bloky vyžádá metodou `pump(n)`,
  takže je deterministický a nic nehraje. **`audio::FakeAudioCapture`** předává data metodou `feed()`.
- **C vrstva**: `ithaca_audio_stream` (neprůhledný), `ithaca_audio_spec`, `ithaca_audio_device_info`,
  `ithaca_audio_render_fn`, `ithaca_audio_capture_fn`.

## Chyby

Knihovna nevyhazuje výjimky.

- **Port**: `start()` vrací `false` (zařízení neexistuje, nejde otevřít nebo spustit). `listDevices()`
  vrací `false` a text do `err`. Port nahrávání vrací text chyby do `err` u `listDevices()` i `start()`.
  Důvod selhání výstupu jde do hlášení adaptéru (viz [Hooky](#hooky)).
- **C vrstva**: každá funkce vrací kód (`ITHACA_AUDIO_OK` = 0, jinak `ITHACA_AUDIO_ERR_*`); statický
  anglický text ke kódu dá `ithaca_audio_error_text(code)`. Při chybě otevření je výstupní ukazatel `NULL`.

| Kód | Kdy |
|---|---|
| `ITHACA_AUDIO_ERR_INVALID_ARGUMENT` | `NULL` nebo nesmyslná hodnota ve `spec` (frekvence, kanály, blok) |
| `ITHACA_AUDIO_ERR_NO_BACKEND` | zvukový podsystém systému nejde inicializovat |
| `ITHACA_AUDIO_ERR_LIST_FAILED` | výčet zařízení selhal |
| `ITHACA_AUDIO_ERR_NO_DEVICE` | zařízení s daným jménem nebo indexem neexistuje |
| `ITHACA_AUDIO_ERR_OPEN_FAILED` | zařízení nejde otevřít (formát, výhradní přístup) |
| `ITHACA_AUDIO_ERR_START_FAILED`, `ITHACA_AUDIO_ERR_STOP_FAILED` | ovladač odmítl spuštění nebo zastavení |
| `ITHACA_AUDIO_ERR_OUT_OF_MEMORY` | nedostatek paměti pro proud |

## Příklad

Úplný soubor je `tests/docs/example_audio.cpp` (překládá se a běží jako test `test_audio_docs_example`).
Příklad používá falešný adaptér, aby běžel i bez zvukové karty; v aplikaci stačí místo něj
`auto backend = ithaca::audio::makeOutput();` z `<ithaca/audio/audio_factory.h>`.

```cpp
#include <ithaca/audio/audio_backend.h>
#include <ithaca/audio/fake_audio.h>   // v aplikaci: <ithaca/audio/audio_factory.h> a audio::makeOutput()

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace example {

using namespace ithaca;

// Zdroj zvuku. render() bezi na ZVUKOVEM vlakne: zadne zamky, alokace ani I/O.
// S GUI si vymenuje jen atomiky.
class Silence final : public audio::IAudioCallback {
public:
    void render(float* interleaved_stereo, uint32_t frames) noexcept override {
        for (uint32_t i = 0; i < frames * 2; ++i) interleaved_stereo[i] = 0.0f;
        blocks_.fetch_add(1, std::memory_order_relaxed);
    }
    int blocks() const { return blocks_.load(); }

private:
    std::atomic<int> blocks_{0};
};

// Spusti vystup na zarizeni ulozenem JMENEM; kdyz uz neexistuje, pouzije vychozi.
inline bool startOutput(audio::IAudioBackend& backend, const std::string& saved_device, int block_size,
                        audio::IAudioCallback& source) {
    audio::AudioSpec spec;
    spec.sample_rate = 48000;
    spec.block_size = block_size;
    spec.device_name = saved_device;
    if (backend.start(spec, source)) return true;
    spec.device_name.clear(); // vychozi zarizeni systemu
    return backend.start(spec, source);
}

} // namespace example
```

## Hooky

Zvuk s GUI nemluví přímo; seznam zařízení a stav dodává stránkám hook vrstva aplikace (`gui` zvuk nezná).

- **`IAudioCallback::render`** – háček zdroje zvuku (zvukové vlákno, RT-SAFE).
- **`ICaptureSink::captured`** – háček příjemce nahrávky (zvukové vlákno, RT-SAFE).
- **Hlášení adaptéru** – `ithaca_audio_set_log_hook(fn, user)` z `hw_audio.h`. Adaptér přes něj hlásí
  otevřené zařízení (`ITHACA_AUDIO_LOG_INFO`) a důvody selhání (`_WARN`, `_ERROR`). Volá se na vlákně,
  které volá funkce adaptéru, **nikdy ze zvukového vlákna**. Bez nastaveného příjemce se hlášení zahazují.
  Všechna hlášení uvnitř adaptéru jdou jedinou funkcí `ithaca_audio_report()` (`src/audio/hw_audio_report.h`);
  po začlenění loggeru z `ithaca::core` se na ni napojí `LOG_INFO` / `LOG_WARN` / `LOG_ERROR` jedním krokem.
