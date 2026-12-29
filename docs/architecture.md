# Návrh vrstev a veřejného API knihovny `ithaca-lib`

Stav: **návrh, revize 2** (žádná implementace; M0 se podle něj už staví). Autor: architekt úseku `lib`.
Podklady: průzkumy úseků `legacy` a `avatar` (požadavky `req-*`, rizika `risk-*`, mapy `doc-map`,
`summary-player-loader`, `doc_bridge`) a čtení starých zdrojů v `2refactor/`.

Úryvky kódu v tomto dokumentu jsou **ukázky tvaru API pro fázi návrhu**, ne hotové hlavičky. Jména se při
stavbě mohou drobně změnit; tvar vrstev, směr závislostí a pravidla jsou závazná část návrhu.
Podle rozhodnutí D1 jsou **referenční pravdou hlavičky**: jakmile vrstva vznikne, její úryvky se z tohoto
dokumentu odstraní a nahradí odkazem na hlavičku a na stránku `docs/api/<vrstva>.md` (kap. 1.6). V
`architecture.md` pak zůstanou jen vrstvy, závislosti, vlákna a pravidla.

## Změny v revizi 2

Revize 2 zapracovává rozhodnutí uživatele D5, rozhodnutí koordinátora K1 a dvě křížové kontroly
(api-items č. 38 avatar, č. 39 legacy).

| Co se změnilo | Proč | Kde |
|---|---|---|
| Mezi moduly **jen soubory**, i za běhu: malá hlavička + přílohy, revize, `draft`/`final`, atomický zápis, `ThrottledWriter`, `Watcher` | D5; rozpor „živá návaznost × moduly jen přes soubory“ (č. 38 A1) | 9.1 |
| Zrušena tabule verzí `VersionBoard`, `dependsOn/produces`, příznak `stale` služby | zůstávají jen dva mechanismy aktuálnosti: verze snímku uvnitř modulu, revize a otisky v hlavičce souboru mezi moduly | 7.2, 7.3 |
| Zámky zjednodušeny na výlučné klíče s přesnou shodou, jen pro kolizi jednorázových úloh | méně mechanismů (obě kontroly) | 7.2 |
| Hook vrstva na jednu stránku: pryč `ICommandSink` + `Command`, `IResultSource`; služba má 4 fáze; pryč `submitChain`, `IHeaderReader`, `Backend::SdlGpu` | nic z toho nemá dnes uživatele | 5.7, 7.1, 7.3, 6.4, 9.3 |
| `IParamSet`: `defaultOf`, `valueName`, vypínač skupiny, přístup indexem; `paramPanel` s volným místem a pravým klikem | č. 39 (jinak by panel pro legacy nešel použít) | 5.7 |
| Okamžitá cesta pro noty a parametry, velká data příkazu vlastnictvím (`shared_ptr<const T>`) | č. 39 (latence not, tři volání s ukazatelem) | 5.7 |
| `Progress` s pevnými buffery a doplňkovými hodnotami | č. 39 (bajty, strop paměti; žádná alokace za snímek) | 5.7 |
| `Player` = `ISnapshotSource<PlayerState>`; úlohy: nezrušitelná, „poslední vyhrává“, opustitelná při ukončení | č. 39 (rozpor 5.7 × 7.4, načítání, MIDI) | 7.1, 7.4 |
| Plátno a `Ui`: barva z dat u všech tvarů, síť s barvou ve vrcholu, dávkové úsečky, dlážděný a zaoblený obrázek, zrno, písmo s velikostí a řezy, kubická křivka, čtyřrohový přechod, vrstva pozadí, pravý klik, `KeypadEnter`, časy snímku, poloha kurzoru rozvržení | č. 38 A5, B5, B6; č. 39 bod 4 | 5.2–5.5, 5.8 |
| Viewport: UV po rozích, více vrstev sítí, barva po částech, omezení tahu na bod včetně rovin, popisky, značky za sítí, pozadí s výřezem, `overlay()` a pořadí vstupu, `renderToImage` | č. 38 A2–A6 | 6.3, 6.4 |
| `IVideoSource` asynchronní (žádost → doručení, přednačítání) | č. 38 A7 (GUI nesmí čekat na podproces) | 8 |
| Zvuk a MIDI: porty doslova (`Event::Type`, `maskAccepts`, `deviceName`, nahrávání), žádný mezibuffer, výčet zařízení jen na žádost, zařízení jménem | č. 39 bod 5 | 4 |
| Logger: veřejný konstruktor, `LogEntry` beze změny, soubor logu podle programu, serializovaný flush, černá skříňka vidí čekající RT záznamy | č. 39 bod 7 | 3 |
| Protokol JSON Lines: potvrzení příkazů (`applied`), kontrola verze a schopností v `hello`, pád pracovního procesu, přepis místo přibývání souborů | č. 38 B3 | 7.6 |
| Registr kroků: strom (podzáložky), explicitní propojení, více souborů na roli | č. 38 B1 | 9.2 |
| Legacy: hranice D4 je nástroj → banka → přehrávač; kroky uvnitř nástroje se soubory nespojují | č. 39 bod 8 | 9.3 |
| Nový milník **M3b** (zkušební přepis stránky legacy a panelu editoru) jako tvrdá brána před M7 | K1/O1 | 10 |

Co jsem z připomínek **nepřijal**:
- *Zrušit zámky dat úplně* (č. 38 C1): nechávám je ve zjednodušené podobě – bez nich by dvě jednorázové úlohy
  (dva exporty do téhož souboru) kolidovaly a GUI by nemělo podle čeho zamknout ovladače (požadavek č. 34).
- *Zrušit `pause/resume` služby* (č. 38 C4): rozhraní zůstává (požadavek č. 35 je jmenuje), ale jako příznak
  `paused`, ne jako další fáze.
- *Nahradit oblasti textur pravidlem „jedna čekající oblast“* (č. 38 C7): přijato jen zčásti – slučování
  překryvů je pryč, fronta oblastí zůstává (pruhy velkého plátna).
- *Měřič, volič předvoleb, graf a vlastní pohled do `IParamSet`* (č. 39): zůstávají v legacy `IParamPage`,
  jak navrhla sama kontrola.
- *Obecná historie příkazů (zpět/znovu) v knihovně* (č. 38 B4): zatím ne, patří službě deformace v editoru.
- *Ortografický 2D režim viewportu pro plátno UV* (č. 38 B5): místo něj dávkové kreslení na `Canvas`.

## 0. Výchozí rozhodnutí

### 0.1 Rozhodnutí uživatele, která mají přednost před doporučeními průzkumů

| Téma | Průzkum doporučoval | Platí (rozhodnutí uživatele) | Důsledek pro návrh |
|---|---|---|---|
| ImGui | nechat veřejné, schovat jen SDL a GL | **ImGui, SDL i OpenGL jsou vnitřní detail** | aplikace kreslí jen přes `view::Ui` a `view::Canvas`; obě GUI se přepisují; sada widgetů musí být úplná (kap. 5.4) |
| Profil `compact` 800×480 | ponechat jako „malé okno“ | **nepřenáší se** | `Canvas::compact()` z kontraktu mizí; v legacy se upraví `ProbeCanvas`, testy shody a golden otisky |
| Raspberry Pi, KMSDRM, GLES | – | nepřenáší se | žádné `kPanelOnly`, `ITHACA_GLES`, `video_driver` |
| Šifrování | – | nepřenáší se | `io/file_handle` bez `DecryptingFileHandle`; `ithaca_crypto`, `sha256` se nepřebírají |
| Video | – | v knihovně jen port | adaptér Python + cv2 žije v editoru |
| Grafika | – | teď OpenGL 3 (jiný backend je jen poznámka k budoucnu) | rozhraní `render::IRenderer` bez typů OpenGL (kap. 6.4) |
| Vkládání | – | předpona `ithaca/…` | `#include <ithaca/log/log.h>` |
| Běhový log | – | přes wrapper do `./logs/`, jinak uživatelská složka | `log::openAppLog` s pořadím zdrojů cesty (kap. 3.4) |
| Úlohy v GUI (api-items č. 34) | jedna úloha naráz | **běžící úloha nezamkne okno, úlohy jdou souběžně** | správce úloh `tasks::JobManager`, výlučné zámky jen nad kolidujícími daty, widget seznamu úloh (kap. 7.1, 7.2) |
| Objekty jako služby (č. 35) | – | **dlouho žijící objekty běží jako služby** | `tasks::Service` uvnitř modulu: životní cyklus, příkazy dovnitř, snímky s verzí ven (kap. 7.3, 7.4) |
| Samostatné moduly (D4) | – | **krok workflow = modul spojený s ostatními jen normalizovanými soubory** | vrstvy `artifact` (hlavička souboru: formát, verze, původ, otisky) a `workflow` (rozhraní kroku, registr, CLI), kap. 9 |
| Průběžná aktualizace UV (č. 36) | ruční obnovení | **plátno i textura na modelu se obnovují samy** | uvnitř modulu aktualizace textur z jiného vlákna (kap. 5.5, 6.3); mezi moduly průběžně přepisovaný soubor (kap. 9.1) |
| Návaznost mezi moduly (D5) | sdílená tabule verzí | **jen soubory, časté průběžné ukládání; žádný kanál v paměti mezi moduly** | hlavička s revizí a stavem `draft`/`final`, atomický zápis, `ThrottledWriter`, `Watcher` (kap. 9.1) |

### 0.2 Zásady

1. **Jeden směr závislostí.** Vrstva smí vkládat jen vrstvy pod sebou podle tabulky v kap. 1.3. Hlídá to lint `orchestrator/codemap.py` nad `docs/layers.json` (kap. 1.4).
2. **Kontrakt odděleně od implementace.** Vše, co potřebuje modul nebo stránka aplikace k překladu
   (plátno, widgety, hooky, porty), jsou čisté hlavičky bez třetích stran. Okno, zvuková karta a
   podprocesy jsou implementace, které linkuje až spustitelný program.
3. **Cizí knihovnu vkládá jen její adaptér** (`.cpp` uvnitř knihovny). Žádná veřejná hlavička
   nevkládá `imgui.h`, `SDL3/…`, OpenGL, `miniaudio.h`, `RtMidi.h`.
4. **RT cesta**: žádná alokace, zámek, I/O ani výjimka. Funkce volané z audio vlákna jsou `noexcept`
   a v dokumentaci hlavičky nesou značku `RT-SAFE`.
5. **Chyby se vracejí hodnotou.** Výjimky knihovna nevyhazuje (kap. 2.1).
6. **Jazyk**: C++20 (oba staré projekty mají `CMAKE_CXX_STANDARD 20`, bez rozšíření), nejnižší
   hardwarová vrstva zvuku a MIDI má rozhraní v C (C11). Identifikátory anglicky, komentáře v kódu
   česky bez diakritiky, dokumentace česky s diakritikou.
7. Knihovna nenastavuje globální volby překladače (`add_compile_options`), cizí kód překládá s `-w`.

---

## 1. Adresářová struktura a CMake

### 1.1 Adresáře

```
ithaca-lib/
  CMakeLists.txt                 koren: volby, 3rd-party cile, vrstvy, testy
  cmake/
    IthacaLib.cmake              ithaca_add_executable, ithaca_add_tests, ithaca_embed_fonts
    IthacaLibOptions.cmake       volby ITHACA_LIB_WITH_*
    RunFontEmbed.cmake           prenosne generovani zabudovanych pisem (i pri CMAKE_CROSSCOMPILING)
    ThirdParty.cmake             cile cizich knihoven (imgui, SDL3, rtmidi, ...), vse s -w
    toolchains/mingw-w64-x86_64.cmake  toolchain pro krizovy preklad Windows x86_64 z macOS
    check-public-headers.cmake   doplnkova kontrola: cizi hlavicky jen v adapterech (ctest test_public_headers)
    check-app-includes.cmake     kontrola pro aplikace: zadne imgui/SDL/GL v jejich kodu
    win/utf8.manifest            manifest UTF-8 pro kazdou spustitelnou na Windows
  include/ithaca/                VEREJNE hlavicky, jedina vkladaci cesta
    core/  log/  util/           -> cil ithaca::core
    io/                          -> ithaca::io
    hooks/                       -> ithaca::hooks      (hlavickovy)
    view/                        -> ithaca::view       (hlavickovy: geometrie, mrizka, platno, Ui, vstup)
    audio/  midi/  video/        -> ithaca::audio_port, ithaca::midi_port, ithaca::video_port (hlavickove)
                                    + ithaca::audio, ithaca::midi (adaptery)
    tasks/                       -> ithaca::tasks      (spravce uloh, sluzby)
    artifact/                    -> ithaca::artifact   (hlavicka normalizovaneho souboru)
    workflow/                    -> ithaca::workflow   (modul kroku, registr kroku, CLI)
    process/                     -> ithaca::process    (podproces, JSON Lines)
    render/                      -> ithaca::render
    gui/                         -> ithaca::gui_core, ithaca::gui, ithaca::gui_embedded
    view3d/                      -> ithaca::view3d_core (matematika), ithaca::view3d (viewport)
    testkit/                     -> ithaca::testkit
  src/<vrstva>/                  implementace + vlastni CMakeLists.txt kazde vrstvy
  tests/<vrstva>/test_*.cpp      doctest, jeden soubor = jeden test v ctest
  examples/                      hello-cli, hello-gui, hello-viewport, hello-audio, hello-process
  3rd-party/                     cizi kod beze zmen (jen cteni)
  docs/                          README.md (rozcestnik), architecture.md, layers.json, api/<vrstva>.md, protocols/, guides/, code-map/
  tools/                         doc_examples.py (kontrola prikladu v dokumentaci), ap/ (referencni generator formatu), check-docs.cmake
  orchestrator/ ...              orchestrator: samostatny nastroj (mimo knihovnu, nelinkuje se); projektovy portal
                                 a codemap.py (lint hlavicek a vrstev + mapa kodu; pise koordinator)
```

Vnitřní hlavičky (např. obal ImGui) leží v `src/<vrstva>/` a nejsou na vkládací cestě aplikací.

### 1.2 Cíle CMake a volby

| Cíl | Druh | Obsah | Staví se |
|---|---|---|---|
| `ithaca::core` | STATIC | `Result`, logger, util, adresář konfigurace, zpráva o pádu, RT priorita, i18n, kódování textu Base32 / Crockford / Base45 | vždy |
| `ithaca::hooks` | INTERFACE | kontrakty hook vrstvy (snímek stavu, parametry, příkazy, úlohy, služby) | vždy |
| `ithaca::view` | INTERFACE | geometrie, mřížka, `Canvas`, `Ui`, vstup, role barev a písem | vždy |
| `ithaca::io` | STATIC | `Vfs`, soubory, nativní adaptér, plochý JSON, předvolby, obrázek v paměti, sha1/crc32, soukromý soubor (zápis, fail-closed čtení, skartace) | vždy |
| `ithaca::json` | INTERFACE | nlohmann/json z `3rd-party` | vždy |
| `ithaca::pocketfft`, `ithaca::eigen` | INTERFACE | volitelné hlavičkové cíle cizích knihoven pro legacy (rozhodnutí L3); knihovna sama je nepoužívá | vždy |
| `ithaca::audio_port`, `ithaca::midi_port`, `ithaca::video_port` | INTERFACE | porty; MIDI navíc `Event`, `parse`, `Queue`, jména portů | vždy |
| `ithaca::tasks` | STATIC | správce úloh na pozadí, výlučné zámky dat, služby (schránka příkazů, publikovaný snímek s verzí) | vždy |
| `ithaca::artifact` | STATIC | normalizovaný soubor: malá hlavička (formát, verze, revize, stav, původ, otisky) + přílohy; atomický zápis, omezení četnosti, sledování změn | vždy |
| `ithaca::workflow` | STATIC | rozhraní modulu kroku, registr kroků, stav kroku, vstupní bod pro CLI | vždy |
| `ithaca::process` | STATIC | podproces, JSON Lines, úloha nad podprocesem, trvalý pracovní proces | vždy |
| `ithaca::audio` | STATIC | C vrstva + adaptér miniaudio (výstup, nahrávání) | `ITHACA_LIB_WITH_AUDIO` |
| `ithaca::midi` | STATIC | C vrstva + adaptér RtMidi | `ITHACA_LIB_WITH_MIDI` |
| `ithaca::render` | STATIC | `IRenderer` + implementace OpenGL 3.3 | `ITHACA_LIB_WITH_GUI` |
| `ithaca::gui_core` | STATIC | sdílené multiplatformní jádro widgetů, písem, motivů a obrázků s izolovaným stavem na každou instanci (bez SDL3 a OpenGL) | `ITHACA_LIB_WITH_GUI` |
| `ithaca::gui` | STATIC | samostatné okno aplikace, smyčka, dialogy, bezpečnost okna, headless (SDL3 + OpenGL 3.3 nad `ithaca::gui_core`) | `ITHACA_LIB_WITH_GUI` |
| `ithaca::gui_embedded` | STATIC | vložený pohled `EmbeddedView` (`ithaca/gui/embedded_view.h`) do cizího nativního okna pro DAW pluginy (AUv3 / AU / VST3) bez SDL3 a OpenGL: Metal na macOS (`-fapplication-extension`), Win32 + Direct3D 11 na Windows | `ITHACA_LIB_WITH_GUI` |
| `ithaca::gui_shared` | **SHARED** (`ithaca_gui.dll` / `libithaca_gui.so` / `libithaca_gui.dylib`) | ploché C11 ABI `ithaca/gui/gui_c.h` nad `ithaca::gui` a `ithaca::view`; nad ním balíček Pythonu `python/ithaca/gui` (cffi) | `ITHACA_LIB_WITH_GUI` |
| `ithaca::view3d_core` | INTERFACE | kamera, stereo, paprsek, picking (čistá matematika) | vždy |
| `ithaca::view3d` | STATIC | viewport do textury, vrstvy scény, tah bodů | `ITHACA_LIB_WITH_VIEW3D` (vyžaduje GUI) |
| `ithaca::render_api` | INTERFACE | rozhraní `render/renderer.h` (včetně `IRenderer::nativeHandle` a `nativeTextureHandle`) a `MemoryRenderer` bez grafiky | vždy |
| `ithaca::crypto` | STATIC | obálka nad mbedTLS (hash, HMAC-SHA1/256/512, SHA-256 po částech, HKDF, PBKDF2-HMAC-SHA256/512 bez PSA zámku, AEAD a sans-I/O stránkový/chunkovaný kodek `aead_pages.h`, X25519, P-256) a nad referenčním Argon2 (Argon2id, BLAKE2b; cíl `ithaca::3p_argon2`), port identity zařízení `DeviceKeys` a C11 callback továrna `c_device_keys.h`, klient TLS (`TlsClient`) s ověřením certifikátu úložištěm systému – L0 protokolu ap | `ITHACA_LIB_WITH_AP` (výchozí `OFF`) |
| `ithaca::net` | STATIC | sokety TCP (Winsock, BSD sokety): spojení podle jména, neblokující čtení a zápis, čekání s budíkem – L0, první síťový kód knihovny | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_codec` | STATIC | přísné deterministické CBOR, hex, UTF-8 (validace a krácení deleguje na `util/utf8.h`) – základ formátů ap | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_events` | STATIC | katalog událostí logu ap (generovaný z `log-events.json`), kodér zprávy, zápis do loggeru | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_secure` | STATIC | L2 bez I/O: obal relay (Noise NK), ap obal (Noise NN), rámce, ověřovací rámec, otisky, obalení tajemství, párování se závazkem (`pairing.h`: závazek, krátký kód SAS, QR) | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_identity` | STATIC | L4 bez I/O: seznam zařízení, pravidla přijetí, nová verze seznamu, `DeviceListKeeper` | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_control` | STATIC | L5 bez I/O: typované řídicí zprávy s přísným kodekem, automat zařízení `ControlClient`, automat relay `ControlServer` (vydává příkazy, čeká na výsledky); verze 2 zpráv (vyjednává se v `hello`): párování se závazkem – QR a krátký kód ([`ap/pairing.md`](ap/pairing.md)), offline schránka a push ([`ap/mailbox.md`](ap/mailbox.md)) | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_transport` | STATIC | L1: port `Link`, vlastní klient WebSocketu přes TLS, trubka v paměti, HTTP GET, vlákno spojení `LinkRunner` (jediné místo protokolu se sokety a vláknem) | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_connection` | STATIC | spojení nad sítí: `fetchCompat`, `ControlConnection`, `SessionConnection` – skládá L1 s automaty L5, události frontou | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_profile` | STATIC | profil zařízení na disku: identita (klíče v souboru jen pro uživatele), nastavení, účet se seznamem zařízení, připnutý klíč služby, zámek složky | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_device` | STATIC | fasáda L6: `Device` nad profilem, řídicím spojením a relacemi (vlákno služby, fronta událostí, vše se samo ukládá); hlavní rozhraní pro aplikace nad protokolem. Relace `Session` má samostatnou hlavičku `ap/device/session.h` (kód nad relací nepotřebuje `device.h`) a probuzení `wake()` z jiného vlákna | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_testkit` | STATIC | jen pro testy: `testkit::sessionPair()` – dvě propojené `device::Session` v paměti (dočasný účet, trubka místo datové nohy, bez relay a sítě; volitelně s klíči zařízení testovaného kódu); komponenta `ap_testkit` v `layers.json` (smí `ap_device` a níž) | `ITHACA_LIB_WITH_AP` |
| `ithaca::ap_shared` | **SHARED** (`ap.dll` / `libap.so` / `libap.dylib`) | ploché C API `ithaca/ap/ap_c.h` nad L1, L2, L4, L5 a fasádou L6; exportuje jen funkce z hlavičky; nad ním balíček Pythonu `python/ithaca/ap` (cffi) | `ITHACA_LIB_WITH_AP` |
| `ithaca::testkit` | INTERFACE | `MemVfs`, `ProbeCanvas`, `RecordingUi`, `FakeRenderer`, doctest | `ITHACA_LIB_BUILD_TESTS` nebo na žádost; funguje i s vypnutým GUI |

`ithaca::core` nese i čistou C hlavičku `core/c_buffer.h` (typ `ap_buffer` a kódy `AP_*`),
hlavičkový soubor `core/c_abi_guard.h` (nulování paměti, hex, kontrola hloubky JSON a bezvýjimkový
trampolín bez `nlohmann/json`), podmíněné `core/jni_raii.h` pro JNI, `util/utf8.h` (RFC 3629 +
deterministické NFC bez ICU) a `util/safe_filename.h` – vše vždy dostupné i při
`ITHACA_LIB_WITH_AP=OFF`. Komponenta `ap_codec` na `util` deleguje validaci a krácení UTF-8
(`"ap_codec": ["core", "util"]` v `docs/layers.json`).

**Proč sans-I/O `aead_pages.h` patří do `crypto`, a nikoli do `io`:** vrstva `io`
(`["core", "log", "util"]`) se překládá **vždy** (i s `ITHACA_LIB_WITH_AP=OFF`) a nesmí záviset na
`crypto` ani na třetích stranách typu SQLite. Stránkové a chunkované AEAD (`crypto/aead_pages.h`)
je proto záměrně navrženo jako čistý sans-I/O kryptografický kodek ve vrstvě `crypto` (L0, 0
souborového I/O, 0 SQLite); nad ním pak aplikace postaví tenký VFS nebo souborový adaptér.

Volby (výchozí `ON`, kromě testů): `ITHACA_LIB_WITH_GUI`, `ITHACA_LIB_WITH_AUDIO`, `ITHACA_LIB_WITH_MIDI`,
`ITHACA_LIB_WITH_VIEW3D`, `ITHACA_LIB_BUILD_TESTS` (výchozí `ON` jen když je knihovna kořenový projekt),
`ITHACA_LIB_BUILD_EXAMPLES`. Mimo ně: `ITHACA_LIB_WITH_AP` (výchozí `OFF`, komponenty protokolu ap
a mbedTLS), `ITHACA_LIB_SANITIZERS` (výchozí `OFF`: per-target ASan + UBSan pro cíle s
`ithaca_enable_release_hardening`), `ITHACA_LIB_POSITION_INDEPENDENT_CODE` (výchozí `ON`: cíle
knihovny se překládají s `-fPIC`, aby šly přilinkovat do sdílené knihovny; platí jen pro adresář
knihovny) a `ITHACA_LIB_MBEDTLS_USER_CONFIG` (výchozí prázdné: doplněk konfigurace mbedTLS od
aplikace, [api/third_party.md](api/third_party.md)). Sdílené knihovny `ithaca_ap_shared` (`<build>/ap/`)
a `ithaca_gui_shared` (`<build>/gui/`) používají per-target makro `ithaca_apply_shared_c_abi_exports`.
S `GUI=OFF AUDIO=OFF MIDI=OFF` se nepřekládá SDL, ImGui, miniaudio ani RtMidi – to je sestavení pro
CLI a testy (cíl: desítky sekund místo minut).

Pomocné funkce pro aplikace (`cmake/IthacaLib.cmake`, vše přísně per-target, viz
[`guides/cmake-helpers.md`](guides/cmake-helpers.md)):

```cmake
ithaca_add_executable(<name> [GUI] SOURCES ... DEPS ...)              # manifest UTF-8 (Windows), vystup do build/
ithaca_add_tests(<prefix> <dir> <libs...>)                            # kazdy <dir>/test_<x>.cpp -> ctest test_<prefix>_<x>
ithaca_enable_release_hardening(<target>)                             # per-target bezpecnostni volby (+ ITHACA_LIB_SANITIZERS)
ithaca_apply_shared_c_abi_exports(<target> MAP_FILE <p> PATTERNS ...) # skryta viditelnost + whitelist exportu C ABI
ithaca_assert_no_forbidden_links(<target> <forbidden...>)             # rekurzivni kontrola zakazanych vazeb (izolace enklav)
```

### 1.3 Povolené závislosti

Řádek smí vkládat sloupce označené `x` (a sám sebe). Cizí knihovny jsou vždy `PRIVATE`. Tabulka je po
cílech CMake pro čtení; strojová podoba po komponentách je `docs/layers.json` v kap. 1.4.

| vrstva ↓ smí vkládat → | core | hooks | view | json | io | *_port | tasks | process | render | gui | view3d_core | cizí kód (jen `.cpp`) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `core` | | | | | | | | | | | | systém (`avrt`, `dbghelp`) |
| `hooks` | x | | | | | | | | | | | – |
| `view` | | x | | | | | | | | | | – |
| `io` | x | | | x | | | | | | | | `stb_image` |
| `audio_port`, `midi_port` | | | | | | | | | | | | – |
| `video_port` | x | | | | x | | | | | | | – |
| `tasks` | x | x | | | | | | | | | | – |
| `process` | x | x | | x | | | x | | | | | systém |
| `audio` | x | | | | | x | | | | | | `miniaudio` |
| `midi` | x | | | | | x | | | | | | `RtMidi` |
| `render` | x | | | | x | | | | | | | OpenGL (+ loader na Windows) |
| `view3d_core` | | | x | | | | | | | | | – |
| `gui` | x | x | x | | x | | | | x | | | `imgui`, `SDL3` |
| `view3d` | x | | x | | x | | | | x | x | x | – |
| `testkit` | x | x | x | | x | | | | x | | | `doctest` |

Dva řádky mimo tabulku (přibyly s rozhodnutím D4): `artifact` smí `core`, `io`, `json`; `workflow` smí `core`,
`hooks`, `view`, `io`, `json`, `tasks`, `artifact` – ne `gui` (stránka kroku kreslí přes `view::Ui`, takže modul
jde přeložit a testovat bez okna). `testkit` navíc smí `artifact`, `tasks` a `workflow` (test shody kroku).

(`hooks` vkládá z `core` jen `core/result.h`. `testkit` vkládá z `render` jen hlavičku rozhraní – samostatný
hlavičkový cíl `ithaca::render_api`, který se staví vždy, takže `testkit` jde přeložit i s vypnutým GUI.)

Záměrné mezery: `gui` nezná `tasks`, `process`, `audio` ani `midi` – widget seznamu úloh bere jen data
z `hooks` (`JobInfo`, `LockInfo`), seznam portů dodá hook vrstva aplikace; `tasks` a `process` neznají
`gui`; `tasks` nezná podprocesy; `view` a `hooks` neznají žádnou implementaci.

### 1.4 Komponenty, `docs/layers.json` a hlídání vrstev

Vrstvy hlídá **společný nástroj** `orchestrator/codemap.py --lint --layers docs/layers.json` (popis v
`docs/guides/file-header.md`), spouštěný z CTestu jako `test_layers`. Vlastní `check-layers.cmake` knihovna
nemá. Každý zdrojový soubor knihovny proto začíná hlavičkou:

```cpp
// @component tasks
// @purpose   Spravce uloh na pozadi: fronta, soubeh, zamky dat, doruceni vysledku.
// @depends   core, hooks
// @thread    any
```

**Jména komponent** (přesně takto se píší do `@component`; komponenta = adresář pod `include/ithaca/` a
`src/`, s výjimkou portů, které sdílejí adresář se svým adaptérem a liší se hlavičkou souboru):

| `@component` | Cíl CMake | Soubory |
|---|---|---|
| `core` | `ithaca::core` | `core/` (`result.h`, `version.h`) |
| `log` | `ithaca::core` | `log/` |
| `util` | `ithaca::core` | `util/` |
| `io` | `ithaca::io` | `io/` |
| `hooks` | `ithaca::hooks` | `hooks/` |
| `view` | `ithaca::view` | `view/` |
| `tasks` | `ithaca::tasks` | `tasks/` (správce úloh i služby; samostatnou komponentu `services` nenavrhuji – služba bez správce nedává smysl) |
| `process` | `ithaca::process` | `process/` |
| `artifact` | `ithaca::artifact` | `artifact/` |
| `workflow` | `ithaca::workflow` | `workflow/` |
| `audio_port` | `ithaca::audio_port` | `audio/audio_backend.h`, `audio/audio_capture.h` |
| `audio` | `ithaca::audio` | `audio/hw_audio.h`, `audio/audio_factory.h`, `src/audio/` |
| `midi_port` | `ithaca::midi_port` | `midi/midi_*.h`, `midi/port_names.h` |
| `midi` | `ithaca::midi` | `midi/hw_midi.h`, `midi/midi_factory.h`, `src/midi/` |
| `video` | `ithaca::video_port` | `video/` |
| `render_api` | `ithaca::render_api` | `render/renderer.h` |
| `render` | `ithaca::render` | `src/render/` |
| `gui` | `ithaca::gui_core`, `ithaca::gui`, `ithaca::gui_embedded` | `gui/`, `src/gui/` |
| `gui_c` | `ithaca::gui_shared` | `gui/gui_c.h`, `src/gui/c_api/` |
| `python-core` | Python `ithaca._cffi_loader` | `python/ithaca/_cffi_loader.py` (sdílený CFFI loader pro `ap-python` a `gui-python`) |
| `gui-python` | Python `ithaca.gui` | `python/ithaca/gui/` |
| `view3d_core` | `ithaca::view3d_core` | `view3d/camera.h`, `stereo.h`, `picking.h` |
| `view3d` | `ithaca::view3d` | `view3d/viewport.h`, `src/view3d/` |
| `testkit` | `ithaca::testkit` | `testkit/` |
| `ap_testkit` | `ithaca::ap_testkit` | `testkit/session_pair.h`, `src/ap/testkit/` |
| `<komponenta>-tests` | testy | `tests/<komponenta>/` (stejná konvence jako `orchestrator-tests`) |
| `examples` | ukázky | `examples/` |

**`docs/layers.json`** – tabulka 1.3 ve tvaru pro lint (komponenta → povolené závislosti; komponenta
sama na sebe se neuvádí). Tento blok se při M0 uloží beze změny jako soubor a tabulka 1.3 se z něj generuje:

```json
{
  "core":        [],
  "log":         ["core", "util"],
  "util":        ["core"],
  "hooks":       ["core"],
  "view":        ["hooks"],
  "io":          ["core", "log", "util"],
  "tasks":       ["core", "log", "util", "hooks"],
  "process":     ["core", "log", "util", "hooks", "tasks"],
  "artifact":    ["core", "log", "util", "io"],
  "workflow":    ["core", "log", "util", "io", "hooks", "view", "tasks", "artifact"],
  "audio_port":  [],
  "midi_port":   [],
  "video":       ["core", "io"],
  "audio":       ["core", "log", "util", "audio_port"],
  "midi":        ["core", "log", "util", "midi_port"],
  "render_api":  ["core", "io"],
  "render":      ["core", "log", "util", "io", "render_api"],
  "view3d_core": ["view"],
  "gui":         ["core", "log", "util", "io", "hooks", "view", "render_api", "render"],
  "view3d":      ["core", "log", "util", "io", "view", "render_api", "gui", "view3d_core"],
  "testkit":     ["core", "log", "util", "io", "hooks", "view", "render_api", "tasks", "artifact", "workflow"],
  "examples":    ["core", "log", "util", "io", "hooks", "view", "tasks", "process", "artifact", "workflow", "audio_port", "audio",
                  "midi_port", "midi", "video", "gui", "view3d_core", "view3d"]
}
```

Pro testy se do souboru doplní řádky `"<komponenta>-tests"` = komponenta + její závislosti + `testkit`.
Jemnější dělení `core` / `log` / `util` uvnitř jednoho cíle CMake je záměrné: `util` nesmí záviset na
loggeru naopak než je uvedeno (`log` potřebuje `util/config_dir` pro soubor logu; `util/crash_handler`
čte černou skříňku přes ukazatel na funkci, ne přes vložení `log`).

Co lint neumí a hlídá se jinak:

1. **Cizí kód.** Pravidlo „veřejná hlavička nevkládá `imgui`, `SDL`, OpenGL, `glad`, `miniaudio`, `RtMidi`,
   `stb_`“ a „cizí hlavičku smí vložit jen soubor ze seznamu adaptérů“ (`nlohmann/json.hpp` jen
   `process/json_lines.h` a `io/layered_config.h`) hlídá malý skript `cmake/check-public-headers.cmake`
   (ctest `test_public_headers`). Návrh pro koordinátora: přidat do `codemap.py` cizí knihovny jako
   komponenty (`3p-imgui`, `3p-sdl` …) – pak by stačil jen `layers.json` a skript by odpadl.
2. **Vynucení překladačem**: vkládací cesty ImGui, SDL a miniaudio jsou u cílů `PRIVATE`, aplikace je na
   cestě vůbec nemá.
3. **`test_headers`**: každá veřejná hlavička se přeloží sama (odhalí chybějící `#include`).
4. **`test_minimal_build`**: konfigurace s vypnutým GUI, zvukem a MIDI se musí přeložit a projít testy.
5. **Pro aplikace** `ithaca_check_app_includes(target)`; oba cílové repozitáře mají vlastní `docs/layers.json`
   se svými komponentami a komponenty knihovny v něm uvádějí jako povolené závislosti (stránky GUI jen
   `view`, `hooks`; jádra modulů nic).

### 1.5 Připojení v cílových projektech

Návrh: **`add_subdirectory`**, ne instalovaný balíček. Důvody: oba průzkumy to žádají, knihovna se
vyvíjí souběžně s aplikacemi, statické sestavení s LTO a sanitizéry aplikace musí vidět zdroje, a
`find_package` by přidal krok instalace bez užitku.

```cmake
# v cilovem projektu: cmake/FindIthacaLibDir.cmake (asi 30 radku, kopie v obou repozitarich)
#   poradi: -DITHACA_LIB_DIR  ->  $ENV{ITHACA_LIB_DIR}  ->  ~/Projects/ithaca-lib  ->  <repo>/.ithaca-lib-cache/ithaca-lib
#   nenalezeno = chyba s presnym prikazem, jak knihovnu ziskat (wrapper nebo git clone)
set(ITHACA_LIB_WITH_AUDIO OFF)                      # editor zvuk nechce
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
ithaca_lib_require(VERSION 0.1)                     # kontrola verze API knihovny
target_link_libraries(my-app PRIVATE ithaca::gui ithaca::view3d ithaca::process)
```

Pre-build synchronizaci dělá **wrapper** (`ithaca-*-run.sh/.ps1`), ne CMake: existuje-li
`~/Projects/ithaca-lib`, použije ji tak, jak je; jinak `git clone` / `git pull` do
`.ithaca-lib-cache/` (v `.gitignore`). CMake za překladu nic nestahuje. Wrapper zapíše do logu
použitou cestu a `git rev-parse HEAD` knihovny.

### 1.6 Dokumentace (rozhodnutí D1 a D2)

Stejná struktura jako v obou cílových repozitářích:

```
docs/
  README.md            rozcestnik: co kde je, jak knihovnu pripojit, odkazy na stranky vrstev
  architecture.md      tento dokument: vrstvy, zavislosti, vlakna, pravidla
  api/<vrstva>.md      jedna stranka na cil CMake
  protocols/           formaty na drate a na disku, kazdy s cislem verze
  guides/              postupy (novy widget, nova sluzba, pripojeni knihovny, golden testy)
  code-map/            mapa kodu generovana nastrojem orchestrator/codemap.py (Mermaid; pise koordinator)
```

**Hlavičky jsou referenční pravda.** Nad každou veřejnou funkcí je krátký komentář (česky bez diakritiky):
co dělá, z jakého vlákna se smí volat (`GUI`, `RT-SAFE`, `libovolne`, `NE Z GUI VLAKNA`) a jak hlásí chybu.
Signatury se do `.md` neopisují; stránka vrstvy na hlavičky jen odkazuje.

**Osnova každé stránky `docs/api/<vrstva>.md`** (pevné nadpisy, hlídá je test): Účel · Závislosti ·
Vlákna a real-time · Hlavičky (tabulka: hlavička, k čemu je) · Klíčové typy · Chyby · Příklad (překládá se
jako test) · Hooky.

**Stránky, které knihovna bude mít** (jedna na cíl z kap. 1.2):

| Stránka | Cíl | Vzniká v milníku |
|---|---|---|
| `api/core.md` | `ithaca::core` (chyby, logger, util, konfigurace, zpráva o pádu, i18n) | M1 |
| `api/io.md` | `ithaca::io` | M2 |
| `api/third_party.md` | `ithaca::json`, `ithaca::pocketfft`, `ithaca::eigen` (verze, licence, pravidlo, kde se smí vkládat) | M0 |
| `api/hooks.md` | `ithaca::hooks` | M3 |
| `api/view.md` | `ithaca::view` (geometrie, mřížka, plátno, `Ui`, vstup) | M3 |
| `api/tasks.md` | `ithaca::tasks` (správce úloh, zámky dat, služby) | M4 |
| `api/process.md` | `ithaca::process` | M4 |
| `api/artifact.md` | `ithaca::artifact` | M2 |
| `api/workflow.md` | `ithaca::workflow` (rozhraní kroku, registr, CLI, test shody) | M4 |
| `api/audio_port.md`, `api/audio.md` | `ithaca::audio_port`, `ithaca::audio` | M5 |
| `api/midi_port.md`, `api/midi.md` | `ithaca::midi_port`, `ithaca::midi` | M5 |
| `api/video_port.md` | `ithaca::video_port` | M9 |
| `api/render.md` | `ithaca::render` | M6 |
| `api/gui.md` | `ithaca::gui` (aplikace, okno, témata, obrázky, dialogy, bezpečnost okna, headless, C ABI) | M6, M7 |
| `api/gui_python.md` | balíček Pythonu `ithaca.gui` (cffi nad `libithaca_gui`: okno, widgety, QR kódy, bezokenní testy `AppHost`) | M7 |
| `api/view3d_core.md`, `api/view3d.md` | `ithaca::view3d_core`, `ithaca::view3d` | M8 |
| `api/testkit.md` | `ithaca::testkit`, `ithaca::ap_testkit` (`sessionPair`) | M3 |

`docs/protocols/`: `artifact-header.md` (obálka normalizovaného souboru, kap. 9.1), `job-events.md` (`ithaca-job-events/1`, kap. 7.6), `log-format.md` (řádek logu a zpráva
o pádu), `prefs.md` (plochý JSON předvoleb a `NamedLayout`), `screenshot-env.md` (proměnné `ITHACA_*` pro
běh bez obsluhy). `docs/guides/`: `connect-library.md`, `new-widget.md`, `new-service.md`, `golden-tests.md`,
`rt-rules.md`.

**Testy, které hlídají shodu dokumentace s kódem** (`tools/check-docs.cmake`, v `ctest`):

| Test | Co hlídá |
|---|---|
| `test_docs_pages` | každý vlastní cíl `ithaca::*` má stránku `docs/api/<vrstva>.md` a ta má všech osm nadpisů osnovy; cíle, které jen zpřístupňují cizí kód (`json`, `pocketfft`, `eigen`), sdílejí jednu stránku `api/third_party.md` (verze, licence, kde se smí vkládat) |
| `test_docs_headers` | každá veřejná hlavička z `include/ithaca/<vrstva>/` je v tabulce Hlavičky své stránky, a tabulka neuvádí hlavičku, která neexistuje |
| `test_docs_examples` | příklad stránky je skutečný soubor `tests/docs/example_<vrstva>.cpp` (přeloží se a spustí jako test); blok kódu ve stránce se musí shodovat se souborem mezi značkami, jinak test selže |
| `test_docs_comments` | nad každou veřejnou deklarací funkce v hlavičce je komentář a obsahuje značku vlákna (jednoduchá kontrola skriptem, ne úplný rozbor C++) |
| `test_docs_protocols` | číslo verze protokolu ve stránce `docs/protocols/*.md` se shoduje s konstantou v kódu (např. `kJobEventsProtocol`) |
| `test_docs_codemap` | `orchestrator/codemap.py --check`: mapa v `docs/code-map/` odpovídá aktuálním souborům (jinak „spusť generátor“) |
| `test_layers`, `test_public_headers`, `test_headers` | hlavičky souborů (`@component`, `@purpose`, `@depends`), vrstvy podle `docs/layers.json`, cizí kód jen v adaptérech, samostatnost hlaviček (kap. 1.4) |

Stránka vrstvy vzniká **ve stejném milníku jako vrstva** (ne na konci) a je podmínkou „hotovo“. Orchestrátor
zůstává místem jednání o API a odkazuje na `docs/` v Gitu.

### 1.7 Vlákna – kdo co smí

| Vlákno | Kdo ho vlastní | Co na něm běží | Smí | Nesmí |
|---|---|---|---|---|
| **GUI** (hlavní) | `gui::runApp` | `IApp::onFrameBegin`, `draw`, `JobManager::pump` + `on_done`, nahrávání textur, `take` dialogů | krátké zámky; `submit`, `cancel`, `post`, `latest`, `snapshot`, `list` | čekat na výpočet, podproces, zařízení nebo audio vlákno; `Process::wait`, `Job::wait` |
| **audio výstup** | adaptér zvuku | `IAudioCallback::render` | atomiky, bezzámkové fronty, `util::TripleBuffer`, `util::RtRetireQueue::push`, `util::ScopedFlushDenormals`, `LOG_RT_*`, `midi::Queue::pop` | zámek, alokace, I/O, výjimka, cokoli z `tasks`, `io`, `gui` |
| **audio vstup** | adaptér zvuku | `ICaptureSink::captured` | totéž co výstup | totéž co výstup |
| **MIDI adaptér** | adaptér MIDI | `IMidiSink::onMidi` | `midi::parse`, `Queue::push`, atomiky | blokovat |
| **flush RT logu** | `log::Logger` | `flushRtNow` po 10 ms, zápis do souboru, odběratelé | zámek loggeru, I/O | logovat z odběratele (potlačí se) |
| **pracovní vlákna úloh** | `tasks::JobManager` (nejvýš `max_parallel`) | `JobFn`, `process::runProcessJob` | cokoli ne-RT, blokovat, I/O; hlásit průběh přes `JobContext` | volat `Ui`, `Images` kromě `postUpdate/postRegion`, renderer |
| **vlákno služby** | `tasks::Service` (jedno na službu) | `onStart`, `onCommand`, `step`, `onStop`, `WorkerProcess::poll/send` | totéž co úloha; `publish` | totéž co úloha |
| **čtení podprocesu** | vlákno, které volá `Process::wait` (úloha nebo služba) | `ILineSink` | totéž co úloha | – |
| **sledování artefaktů** | `artifact::Watcher` (1 vlákno) | dotaz na velikost a čas změny hlaviček po 500 ms, čtení změněné hlavičky | I/O; změny si odběratel vyzvedne přes `poll` | volat aplikaci |
| **dekódování obrázků** | `gui::ImageCache` (1 vlákno) | `io::loadImage` | I/O, pak `postUpdate` | renderer |
| **systémové dialogy** | SDL (libovolné vlákno) | uložení výsledku pod krátkým zámkem | nic dalšího | volat aplikaci (výsledek se vyzvedne přes `take` na vlákně GUI) |
| **zpráva o pádu** | obsluha signálu / SEH | `dumpBlackBox`, zápis souboru | jen funkce bezpečné v obsluze signálu | alokace, zámky |

Přechody mezi vlákny jsou jen čtyř druhů a každý má svou třídu: bezzámkové RT přechody (`midi::Queue`,
RT log, `util::TripleBuffer`, `util::RtRetireQueue`), schránka příkazů (`tasks::Mailbox`), publikovaný
neměnný snímek s verzí (`tasks::Published`) a výsledky doručené při `pump()`. Mezi **moduly** není
přechod žádný – jen soubory (kap. 9.1). Sdílený měnitelný stav mezi vlákny mimo tyto cesty je chyba
návrhu.

---

## 2. Vrstvy jednotlivě

### 2.1 `ithaca::core` – chyby, logger, util

**Účel:** základ bez třetích stran, který smí linkovat vše včetně hudebních modulů a CLI.

**Odkud:** `sdk/util/{log,crc32,parallel,denormals,utf8_path}.*`, `lib/util/{rt_priority,audio_thread,config_dir,crash_handler}.*`,
`lib/util/sysinfo.h`, `lib/ui/log_subscriber.h` (kruhový buffer logu bez GUI), mechanismus z `lib/ui/i18n.h`
(bez tabulky `kTable` – ta zůstává v legacy). Nepřebírá se `ithaca_crypto`, `sha256`, `note_name.h`,
`app_config`, `version.h`.

**Hlavičky:** `core/result.h`, `core/version.h`, `log/log.h`, `log/log_ring.h`, `util/utf8_path.h`,
`util/crc32.h`, `util/parallel.h`, `util/denormals.h`, `util/rt_retire_queue.h`, `util/triple_buffer.h`,
`util/rt_priority.h`, `util/audio_thread.h`, `util/config_dir.h`, `util/crash_handler.h`, `util/sysinfo.h`,
`util/time.h` (`nowIso`), `util/i18n.h`.

**Hlášení chyb** – jedna konvence pro nový kód:

```cpp
// ithaca/core/result.h
namespace ithaca {

enum class ErrorCode : uint16_t { Ok = 0, InvalidArgument, NotFound, Io, Format, Unsupported, Busy, Cancelled, Timeout, Device, Internal };

struct Error {
    ErrorCode   code = ErrorCode::Ok;
    std::string message;                 // anglicky, pro log; GUI si text prelozi
    bool ok() const { return code == ErrorCode::Ok; }
};

template <class T>
class Result {                           // bud hodnota, nebo chyba; zadne vyjimky
public:
    Result(T value);
    Result(Error error);
    bool        ok() const;
    const T&    value() const;           // jen kdyz ok()
    T&&         take();
    const Error& error() const;
};
using Status = Error;                    // funkce bez navratove hodnoty vraci Status

} // namespace ithaca
```

Pravidla:
- Nové API (proces, obrázek, video, dialogy, konfigurace) vrací `Result<T>` / `Status`.
- **Převzaté porty** (`io::Vfs`, `IFileHandle`, `IAudioBackend`, `IMidiBackend`) si ponechají dnešní
  tvar `bool` + `std::string* err`. Důvod: v legacy je na nich několik set volání a změna podpisu by
  migraci zdražila bez užitku. Je to vědomá dvojkolejnost (viz otevřená otázka O3).
- RT funkce vracejí `bool` nebo celočíselný kód, nikdy `std::string`.
- Výjimky: knihovna žádné nevyhazuje; na hranici vlákna úlohy (`process::Job`) je jedna pojistka
  `try/catch`, která výjimku z cizího kódu převede na `Error{Internal}`.

**RT-bezpečné:** `LOG_RT_*`, `util/denormals.h` (`enableFlushDenormals`, `ScopedFlushDenormals`),
`util/rt_retire_queue.h` (`push` – `collect` a destruktor nejsou RT-bezpečné), `util/triple_buffer.h`
(wait-free SPSC; u `publish()` pro nealokující typy), `setupAudioThreadOnce` (alokuje nejvýš při prvním
volání – dnešní chování, zdokumentovat), `crc32`. Ostatní ne.

Logger má vlastní kapitolu 3.

`util/config_dir.h` – parametrizace jménem aplikace (dnes natvrdo `ithaca-legacy`):

```cpp
namespace ithaca::util {
struct AppDirs {
    std::string app;                     // "ithaca-legacy", "ithaca-editor"
    std::string config_dir;              // macOS ~/Library/Application Support/<app>, Windows %APPDATA%\<app>
};
AppDirs     appDirs(const std::string& app, const std::string& override_dir = {});
std::string configFile(const AppDirs& dirs, const std::string& name);
}
```

Jméno složky se mění z `.ithaca-config` na jméno aplikace – nová aplikace tak nepřevezme starý stav
(cesty k neexistujícím bankám, klíče panelu Pi; riziko z `risk-logger-rt` bod 5).

### 2.2 `ithaca::io` – soubory a formáty

**Účel:** port souborového systému, bezpečný zápis, drobné obecné formáty.

**Odkud:** `sdk/ports/io/vfs.*`, `sdk/io/file_handle.*` (bez řádků s `DecryptingFileHandle`),
`sdk/io/file_writer.*`, `lib/adapters/io_native/native_vfs.*`, `lib/app/flat_json.*`, `lib/app/prefs.*`
(jen jazyk, motiv, `RecentList`), `lib/tooling/work_dir.h`; z avatara `ia/io.h` jen obecné části
(`sha1Hex`, `sha1File`, `readText/writeText`) a `gui_image` jako vzor pro dekódování.
Nepřebírá se: `wav_reader`, `wav_writer`, `resample` (zůstávají v legacy).

**Hlavičky:** `io/vfs.h`, `io/file_handle.h`, `io/file_writer.h`, `io/native_vfs.h`, `io/flat_json.h`,
`io/prefs.h`, `io/layered_config.h`, `io/image.h`, `io/hash.h`, `io/work_dir.h`.

```cpp
// ithaca/io/vfs.h - beze zmeny tvaru proti sdk/ports/io/vfs.h
namespace ithaca::io {
class Vfs {
public:
    virtual ~Vfs() = default;
    virtual bool stat(const std::string& path, Stat& out) = 0;
    virtual bool list(const std::string& dir, std::vector<DirEntry>& out, std::string* err) = 0;
    virtual std::unique_ptr<IFileHandle> openRead(const std::string& path, std::string* err) = 0;
    virtual std::unique_ptr<IFileWriter> openWrite(const std::string& path, std::string* err) = 0;  // zapis do <path>.tmp + commit
    // parent, filename, join, normalize, isUnder, cwd, makeDirs, remove ...
};
Vfs& nativeVfs();
}

// ithaca/io/image.h - obrazek v pameti (hranice video portu, textur a exportu)
namespace ithaca::io {
enum class PixelFormat : uint8_t { Gray8, Rgb8, Rgba8 };
struct Image {
    int width = 0, height = 0, stride = 0;
    PixelFormat format = PixelFormat::Rgba8;
    std::vector<uint8_t> pixels;
};
Result<Image> loadImage(Vfs& vfs, const std::string& path);              // png, jpg; HEIC jen na macOS (volitelny systemovy dekoder)
Status        savePng(Vfs& vfs, const std::string& path, const Image& image);   // 8 bitu; 16bitove PNG jde pres Python
}

// ithaca/io/layered_config.h - vychozi JSON v repu + uzivatelska vrstva + promenna prostredi <PREFIX>_<KEY>
namespace ithaca::io {
class LayeredConfig {
public:
    Status      load(Vfs& vfs, const std::string& default_file, const std::string& user_file, const std::string& env_prefix);
    std::string getString(const std::string& key, const std::string& fallback = {}) const;
    Status      setUser(const std::string& key, const std::string& value);  // zapis jen do uzivatelske vrstvy
};
}
```

**RT:** `IFileHandle::read` (poziční čtení) smí volat pracovní vlákno streamování, ne audio vlákno.
Nic z `io` není RT-bezpečné.

Čtení `.npy/.npz` a `.obj` do knihovny **nenavrhuji** v první verzi – používá ho jen editor a je
svázané s jeho typem sítě; zůstane ve vrstvě Loadery/Savery editoru (viz O5).

### 2.3 `ithaca::hooks` – kontrakty hook vrstvy

Popsáno v kap. 5.7 (snímek stavu, parametry, příkazy) a 7.1–7.3 (úlohy, zámky, služby). Čisté hlavičky;
z knihovny vkládají jen `core/result.h`, aby je mohl vložit engine, modul i stránka GUI.

### 2.4 `ithaca::view` – kontrakt kreslení a ovládání

Čisté hlavičky bez ImGui a SDL: `view/geometry.h`, `view/grid.h`, `view/spacing.h`, `view/style.h`
(role barev a písem), `view/input.h`, `view/canvas.h`, `view/ui.h`. Popsáno v kap. 5.
Odkud: `sdk/view/{canvas,spacing}.h`, `lib/ui/grid/grid.h`, role z `lib/ui/theme.h`.

### 2.5 Porty a adaptéry zvuku, MIDI, videa – kap. 4 a 8
### 2.6 `ithaca::tasks` a `ithaca::process` – kap. 7
### 2.7 `ithaca::render`, `ithaca::gui` – kap. 5 a 6.4
### 2.8 `ithaca::view3d` – kap. 6

### 2.9 `ithaca::testkit`

**Odkud:** `sdk/testkit/{mem_vfs,probe_canvas}.h` (`conformance.h` zůstává v legacy).
`testkit/mem_vfs.h` (`MemVfs::addFile`), `testkit/probe_canvas.h` (plátno, které zapisuje volání),
`testkit/recording_ui.h` (totéž pro `view::Ui`, se skriptovatelným vstupem: „klikni na widget `id`“),
`testkit/fake_renderer.h` (zapisuje nahrání textur a kreslení – testy průběžné aktualizace bez grafiky),
`testkit/doctest_main.h`. Díky tomu jdou stránky aplikací testovat **bez SDL a ImGui**.

---

## 3. Logger

**Odkud:** `sdk/util/log.{h,cpp}` (583 řádků), `lib/ui/log_subscriber.h`, `openAppLog` z `lib/util/config_dir.*`,
trojí kopie flush vlákna (`app/gui/main.cpp`, `app/cli/main.cpp`, `lib/tooling/ui/tool_app.cpp`).

### 3.1 Co se zachovává beze změny chování

Úrovně `Debug, Info, Warning, Error, Fatal, Off`; kanály s tečkovou hierarchií a pevnou tabulkou 32
kanálů čtenou bez zámku; formát řádku `[HH:MM:SS.mmm] [component] [SEVERITY]: message`; makra
`LOG_DEBUG/INFO/WARN/ERROR/FATAL`, `LOG_RT_DEBUG/INFO/WARN/ERROR`, `ITHACA_LOG_CHANNEL`; černá skříňka
posledních 512 záznamů pro zprávu o pádu; počítadlo zahozených RT zpráv.

### 3.2 Co se mění

```cpp
// ithaca/log/log.h
namespace ithaca::log {

enum class Severity : uint8_t { Debug, Info, Warning, Error, Fatal, Off };

struct LogEntry {                        // mena pro odberatele - BEZE ZMENY proti legacy
    uint64_t    timestamp_us;
    std::string topic;
    Severity    sev;
    std::string message;
};
const char* severity_to_string(Severity s);
bool        severity_from_string(const std::string& text, Severity& out);

class Logger {
public:
    Logger();                            // verejny konstruktor ZUSTAVA: testy si stavi vlastni instanci
    static Logger& instance();           // logger procesu (drive default_())

    // -- nastaveni (ne-RT) --
    void setMinSeverity(Severity s);
    void setChannelLevels(const std::string& spec);        // "sampler=debug,gui=off"
    void setConsole(bool enabled);
    Status openFile(const std::string& path, uint64_t rotate_bytes = 5u << 20);   // rotace na .1
    void closeFile();

    // -- zapis z beznych vlaken: mutex, printf styl --
    void log(const char* component, Severity s, const char* format, ...);

    // -- zapis z RT vlaken: RT-SAFE, bez alokace a zamku, VICE zapisovatelu --
    void logRT(const char* component, Severity s, const char* format, ...) noexcept;
    uint64_t rtDroppedCount() const noexcept;

    // -- vyprazdnovani RT fronty: jedno vlakno knihovny (drive 3x zkopirovane v aplikacich) --
    void startRtFlush(int period_ms = 10);
    void stopRtFlush();
    int  flushRtNow();                   // i vedle beziciho vlakna: ctenar fronty je serializovany zamkem

    // -- odberatele --
    using Subscriber   = std::function<void(const LogEntry&)>;
    using SubscriberId = uint32_t;
    SubscriberId addSubscriber(Subscriber fn);
    void         removeSubscriber(SubscriberId id);

    // -- cerna skrinka pro zpravu o padu: bez zamku a alokace --
    using BlackBoxSink = void (*)(const char* text, size_t len, void* user);
    void dumpBlackBox(BlackBoxSink sink, void* user) const noexcept;
};

} // namespace ithaca::log
```

**Více RT zapisovatelů místo SPSC.** Dnešní RT ring počítá s jediným zapisujícím vláknem. Ve sdílené
knihovně jich bude víc (výstup zvuku, nahrávání, druhá vrstva běhu v nástroji). Návrh: **ohraničená
bezzámková fronta MPSC se sekvenčním číslem ve slotu** (stejný Vyukovův vzor jako `midi::Queue`,
který už v legacy je a má test). 1024 slotů, zpráva 256 B, komponenta 32 B. Plná fronta = zpráva se
zahodí a započítá. Čte jediné flush vlákno. Zvažovanou alternativu „ring na vlákno“ nenavrhuji –
vyžaduje registraci vláken a slučování podle času, což je víc kódu i víc míst pro chybu.
Formátování (`vsnprintf` do slotu) zůstává na RT vlákně jako dnes; je bez alokace, ale není
formálně „wait-free“ – přijatelný a dnes ověřený kompromis.

**Odběratelé.** Dnes se volají pod zámkem a odběratel, který sám loguje, způsobí deadlock. Nově:
vláknově lokální příznak „jsem v odběrateli“ – vnořené logování se nedoručí odběratelům (jen do
souboru a konzole) a započítá se. `addSubscriber` vrací id pro odhlášení (dnes jen `clearSubscribers`).

**Stránka logu v GUI.** `log/log_ring.h` (dnes `gui::LogRingBuffer`) je obyčejný kruhový buffer
s mutexem bez závislosti na GUI: `LogRing ring(256); ring.attach(Logger::instance());` a widget
`ui.logView(ring)` ho jen čte (`snapshot()`).

**Výstup podprocesu** se do loggeru posílá po řádcích přes `process` (kanál `proc.<label>`), viz kap. 7.

**Přejmenování proti legacy** (jen tato; vše ostatní z `sdk/util/log.h` zůstává včetně `vlog`, `vlogRT`,
`setChannelLevel`, `clearChannelLevels`, `channelLevelsSpec`, `effectiveSeverity`, `channels`, `getMinSeverity`):

| Legacy | Knihovna | Proč |
|---|---|---|
| `Logger::default_()` | `Logger::instance()` | čitelnější jméno; makra se nemění, takže se to dotkne jen pár míst |
| `setOutputMode(console, file)` + `setLogFile` + `closeLogFile` | `setConsole`, `openFile` (s rotací), `closeFile` | rotace přechází z `openAppLog` do loggeru |
| `flushRTBuffer()` | `flushRtNow()` + `startRtFlush/stopRtFlush` | flush vlákno je nově v knihovně |
| `clearSubscribers()` | `removeSubscriber(id)` (+ `clearSubscribers()` zůstává pro testy) | odhlášení jednoho odběratele |
| `LogEntry` | beze změny | pole i typy zůstávají (`topic`, `sev`, `std::string`); odběratelé běží na flush vlákně, alokace tam nevadí |

Další pravidla (z kontroly legacy):
- **RT záznam jde do fronty vždy** a filtruje se až při vyprázdnění (kvůli černé skříňce a aby audio vlákno
  nehledalo v tabulce kanálů).
- **`logRT` smějí volat jen vlákna s real-time prioritou** (jednotky vláken). Zápis je bezzámkový (smyčka CAS),
  ne „wait-free“; zapisovatel s nízkou prioritou přerušený uprostřed zápisu by zdržel čtenáře.
- **Černá skříňka při pádu** připojí i záznamy, které ještě čekají ve frontě: obsluha pádu projde sloty mezi
  čtecí a zapisovací pozicí bez spotřebování; rozepsaný slot (podle sekvenčního čísla) přeskočí.

### 3.3 Makra

`LOG_INFO(channel, "fmt", ...)`, `LOG_RT_WARN(channel, "fmt", ...)` zůstávají (stovky použití v legacy).
Hák sampleru `EngineHooks::log(level, rt, component, text)` se napojí na `log("%s")` beze změny.

### 3.4 Soubor logu

```cpp
namespace ithaca::log {
struct AppLogOptions {
    std::string app;                     // slozka konfigurace ("ithaca-legacy")
    std::string program;                 // jmeno souboru logu: "sampler-extractor" -> sampler-extractor.log
    std::string log_dir;                 // prazdne = rozhodni podle poradi nize
};
// Poradi: options.log_dir -> parametr --log-dir (aplikace ho preda) -> promenna ITHACA_LOG_DIR
//         -> <config_dir>/logs. Wrapper nastavuje ITHACA_LOG_DIR=./logs.
Result<std::string> openAppLog(const AppLogOptions& options);    // vraci skutecnou cestu
}
```

Zpráva o pádu (`crash::install`) se zapisuje do téhož adresáře. Soubor logu se jmenuje podle **programu**,
ne podle aplikace: přehrávač a nástroj běží běžně současně a nesmějí si navzájem rotovat tentýž soubor.

---

## 4. Zvuk a MIDI

**Odkud:** porty `sdk/ports/audio/{audio_backend,audio_capture}.h`, `sdk/ports/midi/{midi_backend,midi_event,midi_parse,midi_queue}.h`;
adaptéry `lib/adapters/audio_miniaudio/*`, `lib/adapters/midi_rtmidi/*`.

### 4.1 Tři patra

```
  aplikace / Player (legacy)
        |  C++ port:  audio::IAudioBackend, audio::IAudioCapture, midi::IMidiBackend      (ithaca::*_port)
        v
  C++ obal adapteru:  audio::makeOutput(), audio::makeCapture(), midi::makeInput()         (ithaca::audio, ithaca::midi)
        |  jednoduche C rozhrani:  ithaca_audio_*, ithaca_midi_*                           (hw_audio.h, hw_midi.h)
        v
  miniaudio.h / RtMidi.cpp   (3rd-party, vklada jen jeden .cpp)
```

Spodní patro je záměrně ploché C: neprůhledný ukazatel, prosté struktury, funkce vracejí kód chyby,
žádné třídy, šablony ani `std::string`. Horní patro je malé C++ s RAII a porty, které `Player` už zná.

### 4.2 C rozhraní (dole)

```c
/* ithaca/audio/hw_audio.h - C11, zadne C++ */
typedef struct ithaca_audio_stream ithaca_audio_stream;      /* nepruhledne */

typedef struct ithaca_audio_spec {
    int  device_index;        /* -1 = vychozi zarizeni systemu */
    int  sample_rate;         /* 48000 */
    int  block_size;          /* 256 */
    int  channels;            /* vystup: 2 */
    int  exclusive;           /* WASAPI exclusive */
    int  variable_block;      /* predat blok, jaky da zarizeni */
    int  periods;             /* 0 = vychozi adapteru */
} ithaca_audio_spec;

typedef struct ithaca_audio_device_info {
    int  index;  int is_default;  int sample_rate;  int period_frames;  int periods;  int exclusive;
    char name[128];  char backend[32];
} ithaca_audio_device_info;

/* RT-SAFE na strane volaneho: bezi na audio vlakne, nesmi blokovat */
typedef void (*ithaca_audio_render_fn)(void* user, float* interleaved, uint32_t frames);
typedef void (*ithaca_audio_capture_fn)(void* user, const float* interleaved, uint32_t frames, int channels);

int  ithaca_audio_list_outputs(ithaca_audio_device_info* out, int capacity, int* count);
int  ithaca_audio_list_inputs (ithaca_audio_device_info* out, int capacity, int* count);
int  ithaca_audio_open_output (const ithaca_audio_spec* spec, ithaca_audio_render_fn fn, void* user, ithaca_audio_stream** out);
int  ithaca_audio_open_input  (const ithaca_audio_spec* spec, ithaca_audio_capture_fn fn, void* user, ithaca_audio_stream** out);
int  ithaca_audio_start(ithaca_audio_stream* s);
int  ithaca_audio_stop (ithaca_audio_stream* s);              /* vraci az po dobehu posledniho callbacku */
void ithaca_audio_close(ithaca_audio_stream* s);
int  ithaca_audio_info (const ithaca_audio_stream* s, ithaca_audio_device_info* out);
const char* ithaca_audio_error_text(int code);                /* staticky anglicky text */
```

```c
/* ithaca/midi/hw_midi.h */
typedef struct ithaca_midi_in ithaca_midi_in;
/* vlakno adapteru, nesmi blokovat; delta_s = cas od predchozi zpravy */
typedef void (*ithaca_midi_in_fn)(void* user, const uint8_t* bytes, size_t count, double delta_s);

/* VSECHNA jmena jednim volanim (klient ovladace se stavi jednou); jmena oddelena '\0', seznam konci "\0\0". */
/* Draha operace: volat na zadost (RESCAN), ne kazdy snimek. */
int  ithaca_midi_in_list (char* names, size_t capacity, int* count);    /* surova jmena ovladace */
int  ithaca_midi_in_open (int index, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out);
int  ithaca_midi_in_open_virtual(const char* name, ithaca_midi_in_fn fn, void* user, ithaca_midi_in** out);  /* jen macOS */
void ithaca_midi_in_close(ithaca_midi_in* m);                           /* BLOKUJE, ovladac muze zdrzet o sekundy */
```

### 4.3 C++ porty a obal (nahoře)

Porty se přebírají **doslova** – jména typů, vnořený výčet i pořadí polí (legacy na nich má agregátní
inicializaci a stovky použití). Úplné znění je v hlavičkách; zde jen to, co se proti legacy mění nebo doplňuje.

```cpp
// ithaca/audio/audio_backend.h - port vystupu
namespace ithaca::audio {

struct AudioSpec {
    std::string device_name;             // NOVE: prazdne = vychozi zarizeni; uklada se JMENO, ne index
    int  sample_rate = 48000, block_size = 256;
    bool exclusive = false, variable_block = false;
    int  periods = 0;
};
struct DeviceInfo { std::string name, backend; bool is_default = false;
                    int sample_rate = 0, period_frames = 0, periods = 0; bool exclusive = false; float bufferMs() const; };

struct IAudioCallback {                  // RT-SAFE: zadne zamky, alokace ani I/O
    virtual ~IAudioCallback() = default;
    virtual void render(float* interleaved_stereo, uint32_t frames) noexcept = 0;
};

struct IAudioBackend {
    virtual ~IAudioBackend() = default;
    // NOVE: vycet vystupu. Draha operace (ovladac), muze kratce zdrzet bezici proud:
    // volat jen na zadost uzivatele (RESCAN) nebo pri startu, NIKDY kazdy snimek.
    virtual bool listDevices(std::vector<DeviceInfo>& out, std::string* err) = 0;
    virtual bool start(const AudioSpec& spec, IAudioCallback& source) = 0;   // lisi-li se spec, zarizeni se zavre a otevre znovu
    virtual void stop() = 0;             // vraci az po dobehu posledniho render()
    virtual bool running() const = 0;
    virtual std::string deviceName() const = 0;   // zustava; plati i po stop() (posledni otevrene zarizeni)
    virtual DeviceInfo info() const = 0;          // prazdne, kdyz zarizeni nebezi
};
std::unique_ptr<IAudioBackend> makeOutput();     // ithaca/audio/audio_factory.h, cil ithaca::audio
}

// ithaca/audio/audio_capture.h - port nahravani (beze zmeny proti legacy, jen tovarna navic)
namespace ithaca::audio {
struct CaptureDevice { int index = -1; std::string name; bool is_default = false; };
struct CaptureSpec   { int device = -1; int sample_rate = 48000; int channels = 1; };
struct ICaptureSink  { virtual void captured(const float* interleaved, uint32_t frames, int channels) noexcept = 0; };   // RT-SAFE
struct IAudioCapture {
    virtual bool listDevices(std::vector<CaptureDevice>& out, std::string* err) = 0;
    virtual bool start(const CaptureSpec& spec, ICaptureSink& sink, std::string* err) = 0;
    virtual void stop() = 0;
    virtual bool running() const = 0;
};
std::unique_ptr<IAudioCapture> makeCapture();    // nahrada primeho vkladani adapteru ve vpiano-extractoru
}
```

```cpp
// ithaca/midi/* - port a obecne MIDI (hlavickove, bez RtMidi); prevzato doslova
namespace ithaca::midi {
struct Event {
    enum Type : uint8_t { NoteOn, NoteOff, Sustain, AllNotesOff, ControlChange, PitchBend, ChannelPressure, PolyPressure };
    Type type; uint8_t data1, data2, channel; uint32_t frame; uint64_t t_us;     // poradi poli se NEMENI
};
bool parse(const uint8_t* bytes, size_t n, Event& out) noexcept;        // RT-SAFE
bool maskAccepts(uint16_t mask, uint8_t channel) noexcept;              // RT-SAFE
class Queue { bool push(const Event&) noexcept; bool pop(Event&) noexcept; };   // MPSC, 1024, RT-SAFE

// Jmena portu: presunuto z adapteru, aby test nemusel linkovat RtMidi.
std::vector<std::string> uniqueNames(const std::vector<std::string>& raw);     // duplicity " #2"
int findPort(const std::vector<std::string>& ports, const std::string& name);  // PRESNA shoda

struct IMidiSink   { virtual void onMidi(const uint8_t* bytes, size_t n, double delta_s) = 0; };
struct IMidiBackend { ports(), open(name, sink), openVirtual(name, sink), close(), isOpen(), portName() };
std::unique_ptr<IMidiBackend> makeInput();       // cil ithaca::midi
}
```

### 4.4 Životní cyklus a záruky

`Closed → open → Stopped → start → Running → stop → Stopped → close → Closed`. Změna bloku nebo zařízení:
`stop()` → `start(nový spec)`; obal uvnitř `start()` proud zavře a otevře znovu (C vrstva bere `spec` při
`open`). Na tom stojí `Player::setAudioBlockSize`.

Záruky, které musí adaptér i jeho test držet:

1. `stop()` vrací **až po doběhu** posledního `render` (`setAudioBlockSize`, `shutdown`, `waitBlocks`).
2. **Žádný mezibuffer v obalu.** Pevný blok zajišťuje miniaudio samo (`periodSizeInFrames`,
   `noFixedSizedCallback` jen při `variable_block`). C vrstva i C++ obal jen přepošlou ukazatel – žádná
   kopie, fronta ani zámek. Navíc jsou dvě nepřímá volání, nic dalšího.
3. `variable_block` a `periods` zůstávají (měření latence).
4. **Výčet zařízení není levný.** `listDevices`, `ports()` se nevolají každý snímek; aplikace si výsledek
   drží a obnovuje ho na žádost (u MIDI to dnes byla nejdražší operace GUI). C vrstva MIDI proto vrací
   všechna jména jedním voláním (`ithaca_midi_in_list`), aby se klient ovladače stavěl jednou.
5. Zařízení se vybírá a ukládá **jménem** (indexy se po připojení zařízení mění); přesná shoda jména,
   žádný podřetězec – u zvuku i MIDI.
6. `IMidiBackend::close()` je blokující; knihovna neslibuje rychlost (přepnutí portu si aplikace dá na úlohu).
7. Callbacky běží na vlákně adaptéru; knihovna v nich nealokuje a neloguje jinak než `LOG_RT_*`.
   `setupAudioThreadOnce` volá jen aplikace (`Player::render`), knihovna ho sama nevolá.
8. Adaptéry vlastní aplikace (`unique_ptr` z továren); pořadí zániku „přehrávač před porty“ je věc aplikace.

Testy bez zařízení: seznam zařízení nespadne, otevření neexistujícího zařízení nebo portu vrátí chybu,
`stop()` na nespuštěném proudu je bezpečný, `start` s jiným blokem po `stop`, `Queue`, `parse`, `maskAccepts`
(přenesené `test_midi_queue`, `test_midi_channel`). MIDI výstup dnes není a nenavrhuje se.

---

## 5. GUI

**Odkud:** `lib/ui/{window,theme,embedded_fonts,brush,motion,pace,frame_stats,canvas_imgui,widgets,layout,icons}.*`,
`lib/ui/grid/grid.h`, `lib/tooling/ui/{tool_app,tool_controls,tool_widgets}.*` (bez `midiBar`),
`sdk/view/*`; z avatara obecné kusy `gui_projekt.cpp` (`FolderBrowser`, `segRow`, `pagerRow`, `dim`, modální
dialogy) a `gui_image.*`. V legacy zůstává: tabulka textů, logo, `key_plot`, `keyStrip`, `dynamicsBar`,
`layerColor`, ikony Piano/Sample, úvodní obrazovka.

### 5.1 Model

- **Okamžitý režim** (immediate mode) jako dnes, ale za abstraktním rozhraním `view::Ui`. Stránka dostane
  `Ui&`, každý snímek popíše, co má být vidět, a z návratových hodnot pozná, co uživatel udělal.
- Tři implementace `Ui`: nad ImGui (`ithaca::gui`), zapisující (`testkit::RecordingUi`) a headless nad
  ImGui bez okna (kap. 5.9).
- **Kreslení vlastního obsahu jen přes `view::Canvas`.** Žádný `ImDrawList`.
- Identita widgetu je řetězec `id` (stabilní, anglicky); popisek je zvlášť a překládá se.
- Rozmístění: buď **explicitní obdélník** z mřížky (`ui.place(box)`), nebo **tok** uvnitř panelu
  (řádky shora dolů, `sameLine()`).

Aplikace vkládá: stránky `<ithaca/view/ui.h>`, `main.cpp` navíc `<ithaca/gui/app.h>`.

### 5.2 Aplikace, okno, smyčka

```cpp
// ithaca/gui/app.h
namespace ithaca::gui {

struct AppSpec {
    std::string program;                 // "vpiano-studio" (log, zprava o padu, slozka konfigurace)
    std::string title;
    int  width = 1680, height = 980, min_width = 1024, min_height = 640;
    bool resizable = true, fullscreen = false;
    int  swap_interval = 1;
    bool headless = false;               // bez okna (testy)
};

class IApp {                             // hooky aplikace: jedine misto, kde knihovna vola aplikaci
public:
    virtual ~IApp() = default;
    virtual Status onStart(AppServices& services) { return {}; }
    virtual void   onFrameBegin(FrameInfo& frame) {}       // "jednou za snimek": jobs.pump(), nove verze stavu sluzeb, odlozene upravy
    virtual void   draw(view::Ui& ui) = 0;                  // cely snimek
    virtual void   onDrop(const std::vector<std::string>& paths) {}   // soubory pretazene na okno (UTF-8)
    virtual bool   allowClose() { return true; }           // "smim zavrit okno?" (neulozena prace, bezici uloha)
    virtual bool   quitRequested() const { return false; }
    virtual void   onShutdown() {}
};

// Udela: log do souboru, zprava o padu, okno, tema a pisma, flush RT logu, smycka snimku, cisty konec.
int runApp(const AppSpec& spec, const std::function<std::unique_ptr<IApp>()>& make, int argc, char** argv);

class AppServices {                      // co aplikace smi chtit po okne (misto SDL_* volani)
public:
    virtual void setTitle(const std::string& title) = 0;
    virtual void requestQuit() = 0;
    virtual Status openUrl(const std::string& url) = 0;
    virtual Status revealInFileManager(const std::string& path) = 0;     // Finder / Explorer, bez shellu
    virtual void setClipboardText(const std::string& text) = 0;
    virtual Dialogs& dialogs() = 0;                                       // kap. 5.6
    virtual Images&  images() = 0;                                        // kap. 5.5
    virtual void defer(std::function<void()> fn) = 0;                    // provede se na zacatku dalsiho snimku
    virtual void setFramePacing(const FramePacing& pacing) = 0;          // tempo snimku (drive PaceControl)
    virtual FrameStats frameStats() const = 0;                           // zmereny cas CPU a prezentace snimku (regulator zare)
    virtual view::Vec  displayUsableSize() const = 0;                    // pouzitelna plocha displeje
    virtual void       setWindowSize(int width, int height) = 0;
    virtual Status saveScreenshot(const std::string& path) = 0;          // PNG
};

} // namespace ithaca::gui
```

- Vstupní bod: `ITHACA_APP_MAIN(spec, MyApp)` schová `SDL_main` / `SDL_SetMainReady` (dnes v každém `main.cpp`).
- Zachovává se snímek okna z prostředí (`ITHACA_SCREENSHOT`, `ITHACA_SCREENSHOT_FRAME`) – editor i legacy
  na něm staví ověřování; výstup nově PNG. Přibývá `ITHACA_QUIT_FRAME` (náhrada roztroušených `FITLAB_QUIT_FRAME`).
- Umístění okna včetně ořezu mimo odpojené monitory se přebírá z `window.cpp`.
- Jedno okno na proces. Více oken nenavrhuji (nikdo je nepotřebuje).
  *Doplnění po M7:* pro vložení rozhraní do cizího nativního okna (DAW pluginy AUv3 / AU / VST3)
  přibyl cíl `ithaca::gui_embedded` (`ithaca/gui/embedded_view.h`, bez SDL3 a OpenGL: Metal na
  macOS s `-fapplication-extension`, Win32 + Direct3D 11 na Windows) nad sdíleným jádrem
  `ithaca::gui_core` s izolovaným stavem na každou instanci (více otevřených editorů v jednom
  procesu se navzájem neovlivňuje). Křížový překlad Windows cílů z macOS zajišťuje
  `./ithaca-lib-run.sh cross-windows` s toolchainem `cmake/toolchains/mingw-w64-x86_64.cmake` a
  přenosným generováním písem přes `cmake/RunFontEmbed.cmake`. Podrobnosti: [`api/gui.md`](api/gui.md).

### 5.3 Témata, písma, texty

```cpp
// ithaca/view/style.h - ROLE, ne hodnoty (stranka se sama prizpusobi motivu)
namespace ithaca::view {
enum class Ink  : uint8_t { Text, TextDim, Label, Hint, Line, LineSoft, Trough, Fill, Panel, Empty, Selected,
                            Aqua, Cerulean, Apricot, Lavender, Sage, Butter, Rose, Sunset, Warn, Error };
enum class Font : uint8_t { Label, Small, Body, Number, Mono, Title, Big, Brand };
struct FontSpec { Font role = Font::Label; float scale = 1.f; };   // role + nasobitel velikosti (plati i pro textWidth)
struct Rgba  { float r, g, b, a; };      // barva z DAT (vrstva, chyba bodu, segment), ne pro vzhled ovladacu
struct Paint {                           // bud role z motivu, nebo barva z dat - plati pro VSECHNY tvary, text i znacky
    Ink ink = Ink::Text;  float alpha = 1.f;
    bool from_data = false;  Rgba color{};
    static Paint data(Rgba c) { Paint p; p.from_data = true; p.color = c; return p; }
};
}

// ithaca/gui/theme.h
namespace ithaca::gui {
enum class ThemeId : uint8_t { N1, M1, S1, M2, M3, M4 };
void        setTheme(ThemeId id);
ThemeId     currentTheme();
bool        isDarkTheme();
const char* themeKey(ThemeId id);  ThemeId themeFromKey(const std::string& key);
void        setUiScale(float scale);     // meritko rozhrani (drive S(px)); vychozi podle DPI
}
```

- Písma (Inter, Barlow Condensed, JetBrains Mono) se zabudují do binárky funkcí CMake `ithaca_embed_fonts`
  (nástroj `binary_to_compressed_c` z ImGui). Aplikace volí jen roli `Font`.
- Texty: `util/i18n.h` (`Lang { En, Cz }`, `setLang`, `tr(en)`, `addTable(rows, count)`, `addScoped(scope, en, cz)`).
  Klíč je anglický text. Tabulky dodává aplikace; knihovna nese jen texty vlastních widgetů (dialogy, předvolby).
- Štětec (`brush.h`: měkké plochy, svit, zrno) zůstává vnitřní součástí implementace témat a efektů plátna (kap. 5.5).

### 5.4 Sada widgetů (`view::Ui`)

Seznam vychází z inventury dnešních volání (legacy + editor: 136 různých funkcí `ImGui::` a asi 15 druhů
kreslení přes `ImDrawList`, nejčastěji `SameLine`, `Text*`, `Button`, tabulky, `InvisibleButton` + vlastní kreslení) a
z vlastních widgetů v `widgets.h`, `tool_controls.h`, `tool_widgets.h`. **Celkem asi 80 funkcí v 9 skupinách.**

| Skupina | Funkce `Ui` | Náhrada za |
|---|---|---|
| **Rozvržení** | `area()`, `place(box)`, `cursor()/setCursor(pos)` (poloha toku – míchání toku a přesného umístění), `sameLine(gap)`, `spacing(h)`, `indent()/unindent()`, `setNextWidth(w)`, `available()`, `textWidth(text, font)`, `lineHeight(font)`, `beginGroup()/endGroup()`, `pushId()/popId()`, `pushTextScope(scope)/popTextScope()` (texty modulu platí jen na jeho stránkách), `focusNext()`, `beginDisabled()/endDisabled()`, `beginLocked(lock)/endLocked()` (zámek skupiny ovladačů s důvodem v tooltipu, kap. 7.2) | `SameLine`, `Dummy`, `Get/SetCursor*`, `GetContentRegionAvail`, `CalcTextSize`, `BeginGroup`, `PushID`, `BeginDisabled`, `SetKeyboardFocusHere` |
| **Kontejnery** | `beginPanel(id, box, PanelStyle)`/`endPanel()`, `beginCard(id, box, title)`/`endCard()`, `beginScroll(id, box)`/`endScroll()`, `scrollY()/setScrollY()`, `beginPopup(id)`/`endPopup()`, `openPopup(id)`, `closePopup()`, `beginModal(id, title, ModalOptions)`/`endModal()` (Esc/Enter, ztmavení pozadí), `menuItem()` | `Begin/BeginChild`, `panelBegin`, `card`, `BeginPopup*`, `dim()` |
| **Text** | `text()`, `textInk(ink, …)`, `textFont(font, …)`, `textWrapped()`, `textFit(text, max_w)` (tři tečky + tooltip), `eyebrow()` (nadpis skupiny), `hint()`, `bullet()`, `separator()`, `separatorText()`, `hairline()`, `tooltip()`, `brand()` | `Text*`, `TextColored`, `Eyebrow`, `fittedText`, `HairlineH`, `SetTooltip` |
| **Tlačítka a volby** | `button()`, `smallButton()`, `arrowButton(dir)`, `iconButton(icon)`, `toggle()` (`TextToggle`), `checkbox()`, `radio()`, `chipRow()` (jedna z N), `chipRowMask()` (více z N), `tabBar()`, `segmented()` (`segRow`), `stepTabs()` (kroky workflow), `pager()` | `Button`, `SmallButton`, `ArrowButton`, `toggle`, `Checkbox`, `RadioButton`, `chipRow*`, `tabBar`, `BeginTabBar` |
| **Hodnoty** | `sliderFloat()`, `sliderInt()`, `paramSlider(spec, value)` (jemný krok se Shift, dvojklik = výchozí; `ToneSlider`), `inputText(…, hint)`, `inputTextMultiline()`, `inputInt()`, `inputFloat()`, `combo()`, `progressBar()`, `lamp()`, `meter()` (`softBar`), `valueField()` (`invField`, `cell`) | `Slider*`, `Input*`, `Combo`, `ProgressBar`, `lamp`, `softBar`, `invField` |
| **Seznamy a tabulky** | `beginTable(id, columns, TableOptions)`, `tableColumn(label, width)`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()` (zamrzlá hlavička, rolování), `selectable()`, `itemRow()`, `listClip(count, row_h)` (kreslí jen viditelné řádky), `logView(ring)` | `BeginTable…`, `Selectable`, `itemRow`, `Columns` |
| **Plátno a grafy** | `canvas(id, box) → Canvas&`, `backgroundCanvas() → Canvas&` (vrstva za všemi widgety – vlna na pozadí), `sparkline()`, grafy přes `Canvas::plotFrame/plotCurve/plotLabel` | `wdg::canvas`, `ImDrawList`, `GetBackgroundDrawList`, `sparkline`, `plot*` |
| **Obrázky** | `image(handle, box, ImageFit)`, `imageButton()` | `ImGui::Image`, `AddImage` |
| **Hotové celky** | `prefsSwitch()` (jazyk, motiv), `folderBrowser(state, box, describe)` (prohlížeč složek v okně; zpětné volání `describe` dodá k položce odznak, podtitul, zákaz s důvodem a náhled), `statusBar(text, kind)`, `paramPanel(params, box, options)` (kap. 5.7), `jobList(jobs, count, box)` (seznam běžících a čekajících úloh: průběh, Zrušit, log), `jobBadge()` (počet úloh do stavového řádku), `serviceControls(status)` (Start / Pauza / Pokračovat / Stop + stav) | `prefsSwitch`, `FolderBrowser`, stavový řádek |

`ButtonStyle` nese roli barvy (`Ink`) a velikost – korálové varování nebo zvýrazněná akce bez přístupu ke
stylu ImGui. Stav widgetu vrací hodnota, ne dotazy na „poslední prvek“:

```cpp
// ithaca/view/ui.h
namespace ithaca::view {

struct Response {                        // co se s widgetem v tomto snimku stalo
    bool clicked = false, changed = false, hovered = false, active = false;
    bool activated = false, deactivated = false, double_clicked = false;
    bool secondary_clicked = false;      // pravy klik na widget (napr. uceni CC na posuvniku)
    bool edited = false;                 // uprava dokoncena A hodnota se zmenila (potvrzeni textu)
    explicit operator bool() const { return clicked || changed; }
};

struct SliderSpec { float min = 0, max = 1, def = 0; const char* format = "%.2f"; bool logarithmic = false; };

class Ui {
public:
    virtual ~Ui() = default;
    // -- prostredi --
    virtual Box    area() const = 0;                         // cela plocha okna v logickych bodech
    virtual float  scale() const = 0;
    virtual double time() const = 0;
    virtual const Input& input() const = 0;                  // kap. 5.8
    // -- rozvrzeni --
    virtual void place(Box box) = 0;                          // dalsi widget pujde presne sem
    virtual void sameLine(float gap = -1.f) = 0;
    // -- ukazka widgetu --
    virtual Response button(const char* id, const char* label, ButtonStyle style = {}) = 0;
    virtual Response toggle(const char* id, const char* label, bool& value) = 0;
    virtual Response sliderFloat(const char* id, const char* label, float& value, const SliderSpec& spec) = 0;
    virtual Response inputText(const char* id, std::string& value, const char* hint = nullptr) = 0;
    virtual Response combo(const char* id, int& index, const char* const* items, int count) = 0;
    virtual bool     beginPanel(const char* id, Box box, PanelStyle style = {}) = 0;
    virtual void     endPanel() = 0;
    virtual Canvas&  canvas(const char* id, Box box) = 0;     // plati do konce snimku
    virtual void     image(ImageId image, Box box, ImageFit fit = ImageFit::Contain) = 0;
    // ... dalsi podle tabulky vyse
};

} // namespace ithaca::view
```

Postup při chybějícím widgetu: aplikace **neobchází** knihovnu, ale zapíše požadavek do orchestrátoru
(`api-items`, úsek `lib`) a widget se doplní do `Ui`. Úniková cesta k ImGui záměrně není.

### 5.5 Mřížka, plátno, obrázky

**Geometrie** – dnes existují tři typy obdélníku (`view::Box` x/y/w/h, `ui::grid::Box` x0/y0/x1/y1,
`gui::Rect`). Návrh: **jeden** `view::Box { x, y, w, h }` a `view::Vec { x, y }` v `view/geometry.h`.

**Mřížka** (`view/grid.h`, převzato z `lib/ui/grid/grid.h` včetně testu `test_ui_grid`): čistá geometrie.

```cpp
using namespace ithaca::view::grid;
Layout page(ui.area(), Layout::equal(12), {px(40), fr(1), px(120), px(28)}, 12.f);   // 12 sloupcu, 4 radky
Box header   = page.cell(0, 0, 12);
Box left     = page.cell(0, 1, 3);
Box center   = page.cell(3, 1, 6);
Box right    = page.cell(9, 1, 3);
Box timeline = page.cell(3, 2, 6);
```

Pojmenované oblasti a úprava rozvržení uživatelem (požadavek editoru): `view::grid::NamedLayout` –
popis oblastí a stop jako data (`{"columns":[…],"rows":[…],"areas":{"left":[0,1,3,1],…}}`), načítaný
a ukládaný přes `io` do předvoleb; táhla mezi panely mění váhy stop. `Dims` dotykového panelu legacy
se nepřenáší (profil `compact` odpadl); hodnoty stop dodává aplikace.

**Plátno** – rozšíření `sdk/view/canvas.h`. Protože aplikace už nemají `ImDrawList`, musí plátno pokrýt
vše, co dnes kreslí přímo (`AddText` 96×, `AddRectFilled` 80×, `AddLine` 63×, `AddCircle*`, `AddPolyline`,
`AddImage`, `PushClipRect`, `AddTriangleFilled`, `AddBezierQuadratic`, `PathArcTo`, `AddRectFilledMultiColor`):

```cpp
// ithaca/view/canvas.h
namespace ithaca::view {

struct Pointer {                         // stav ukazatele vuci JEDNE oblasti platna
    bool hovered = false, pressed = false, released = false, clicked = false, double_clicked = false;
    bool dragging = false, drag_started = false, drag_ended = false;
    Vec  pos, drag_start, drag_delta;    // v pixelech platna
    float wheel = 0.f;
    int  button = 0;                     // 0 leve, 1 prave, 2 prostredni
};

class Canvas {
public:
    virtual ~Canvas() = default;
    // -- plocha a prostredi --
    virtual Box    area() const = 0;
    virtual double time() const = 0;
    virtual float  scale() const = 0;
    // -- tvary (beze zmeny): line, polyline, fill (konvexni), rect, frame, disc --
    virtual void line(Vec a, Vec b, Paint p, float width = 1.f) = 0;
    virtual void rect(Box b, Paint p, float radius = 0.f) = 0;
    // -- NOVE tvary --
    virtual void circle(Vec center, float radius, Paint p, float width = 1.f) = 0;
    virtual void triangle(Vec a, Vec b, Vec c, Paint p) = 0;
    virtual void bezier(Vec a, Vec control, Vec b, Paint p, float width = 1.f) = 0;             // kvadraticka
    virtual void bezierCubic(Vec a, Vec c1, Vec c2, Vec b, Paint p, float width = 1.f) = 0;
    virtual void arc(Vec center, float radius, float a0, float a1, Paint p, float width = 1.f) = 0;
    virtual void gradient(Box b, Paint top_left, Paint top_right, Paint bottom_right, Paint bottom_left) = 0;
    // -- NOVE davkove kresleni: jedno volani misto tisicu (rozbalena sit UV, prubeh nahravky, vlna na pozadi) --
    virtual void lines(const Vec* points, int segment_count, Paint p, float width = 1.f) = 0;       // 2 body na usecku
    virtual void mesh(const Vec* points, const Rgba* colors, int point_count, const uint32_t* triangles, int triangle_count) = 0;   // barva ve vrcholu
    virtual void image(ImageId image, Box dst, Box src_uv = {0, 0, 1, 1}, float alpha = 1.f, float radius = 0.f) = 0;   // i zaobleny
    virtual void imageTiled(ImageId image, Box dst, float tile_px, float alpha = 1.f, float radius = 0.f) = 0;         // opakovana textura
    virtual void pushClip(Box b) = 0;
    virtual void popClip() = 0;
    // -- efekty motivu (drive wdg::Brush) --
    virtual void glow(Box b, Paint p, float radius) = 0;
    virtual void shadow(Box b, float radius) = 0;
    virtual void grain(Box b, float radius, float strength) = 0;           // zrno papiru (textura stetce je vnitrni)
    virtual void paper(Box b, float alpha, float drift) = 0;               // skvrny platna
    // -- text: text, textWidth, lineHeight, label, textFit; pismo se zadava jako FontSpec (role + velikost) --
    // -- hotove prvky: plotFrame, plotRadius, inner, panel --
    // -- vstup --
    virtual Pointer pointer(Box b, const char* id) = 0;       // NOVE: plny stav ukazatele v oblasti
    virtual bool tapped(Box b, const char* id) = 0;           // zachovano (moduly ho pouzivaji)
    virtual bool dragged(Box b, const char* id, Vec& pos) = 0;
};

} // namespace ithaca::view
```

Barvu z dat nese `Paint::data(rgba)`, takže ji umí každý tvar, text i značka (zvláštní `rectColor` odpadl).
`Pointer::button` rozlišuje levé, pravé a prostřední tlačítko. `compact()` z kontraktu mizí.
`testkit::ProbeCanvas` implementuje všechny nové metody, jinak by se testy shody modulů nepřeložily. Moduly (`vpiano_views`, `vepiano_views`, `voiki_views`) dál vkládají jen
`<ithaca/view/canvas.h>` a přeloží se bez GUI.

**Obrázky a textury.** Aplikace nikdy nevidí id textury OpenGL:

```cpp
// ithaca/view/geometry.h
struct ImageId { uint32_t value = 0; bool valid() const { return value != 0; } };

// ithaca/gui/images.h
class Images {
public:
    virtual Result<ImageId> load(const std::string& path) = 0;            // png, jpg -> textura
    virtual Result<ImageId> create(const io::Image& image) = 0;
    virtual Status          update(ImageId id, const io::Image& image) = 0;   // snimek videa, zivy nahled
    virtual void            release(ImageId id) = 0;
    virtual Vec             size(ImageId id) const = 0;
};
```

Pro časovou osu editoru (1 372 náhledů) přibude `ImageCache` s omezením paměti a líným načítáním
(dekódování na pracovním vlákně, nahrání textury na vlákně GUI).

**Průběžná aktualizace z jiného vlákna** (požadavek č. 36: plátno UV i textura na modelu se obnovují
samy). Grafický kontext patří vláknu GUI, proto služba texturu nikdy nenahrává sama – jen **odevzdá data**:

```cpp
// ithaca/gui/images.h - pokracovani
struct PixelRect { int x = 0, y = 0, width = 0, height = 0; };

class Images {
public:
    // ... load, create, update, release, size (jen vlakno GUI)

    // LIBOVOLNE VLAKNO, neblokuje: zaradi aktualizaci; data se nekopiruji (sdileny ukazatel).
    virtual void postUpdate(ImageId id, std::shared_ptr<const io::Image> full_image) = 0;
    virtual void postRegion(ImageId id, PixelRect region, std::shared_ptr<const io::Image> part) = 0;
    virtual uint64_t version(ImageId id) const = 0;          // roste s kazdym provedenym nahranim

    virtual void setUploadBudget(int max_megabytes_per_frame, float max_ms_per_frame) = 0;   // vychozi 8 MB / 4 ms
};
```

Jak to pracuje (uvnitř `gui`, na začátku každého snímku):
1. vybere frontu čekajících aktualizací; pro jeden obrázek **novější celá aktualizace ruší starší čekající**
   (služba smí publikovat rychleji, než se kreslí), oblasti se řadí za sebou (bez slučování; celá aktualizace ruší i čekající oblasti);
2. nahraje, co se vejde do rozpočtu snímku (velikost a čas); zbytek počká na další snímek – kreslení se
   nezadrhne ani u plátna 4096×4096 (64 MB RGBA se rozloží do několika snímků po pruzích);
3. do nahrání se kreslí předchozí obsah (žádné bliknutí, žádný prázdný snímek); změna rozměru vytvoří
   novou texturu pod stejným `ImageId`.

Protože 2D plátno (`ui.image`, `Canvas::image`) i 3D viewport (`MeshStyle::texture`) drží **totéž
`ImageId`**, jedna aktualizace se projeví na obou místech bez dalšího kódu a bez tlačítka Obnovit.
Stejná cesta slouží snímkům videa a živým náhledům. Bez okna se logika fronty, slučování a rozpočtu
testuje proti `testkit::FakeRenderer`.

### 5.6 Dialogy

```cpp
// ithaca/gui/dialogs.h - asynchronni systemove dialogy; vysledek si stranka vyzvedne jednou
struct FileFilter { std::string name, pattern; };            // "WAV recordings", "wav;wave"
using DialogId = uint32_t;
class Dialogs {
public:
    virtual DialogId openFile(const std::vector<FileFilter>& filters, const std::string& start_dir, bool many) = 0;
    virtual DialogId openFolder(const std::string& start_dir) = 0;
    virtual DialogId saveFile(const std::vector<FileFilter>& filters, const std::string& start_path) = 0;
    // true prave jednou; prazdny seznam = uzivatel zrusil
    virtual bool take(DialogId id, std::vector<std::string>& paths) = 0;
};
```

Nahrazuje `FolderPicker`, `FilePicker` (dnes berou `SDL_Window*`). Dialogy uvnitř okna (potvrzení,
zpráva, prohlížeč složek) jsou widgety `beginModal` a `folderBrowser`.

### 5.7 Hook layer – jak se GUI potkává s enginem a se službami

Dnešní stav v legacy je dotazovací a funguje (GUI se ptá jednou za snímek, audio vlákno GUI nikdy
nevolá), ale GUI dostává **holé ukazatele dovnitř běžícího enginu**. V editoru je to horší: panel sám
spouští podprocesy. Knihovna dodá **obecný mechanismus** (žádné hudební ani avataří typy); konkrétní
fasády (`PlayerHooks`, hooky kroku editoru) napíše každá aplikace ve své hook vrstvě.

**Celá hook vrstva knihovny** (`ithaca/hooks/*.h`, čisté hlavičky) – pět rozhraní a tři datové struktury:

| Co | K čemu | Kdo ho používá |
|---|---|---|
| `ISnapshotSource<State>` | stav na požádání: zdroj zkopíruje stav do připravené struktury (bez alokace) | real-time engine (`PlayerHooks`) |
| `IStateStream<State>` | proud stavů: poslední publikovaný neměnný snímek + číslo verze | služby (kap. 7.3) |
| `ICommandQueue<Command>` | typované příkazy dovnitř služby za běhu | služby |
| `IServiceControl` | start, pauza, pokračování, stop, stav služby | služby |
| `IParamSet` | parametry podle stálého id; z něj umí knihovna vykreslit panel | enginy, efekty, služby s amplitudami |
| `Progress`, `JobInfo`, `LockInfo` | data o úlohách pro seznam úloh a zamykání ovladačů (kap. 7.1, 7.2) | správce úloh → GUI |

Nic dalšího v `hooks` není. Obecná struktura příkazu, obecný „zdroj výsledku“ ani sběrnice událostí se
nenavrhují: výsledky úloh doručuje správce úloh (`JobInfo` + `on_done`), příkazy jsou buď typované pro
službu (`ICommandQueue`), nebo **obyčejné typované metody fasády aplikace**.

```cpp
namespace ithaca::hooks {

template <class State>
class ISnapshotSource {                  // GUI vlakno, jednou za snimek; kratke, bez cekani a bez alokace
public:
    virtual ~ISnapshotSource() = default;
    virtual void snapshot(State& out) const = 0;
};

template <class State>
class IStateStream {                     // nemenny snimek; cteni z GUI vlakna je bezpecne
public:
    virtual ~IStateStream() = default;
    virtual std::shared_ptr<const State> latest() const = 0;
    virtual uint64_t version() const = 0;                    // "zmenilo se neco od minuleho snimku?"
};

template <class Command>
class ICommandQueue {                    // prikazy DOVNITR za behu; neblokuje
public:
    virtual ~ICommandQueue() = default;
    virtual void post(Command command) = 0;
};

enum class ServicePhase : uint8_t { Stopped, Running, Waiting, Failed };   // Waiting = bezi, ale nema co pocitat
struct ServiceStatus {
    ServicePhase phase = ServicePhase::Stopped;
    bool         paused = false;
    uint64_t     iteration = 0;          // kolik kroku sluzba udelala
    uint64_t     version = 0;            // verze posledniho publikovaneho stavu
    uint64_t     applied_command = 0;    // poradove cislo posledniho zapracovaneho prikazu
    std::string  error;                  // vyplneno pri Failed
};
class IServiceControl {                  // vsechna volani jsou zadosti a neblokuji
public:
    virtual ~IServiceControl() = default;
    virtual Status start() = 0;
    virtual void   pause() = 0;
    virtual void   resume() = 0;
    virtual void   stop() = 0;
    virtual ServiceStatus status() const = 0;
};

enum class ParamKind : uint8_t { Float, Int, Toggle, Choice };
struct ParamInfo {
    const char* id;                      // staly klic ("master.gain"): konfigurace, presety, automatizace
    const char* label;                   // anglicky, GUI prelozi
    ParamKind   kind;
    float       min, max;
    const char* format;
    uint32_t    flags;                   // readonly, log, hidden, setup ...
    const char* group;
};
class IParamSet {
public:
    virtual ~IParamSet() = default;
    virtual int       count() const = 0;
    virtual ParamInfo info(int index) const = 0;
    virtual int       indexOf(const char* id) const = 0;     // -1 = nezname id; stranka si index zapamatuje
    virtual float     get(int index) const = 0;              // cteni atomiky
    virtual bool      set(int index, float value) = 0;       // provede se HNED (zapis atomiky), ne az pristi snimek
    virtual float     defaultOf(int index) const = 0;        // vychozi hodnota se smi menit za behu (napr. podle nactenych dat)
    virtual const char* valueName(int index, int value) const { return nullptr; }   // jmeno hodnoty u Choice
    // volitelny vypinac cele skupiny (efekt zapnut / vypnut)
    virtual bool hasEnable() const { return false; }
    virtual bool enabled() const { return true; }
    virtual void setEnabled(bool) {}
};

struct ProgressValue { const char* key; double value; };     // key = staticky text ("bytes_loaded")
struct Progress {
    int64_t done = 0, total = 0;         // total 0 = neznamo
    char    phase[24] = {};              // pevne buffery: kopie bez alokace i kazdy snimek
    char    message[120] = {};
    ProgressValue values[4] = {};        // volitelne doplnkove udaje (bajty, strop pameti, zkraceno ...)
    int     value_count = 0;
    bool    running = false;
};

} // namespace ithaca::hooks
```

`JobInfo` a `LockInfo` jsou v kap. 7.1 a 7.2.

**Tři pravidla pro příkazy** (platí pro fasády obou aplikací):

1. **Okamžitá cesta.** Co je bezpečné udělat hned, udělá se hned na vlákně GUI: nota (`noteOn` → bezzámková
   fronta `midi::Queue`), nastavení parametru (zápis atomiky), příkaz službě (`post` do schránky). Žádné
   čekání na další snímek – u not by to přidalo 16 ms latence.
2. **Odložená cesta jen pro změny struktury** (složení FX řetězu, přidání nebo zrušení objektu): fasáda je
   provede na začátku dalšího snímku (`AppServices::defer`), nikdy uprostřed kreslení.
3. **Velká data se předávají vlastnictvím, ne kopií ani holým ukazatelem**: typovaná metoda fasády nebo
   typovaný příkaz nese `std::shared_ptr<const T>` na neměnná data (rozpracovaná banka pro poslech, blok
   PCM, pole poloh). Odesílatel data po odeslání nemění; příjemce je uvolní, až je nepotřebuje.
   Co by blokovalo (zastavení zvukového zařízení, načtení souboru), jde jako úloha (kap. 7.1).

Ukázka pro legacy (kód patří do legacy, ne do knihovny):

```cpp
// ithaca-legacy-wlib/hooks/player_hooks.h
struct PlayerState { /* spicky, zatez, stav klaves, prubeh nacitani ... - vlastni struktura legacy */ };

class PlayerHooks : public hooks::ISnapshotSource<PlayerState> {
public:
    // okamzita cesta (pravidlo 1)
    void noteOn(int key, int velocity);
    void noteOff(int key);
    // parametry: rozsah muze byt i engine, ktery prave nehraje (nastaveni pred init)
    hooks::IParamSet& params(const char* scope);             // "engine.vpiano", "master.fx.2"
    // velka data vlastnictvim (pravidlo 3)
    void auditionInstrument(std::shared_ptr<const AuditionSource> source, const char* label);
    void playPcm(std::shared_ptr<const std::vector<float>> samples, float gain);
    // zmena struktury (pravidlo 2) a ulohy
    void moveEffect(int from_slot, int to_slot);
    hooks::JobId requestInstrument(const std::string& location);
    // uvnitr drzi player::Player&; stranky GUI ho nevidi
};

// stranka GUI zna jen hooky a view::Ui
void drawMasterPage(view::Ui& ui, PlayerHooks& hooks, const PlayerState& state) {
    hooks::IParamSet& master = hooks.params("master");
    static const int gain_index = master.indexOf("master.gain");
    float gain = master.get(gain_index);
    if (ui.sliderFloat("gain", "GAIN", gain, {0.f, 2.f, master.defaultOf(gain_index)}).changed) master.set(gain_index, gain);
}
```

Obecný panel parametrů: `ui.paramPanel(params, box, ParamPanelOptions) → ParamPanelEvent`. Vykreslí ovladače
podle `ParamKind`, vypínač skupiny, jména hodnot, dvojklik = `defaultOf`, značku „změněno“. Vrací, na který
parametr uživatel klikl pravým tlačítkem (legacy na to věší učení CC), a nechává vedle ovladačů **volné
místo** (`ParamPanelOptions::extra_width` → `ParamPanelEvent::extra_box`), kam si aplikace dokreslí vlastní
obsah. Měřič, volič předvoleb, graf a vlastní pohled modulu (`plot`, `draw(Canvas&)`) zůstávají v legacy
`params::IParamPage`; legacy si nad ním napíše adaptér na `IParamSet` (rozhodnutí K1/O4).

Pravidla hook vrstvy:
- Stránky GUI vkládají jen `ithaca/view/*`, `ithaca/hooks/*` a hlavičky hook vrstvy své aplikace nebo svého
  modulu. Hlídá to `layers.json` v cílovém repozitáři.
- GUI vlákno na engine, úlohu ani službu **nikdy nečeká**: čte poslední stav a posílá příkazy.
- Zamyká se jen skupina ovladačů nad daty, která právě drží cizí úloha (`ui.beginLocked`, kap. 7.2), nikdy celé okno.
- Typovaná zadní vrátka do enginu (`extension()`) knihovna nenabízí; kde je legacy potřebuje (editor
  sampleru), zůstanou schovaná za typovanou metodou fasády.

### 5.8 Vstup myši a kláves

```cpp
// ithaca/view/input.h
namespace ithaca::view {
enum class Key : uint16_t { None, A, /* ... */ Z, Num0, /* ... */ F1, /* ... */ Space, Enter, KeypadEnter, Escape, Tab, Backspace, Delete,
                            Left, Right, Up, Down, Home, End, PageUp, PageDown };
enum Mod : uint8_t { ModNone = 0, ModShift = 1, ModCtrl = 2, ModAlt = 4, ModPrimary = 8, ModSuper = 16 };   // fyzicke klavesy + Primary = Cmd (macOS) / Ctrl (jinde)
struct Shortcut { Key key; uint8_t mods; };

struct Input {
    Vec  mouse_pos, mouse_delta;  float wheel = 0.f;
    bool mouse_down[3]{}, mouse_clicked[3]{}, mouse_released[3]{}, mouse_double_clicked[3]{};
    uint8_t mods = ModNone;
    bool text_input_active = false;      // pise se do pole: zkratky nechat byt
    bool keyPressed(Key key, bool repeat = false) const;
    bool keyDown(Key key) const;
    bool keyReleased(Key key) const;
    bool shortcut(Shortcut s) const;     // respektuje text_input_active
};
}
```

Tah myší: na plátně `Canvas::pointer(box, id)` (časová osa, křivky, 2D kotvy přes fotku), ve 3D
`view3d::Viewport` (kap. 6.3). Kurzor myši: `ui.setCursor(CursorShape)`.

### 5.9 Headless režim a golden testy

Tři úrovně, od nejlevnější:

1. **Zapisující `Ui` a `Canvas`** (`testkit::RecordingUi`, `ProbeCanvas`) – bez ImGui, bez SDL.
   Test stránky: nakrm hooky pevným stavem, vykresli, porovnej **textový výpis volání** (widget, id,
   obdélník, text) s uloženým souborem `tests/golden/<page>.txt`; skriptovaný vstup ověří, že klik
   pošle správný příkaz. Výpis je čitelný v diffu a nezávisí na verzi ImGui ani na písmu.
2. **ImGui bez okna** (`AppSpec::headless`) – skutečná implementace widgetů kreslí do draw listu
   naprázdno; test hlídá, že nic nespadne a že rozvržení nepřeteče (obdoba dnešního
   `test_gui_render_golden`, jehož baseline dnes v repozitáři chybí).
3. **Snímek skutečného okna** (`ITHACA_SCREENSHOT`) – ruční a vizuální ověření, náhledy pro uživatele.

Golden soubory jsou v repozitáři (dnes nejsou – `risk-tests-banks`), aktualizace `ITHACA_GOLDEN_UPDATE=1`.

---

## 6. 3D

**Odkud:** `nastroje/fitlab/app/gui_viewport.{h,cpp}` (302 ř., jen macOS, `#error` jinde). Legacy 3D nemá
a `ithaca::view3d` nelinkuje.

### 6.1 Matematika bez grafiky (`ithaca::view3d_core`, hlavičkové, testovatelné bez okna)

```cpp
// ithaca/view3d/camera.h
namespace ithaca::view3d {
struct Vec3 { float x, y, z; };
struct Mat4 { float m[16]; };            // sloupcove
struct Ray  { Vec3 origin, direction; };

struct OrbitCamera {
    float yaw = 0.35f, pitch = 0.12f, distance = 3.f;   // rad; vzdalenost v nasobcich polomeru obalu
    Vec3  target{0, 0, 0};  float radius = 1.f;  float fov_y_deg = 35.f;
    void  fit(const Vec3* points, size_t count);
    void  orbit(float d_yaw, float d_pitch);  void pan(float dx, float dy);  void zoom(float factor);
};
struct CameraMatrices { Mat4 view, proj; Vec3 eye; };
CameraMatrices matrices(const OrbitCamera& camera, float aspect);
bool project(const CameraMatrices& m, Vec3 p, float& x01, float& y01, float& depth);   // [0,1]^2, y dolu
Ray  unproject(const CameraMatrices& m, float x01, float y01);
}
```

### 6.2 Stereo split-screen mockup

```cpp
// ithaca/view3d/stereo.h
namespace ithaca::view3d {
enum class StereoMode : uint8_t { Mono, SideBySide };

struct StereoParams {
    StereoMode mode = StereoMode::Mono;
    float eye_separation = 0.064f;       // ocni rozestup v jednotkach sceny (64 mm)
    float convergence    = 1.0f;         // vzdalenost roviny nulove paralaxy
    float fov_y_deg      = 35.f;
    bool  swap_eyes      = false;        // prohozeni leve/prave poloviny
    float near_plane = 0.01f, far_plane = 100.f;
};

struct EyeView { Mat4 view, proj; view::Box viewport01; };   // viewport v [0,1]^2 ciloveho obrazu

// Dva pohledy pro split-screen. Posun oci po ose X kamery, NESOUMERNY frustum (off-axis),
// ne natoceni oci (toe-in) - bez svisle paralaxy. Cista funkce: testuje se bez grafiky.
void stereoEyes(const CameraMatrices& center, float aspect, const StereoParams& params, EyeView out[2]);
}
```

Mockup = tatáž scéna vykreslená dvakrát do levé a pravé poloviny jedné textury. Parametry jdou
nastavit za běhu (hotový panel `view3d::stereoPanel(ui, params)`) a uložit do předvoleb. Ověření na
skutečném 3D hardwaru je mimo rozsah; rozhraní `EyeView` je připravené i na jiné uspořádání (nad sebou,
dva výstupy).

### 6.3 Viewport

```cpp
// ithaca/view3d/viewport.h
namespace ithaca::view3d {

struct MeshView {                        // knihovna nevlastni typ site aplikace: jen pohled na pole
    const float*    positions = nullptr;  size_t vertex_count = 0;      // xyz
    const uint32_t* triangles = nullptr;  size_t triangle_count = 0;
    const float*    uv_per_vertex = nullptr;      // volitelne: 2 na vrchol
    const float*    uv_per_corner = nullptr;      // volitelne: 2 na roh trojuhelniku (svy UV); ma prednost
    const uint16_t* triangle_group = nullptr;     // volitelne: cislo casti na trojuhelnik (hlava / pas / telo)
};
struct MeshStyle {
    bool wireframe = false;  float opacity = 1.f;
    view::ImageId texture;                        // prubezne aktualizovana textura (kap. 5.5)
    view::Rgba accent{0.5f, 0.8f, 0.8f, 1.f};     // barva zvyrazneni skalarem
    const view::Rgba* group_colors = nullptr;  size_t group_count = 0;   // barva po castech
};
using LayerId = uint32_t;

enum class Constraint : uint8_t { ScreenPlane, Axis, Plane, Surface };
struct DragRule { Constraint kind = Constraint::ScreenPlane; Vec3 axis{0, 0, 1}; };
// Axis: pohyb po ose `axis`. Plane: pohyb v rovine s NORMALOU `axis`
// (roviny Z/X -> normala Y, X/Z -> normala Y, Y/Z -> normala X). Surface: bod klouze po povrchu site.

struct PointMarker {
    uint32_t    id;
    Vec3        position;
    view::Paint paint;                   // role z motivu, nebo barva z dat (Paint::color)
    float       size_px = 6.f;
    bool        locked = false, selected = false;
    DragRule    drag;                    // omezeni tahu je vlastnost BODU, ne viewportu
    const char* label = nullptr;         // popisek vedle bodu ("chin_height")
};
struct Polyline3 { uint32_t id; const Vec3* points; size_t count; view::Paint paint; float width_px; bool closed; };

enum class Occluded : uint8_t { Hide, Dim, Show };   // znacky za siti: skryt / kreslit slabe a nechat vybrat (vychozi) / kreslit plne

struct ViewportEvents {
    bool     hovered = false;
    uint32_t hovered_point = 0, clicked_point = 0;                       // 0 = zadny
    uint32_t hovered_line = 0, clicked_line = 0;
    bool     dragging = false, drag_started = false, drag_ended = false;
    uint32_t drag_point = 0;
    Vec3     drag_position;              // nova poloha bodu podle jeho DragRule
    bool     surface_hit = false;        // klik na sit
    LayerId  hit_layer = 0;  uint32_t hit_triangle = 0;  float hit_bary[3]{};  Vec3 hit_position;
};

class Viewport {
public:
    explicit Viewport(gui::AppServices& services);

    // -- vrstvy siti (hlava, pas, telo, oko ...) --
    LayerId addMesh(const MeshView& mesh, const MeshStyle& style = {});
    void    updatePositions(LayerId layer, const float* positions, size_t vertex_count);   // pri kazde deformaci
    void    setVertexScalar(LayerId layer, const float* values, size_t count);             // zvyrazneni 0..1
    void    setStyle(LayerId layer, const MeshStyle& style);
    void    setVisible(LayerId layer, bool visible);
    void    removeMesh(LayerId layer);

    // -- znacky a krivky: data aplikace, predavaji se kazdy snimek --
    void setPoints(const PointMarker* points, size_t count, Occluded occluded = Occluded::Dim);
    void setPolylines(const Polyline3* lines, size_t count);

    // -- pozadi: fotka nebo snimek videa pod modelem, vcetne vyrezu --
    void setBackground(view::ImageId image, view::Box src_uv = {0, 0, 1, 1});
    void setTransparentBackground(bool transparent);
    void setStereo(const StereoParams& params);

    // -- jeden snimek: begin -> (volitelne) kresleni pres viewport -> end --
    void begin(view::Ui& ui, const char* id, view::Box box, OrbitCamera& camera);          // orbit/pan/zoom resi sam
    void begin(view::Ui& ui, const char* id, view::Box box, const CameraMatrices& matrices);   // kamera zvenku, orbit vypnuty
    view::Canvas&  overlay();            // platno PRES viewport, orezane na jeho box (2D body detekce, popisky)
    ViewportEvents end();

    // -- render mimo okno: nahled do galerie, testy --
    Result<io::Image> renderToImage(int width, int height, const CameraMatrices& matrices);
};

} // namespace ithaca::view3d
```

- **UV po rozích.** Má-li síť `uv_per_corner`, knihovna si vrcholy na švech sama rozdělí a drží mapu zpět:
  `updatePositions` dál bere polohy původních vrcholů a picking vrací původní `hit_triangle` a barycentrické
  souřadnice. Síť hlavy (28 068 trojúhelníků, UV po rozích) tak jde texturovat beze změny dat aplikace.
- **Více vrstev.** Každá síť je vrstva s vlastním stylem a viditelností; barva po částech přes
  `triangle_group` + `group_colors` (krok přišití: hlava, pás, tělo).
- **Kreslení přes viewport a vstup.** Pořadí je pevné: pozadí → sítě → křivky → značky → `overlay()`.
  Myš dostane nejdřív oblast, kterou si aplikace vyžádala na `overlay()` (`Canvas::pointer`), potom značky,
  potom křivky, potom povrch sítě a nakonec kamera (orbit). Co si vezme vyšší vrstva, nižší v tom snímku
  nedostane. Kreslit do boxu viewportu jinak než přes `overlay()` se nesmí.
- **Tah.** Omezení nese bod (`DragRule`), takže kotva s povolenou rovinou `Y/Z` a kotva s jedinou osou
  mohou být vidět současně. Viewport **nemění data aplikace**: vrátí novou polohu a editor rozhodne (zámek,
  poloměr vlivu, kontrola převrácených trojúhelníků). Protože značky předává aplikace každý snímek, smí
  ve stejném snímku přepsat i polohu zrcadlového protějšku. Deformace, spliny a `AnchorPoint` patří do
  editoru, ne do knihovny.
- **Picking bodů a křivek**: promítnutí do obrazovky a nejbližší v poloměru (CPU, `view3d_core`).
  **Picking povrchu a tah po povrchu**: paprsek × trojúhelníky na CPU s jednoduchým BVH. Barevný ID buffer
  nenavrhuji. Ve stereo režimu se picking počítá v levém oku.
- **Průběžná aktualizace**: polohy i texturu lze měnit každý snímek. Textura se aktualizuje sama přes
  sdílené `ImageId` (kap. 5.5); polohy si stránka převezme, když se změní verze stavu služby (kap. 7.3).
  Viewport se překresluje každý snímek, žádné „Obnovit“. Normály se přepočítají při nahrání poloh.
- **Render do obrázku**: `renderToImage` vykreslí tutéž scénu do zadaného rozlišení a vrátí `io::Image`
  (uložení `io::savePng`, zápis do galerie náhledů v orchestrátoru, porovnání v testech). Volá se z vlákna GUI.
- Rozbalenou síť na plátně UV (desítky tisíc úseček) kreslí stránka dávkově přes `Canvas::lines` / `Canvas::mesh`
  (kap. 5.5), ne přes viewport.

### 6.4 Rozhraní rendereru nezávislé na OpenGL

```cpp
// ithaca/render/renderer.h - aplikace ho bezne nepotrebuji; pouziva ho gui a view3d
namespace ithaca::render {

struct TextureId { uint32_t value = 0; };  struct MeshId { uint32_t value = 0; };  struct TargetId { uint32_t value = 0; };

enum class Material : uint8_t { LitHemisphere, Unlit, Textured, Wireframe, VertexScalar };   // PEVNA sada, zadny zdroj shaderu v API

struct DrawMesh { MeshId mesh; Material material; float view[16], proj[16], model[16];
                  float color[4]; float accent[4]; TextureId texture; float opacity; };

class IRenderer {
public:
    virtual ~IRenderer() = default;
    // textury
    virtual Result<TextureId> createTexture(const io::Image& image) = 0;
    virtual Status updateTexture(TextureId id, const io::Image& image) = 0;
    virtual Status updateTextureRegion(TextureId id, int x, int y, const io::Image& part) = 0;   // castecne nahrani (prubezna textura)
    virtual void   destroyTexture(TextureId id) = 0;
    // site
    // MeshDesc: polohy, volitelne normaly, UV a cislo casti na vrchol; indexy trojuhelniku.
    virtual Result<MeshId> createMesh(const MeshDesc& mesh) = 0;
    virtual Status updateMeshUv(MeshId id, const float* uv, size_t vertex_count) = 0;
    virtual Status updateMeshPositions(MeshId id, const float* positions, size_t vertex_count) = 0;
    virtual Status updateMeshScalars(MeshId id, const float* values, size_t count) = 0;
    virtual void   destroyMesh(MeshId id) = 0;
    // cil kresleni (mimo obrazovku)
    virtual Result<TargetId> createTarget(int width, int height, bool depth) = 0;
    virtual Status    resizeTarget(TargetId id, int width, int height) = 0;
    virtual void      beginTarget(TargetId id, const float clear_rgba[4]) = 0;
    virtual void      setViewport(int x, int y, int width, int height) = 0;       // polovina cile = jedno oko
    virtual void      drawMesh(const DrawMesh& draw) = 0;
    virtual void      drawPoints(const float* xyz, const float* rgba, const float* size_px, size_t count, const float view[16], const float proj[16]) = 0;
    virtual void      drawLines(const float* xyz, size_t count, const float rgba[4], float width_px, const float view[16], const float proj[16]) = 0;
    virtual void      drawImage(TextureId texture, const float src_uv[4], float alpha) = 0;          // pozadi viewportu (vyrez fotky)
    virtual void      endTarget() = 0;
    virtual TextureId targetTexture(TargetId id) const = 0;
    virtual Result<io::Image> readTarget(TargetId id) = 0;                        // testy a nahledy bez okna
};

} // namespace ithaca::render
```

`readTarget` je cesta, kterou `Viewport::renderToImage` vrací obrázek aplikaci (galerie náhledů, testy).

Rozhodnutí je OpenGL 3. Rozhraní je přesto bez typů OpenGL (neprůhledná id, pevná sada materiálů místo zdrojů
shaderů, explicitní `beginTarget/endTarget`, žádný globální stav), takže jiná implementace zůstává možná –
to je jen poznámka k budoucnu, žádný výčet backendů ani druhý backend se nestaví. Na Windows používá
implementace loader `glad` z `3rd-party`.

### 6.5 Stav po M8 a odchylky od návrhu

Hotovo podle kap. 6.1–6.4 s těmito změnami (referenční pravda jsou hlavičky a [`api/view3d.md`](api/view3d.md)):

| Co se mění | Proč |
|---|---|
| `view3d` a `view3d-tests` smějí `io` (`layers.json`, tab. 1.3) | `renderToImage` vrací `io::Image` a testy čtou pixely |
| jedna stránka `api/view3d.md` pro oba cíle (místo `view3d_core.md` + `view3d.md`); ukázka `examples/hello-3d` (místo `hello-viewport`) | stejně jako `render.md` pro `render_api` + `render`; jméno ukázky dle zadání M8 |
| `Vec3`, `Mat4`, `Ray` v samostatné `view3d/math.h` | kamera, stereo i výběr je sdílejí; `camera.h` zůstává o kameře |
| `OrbitCamera::distance` v **metrech** (ne v násobcích poloměru), výchozí `yaw = pitch = 0` (kamera na +Z), navíc `projection` (perspektiva / ortografie), `near_plane`, `far_plane`; `unproject` se jmenuje `rayAt`, `project` vrací hloubku v metrech | jednotky celé vrstvy jsou metry; osy podle zadání (+X vlevo z pohledu osoby, +Y nahoru, +Z dopředu) |
| `StereoParams`: `convergence_distance`, volba `Convergence::Parallel` (off-axis) **nebo** `ToeIn`, `HalfAspect` (poměr stran poloviny); zorné pole a roviny se berou z kamery; `stereoEyes(center, params, out)` vrací počet očí; u ortografie vždy natočení | zadání M8 chce obě konvergence a parametr poměru poloviny; off-axis zůstává výchozí (bez svislé paralaxy) |
| omezení tahu `DragKind { ScreenPlane, Axis, Plane, Custom }` + hotové `slideOnMesh` (místo `Constraint::Surface`) | zadání: tah po zadané křivce či ploše přes zpětné volání; povrch sítě je jen jeden případ |
| `Viewport::draw(ui, id, box, camera)` jedním voláním místo `begin` / `end`; `overlay()` je plátno z posledního `draw` (myš nemá přednost před body) | jednodušší pro stránky; priorita vstupu pro `overlay` zatím nebyla potřeba |
| výběr ve split-screen v oku, **nad jehož polovinou je myš** (ne vždy v levém) | jinak by tah v pravé polovině skákal |
| `IRenderer`: materiály `Lit`, `Unlit`, `Textured`; drátěný překryv je příznak `DrawMesh::wireframe` (ne materiál) kreslený z barycentrických souřadnic **bez posunu hloubky**; body a úsečky přes struktury `DrawPoints`, `DrawLines`; `RendererStats::meshes`, `draw_calls` | OpenGL core na macOS neumí čáry > 1 px; hrana v témže povrchu se s ním nepere o hloubku |
| `gui::AppServices::renderer()`, `gui::Images::wrapTexture` a `Images::textureOf` | viewport kreslí rendererem okna a ukazuje cíl jako `view::ImageId` |

**Zatím neuděláno** (nebylo v zadání M8, doplní se, až to editor bude potřebovat): pozadí z fotky
(`setBackground(ImageId, src_uv)`), zvýraznění skalárem na vrchol (`setVertexScalar`, `updateMeshScalars`),
barva po částech (`triangle_group`, `group_colors`), `uv_per_vertex`, `updateMeshUv`, `drawImage`,
viewport s kamerou zvenku (`begin(..., CameraMatrices)`), hotový `stereoPanel` (panel parametrů je v
`hello-3d`), BVH pro paprsek (průchod všemi trojúhelníky stačí), uložení stereo parametrů do předvoleb.

---

## 7. Úlohy, služby a most do Pythonu

**Odkud:** `lib/tooling/job.{h,cpp}` (jedna úloha na pozadí), `gui_rysy.cpp:48–96` (`runProc`, jen POSIX),
`gui_rysy.cpp:434–464` (`runJob`, jedna úloha naráz) a vzor načítání v `player::Player` (pracovní vlákno,
„poslední vyhrává“, `pollLoad`). Knihovna neví nic o Pythonu, avataru ani hudbě.

Tři patra nad sebou, každé použitelné samo:

```
  hooks (rozhrani pro GUI):   JobInfo, LockInfo, IServiceControl, IStateStream<State>, ICommandQueue<Command>
        ^                                   ^
  ithaca::tasks      JobManager (vice uloh, fronta, zamky dat)  <--  Service (smycka, prikazy dovnitr, stavy ven)
        ^
  ithaca::process    Process (podproces), JSON Lines, runProcessJob, WorkerProcess (trvaly podproces)
```

**Základní pravidlo: vlákno GUI nikdy nečeká na výpočet ani na podproces.** Vše, co GUI volá
(`submit`, `cancel`, `post`, `latest`, `list`, `pump`), drží nejvýš krátký zámek nad malou strukturou.
Blokující volání (`Process::wait`, `Job::wait`, `Service::join`) mají v hlavičce značku `NE Z GUI VLAKNA`;
v ladicím sestavení je hlídá `assert` (vlákno GUI se při startu aplikace zaregistruje).

### 7.1 Správce úloh (`ithaca/tasks/job_manager.h`)

```cpp
// ithaca/hooks/jobs.h - data, ktera vidi GUI (ciste hlavicky)
namespace ithaca::hooks {
using JobId = uint32_t;
enum class JobState : uint8_t { Queued, Running, Cancelling, Succeeded, Failed, Cancelled };
struct JobInfo {
    JobId       id = 0;
    std::string label;                   // "Fit head", GUI prelozi
    std::string kind;                    // "fit", "track", "export" - pro filtr a limity
    JobState    state = JobState::Queued;
    Progress    progress;                // done, total, phase, message
    std::string error;                   // vyplneno pri Failed
    std::string log_path;                // kde je uplny vystup
    std::vector<std::string> locks;      // klice dat, ktere uloha drzi (kap. 7.2)
    bool        cancellable = true;      // false: seznam uloh neukaze Zrusit
    std::string waiting_for;             // u Queued: proc ceka ("head.anchors locked by job 7")
};
}

// ithaca/tasks/job_manager.h
namespace ithaca::tasks {

class JobContext {                       // dostane funkce ulohy; smi se volat z vlakna ulohy
public:
    void setTotal(int total);  void setDone(int done);  void step(int n = 1);
    void setPhase(const std::string& phase);  void setMessage(const std::string& message);
    bool cancelled() const;              // uloha se MUSI ptat pravidelne (kooperativni zruseni)
};

struct JobResult { Error error; std::string result_path; std::string data_json; };   // error.ok() = uspech

struct JobSpec {
    std::string label, kind;
    std::vector<std::string> locks;      // vylucne klice dat (kap. 7.2); sluzby je nechavaji prazdne
    bool cancellable = true;             // false = uloha zruseni neumi (nacteni nastroje); GUI neukaze Zrusit
    std::string replace_key;             // "posledni vyhrava": novy pozadavek nahradi CEKAJICI se stejnym klicem, bezici dobehne
    bool may_abandon = false;            // pri ukonceni aplikace se na ulohu neceka dele nez limit (zavreni MIDI portu)
    bool reject_if_busy = false;         // false = pockej ve fronte; true = hned vrat chybu Busy
    bool dedicated_thread = false;       // dlouho zijici sluzba: nepocita se do max_parallel
};

using JobFn  = std::function<JobResult(JobContext&)>;
using DoneFn = std::function<void(const hooks::JobInfo&, const JobResult&)>;    // vola se na vlakne, ktere vola pump()

class JobManager {
public:
    explicit JobManager(int max_parallel = 3);
    ~JobManager();                                   // zrusi vse a pocka (ne z GUI vlakna uprostred prace - viz shutdown)

    void setKindLimit(const std::string& kind, int max_running);   // napr. "nn" = 1 (jeden model v pameti)

    // -- vlakno GUI; nic z toho neblokuje --
    Result<hooks::JobId> submit(const JobSpec& spec, JobFn fn, DoneFn on_done = {});
    void cancel(hooks::JobId id);
    void cancelAll();
    void list(std::vector<hooks::JobInfo>& out) const;             // snimek pro widget seznamu uloh
    hooks::LockInfo lockOf(const std::string& data_key) const;     // kap. 7.2
    int  pump();                                     // jednou za snimek: doruci hotove vysledky (zavola on_done), vraci pocet

    // -- konec aplikace --
    bool idle() const;
    void requestShutdown();                          // zrusi vse, neceka
    bool waitShutdown(int timeout_ms);               // NE Z GUI VLAKNA behem prace; jen pri ukoncovani
};

} // namespace ithaca::tasks
```

Chování:
- **Více úloh souběžně**: až `max_parallel` pracovních vláken (výchozí 3; výpočty v Pythonu si samy berou
  2 vlákna, proto nízké číslo), navíc limity podle druhu. Ostatní čekají ve frontě v pořadí podání.
- **Výsledek do vlákna GUI**: úloha skončí na pracovním vlákně, výsledek se uloží; `pump()` volaný aplikací
  v `IApp::onFrameBegin` zavolá `on_done` na vlákně GUI. Stránka tak mění svůj stav bez zámků.
- **Zrušení** je kooperativní (`cancelled()`); u podprocesu ho `runProcessJob` převede na ukončení stromu procesů.
- **Chyba**: `JobResult::error` (nebo zachycená výjimka → `Internal`) → stav `Failed`, text v `JobInfo::error`,
  úloha zůstane v seznamu, dokud ji uživatel neodklidí.
- **Řetěz kroků** („automaticky vše“) není zvláštní třída ani pomůcka: `on_done` jednoho kroku podá další.
- Zavírání okna: `IApp::allowClose()` se zeptá `jobs.idle()`; při potvrzení `requestShutdown()` a okno se
  zavře, až úlohy doběhnou (smyčka běží dál, nic nezamrzne); na úlohy s `may_abandon` se čeká nejvýš
  zadaný limit, pak se opustí.

### 7.2 Zamykání jen kolidujících ovladačů

Jediný účel zámků: **dvě jednorázové úlohy nesmějí současně pracovat nad stejnými daty**. Úloha uvede
v `JobSpec::locks` klíče dat (řetězce, které definuje aplikace: `"head.anchors"`, `"file.head_torso_obj"`).
Shoda je přesná, zámek je výlučný – žádné rozlišení čtení a zápisu a žádná hierarchie klíčů (přidá se,
až ji někdo bude potřebovat). Úloha, která chce držený klíč, čeká ve frontě, nebo s `reject_if_busy`
dostane hned `Busy`.

```cpp
// ithaca/hooks/jobs.h
struct LockInfo { bool locked = false; JobId job = 0; std::string job_label; };

// stranka GUI: zamkne se JEN skupina ovladacu nad stejnymi daty
ui.beginLocked(jobs.lockOf("head.anchors"));     // sede ovladace + tooltip "Export is running"
ui.sliderFloat("chin_height", "CHIN HEIGHT", value, spec);
ui.endLocked();
// prepinani kroku, nahledy videa, 3D kamera a ostatni panely zustavaji zive
```

Pravidla: (1) knihovna **nikdy** nezamyká celé okno – `beginModal` se pro běžící úlohu nepoužívá;
(2) ovladač, který jen čte (náhled, kamera viewportu), se nezamyká – kreslí poslední stav;
(3) **služby zámky nedrží** (kap. 7.3): změny přijímají za běhu, takže jejich ovladače se nezamykají vůbec.

Zámky nejsou mechanismus „co je aktuální“. Na to jsou právě dva, každý na svém místě:

| Kde | Mechanismus | Kdo ho drží |
|---|---|---|
| **uvnitř modulu** (mezi službou a její stránkou, mezi službami téhož modulu) | číslo verze snímku v paměti | `tasks::Published::version()` |
| **mezi moduly** | číslo revize a otisky v hlavičce normalizovaného souboru | `artifact` (kap. 9.1) |

Widget seznamu úloh: `ui.jobList(jobs_snapshot, count, box) → JobListAction { cancel_id, dismiss_id, open_log_id }`
(řádek = popisek, fáze, průběh, stav; tlačítko Zrušit jen u úloh s `cancellable`; čekající úloha ukazuje
`waiting_for`) a kompaktní `ui.jobBadge(…)` do stavového řádku („3 úlohy běží“). Widget bere jen data
z `hooks`, správce nezná.

### 7.3 Služby (`ithaca/tasks/service.h`)

Služba = dlouho žijící objekt **uvnitř jednoho modulu** s vlastním stavem a vlastní smyčkou, který průběžně
publikuje mezivýsledky a za běhu přijímá příkazy. Příklad: deformace hlavy, která na posun kotvy vydá nový
tvar bez restartu. Služba je postavená nad správcem úloh: její smyčka běží jako úloha s
`dedicated_thread = true` a bez zámků, takže je vidět v seznamu úloh a jde zastavit stejně, ale nikoho neblokuje.

Tři stavební kameny, každý malý a samostatně testovatelný:

```cpp
namespace ithaca::tasks {

// 1) Postovni schranka: prikazy DOVNITR. Kratky zamek, z GUI vlakna neblokuje. Kazdy prikaz dostane poradove cislo.
template <class Command>
class Mailbox {
public:
    uint64_t post(Command command);                          // libovolne vlakno; vraci poradove cislo prikazu
    bool take(std::vector<Command>& out, uint64_t& last_number);   // vlakno sluzby: vybere vse, co prislo
    bool waitFor(int timeout_ms);                            // vlakno sluzby: spi, dokud neco neprijde
};

// 2) Publikovany stav: stavy VEN. Sluzba vymeni ukazatel, ctenar si ho jen zkopiruje (zadne kopirovani dat pod zamkem).
template <class State>
class Published {
public:
    void publish(std::shared_ptr<const State> state);        // vlakno sluzby; zvysi verzi
    std::shared_ptr<const State> latest() const;             // libovolne vlakno; nikdy neceka na vypocet
    uint64_t version() const;                                // atomicke cteni
};

// 3) Zakladni trida sluzby: zivotni cyklus + smycka.
enum class StepResult : uint8_t { Continue, Wait, Finished, Failed };

template <class State, class Command>
class Service : public hooks::IServiceControl, public hooks::IStateStream<State>, public hooks::ICommandQueue<Command> {
public:
    Service(JobManager& jobs, std::string label);

    Status start() override;    void pause() override;    void resume() override;    void stop() override;   // zadosti, neblokuji
    hooks::ServiceStatus status() const override;
    void post(Command command) override;                     // zmena parametru nebo kotvy ZA BEHU
    std::shared_ptr<const State> latest() const override;
    uint64_t version() const override;

protected:                                                   // pise autor sluzby; vse bezi na vlakne sluzby
    virtual Status     onStart(JobContext& context) = 0;
    virtual void       onCommand(const Command& command) = 0;// uprav vnitrni stav (napr. cil kotvy)
    virtual StepResult step(JobContext& context) = 0;        // JEDNA iterace; na konci publish(...)
    virtual void       onStop() {}
    void publish(std::shared_ptr<const State> state);
};

} // namespace ithaca::tasks
```

Smyčka služby (celá, aby bylo vidět, že v ní nic skrytého není):

```
onStart()
opakuj, dokud neprisel stop():
    prikazy = mailbox.take()        -> pro kazdy onCommand(prikaz); zapamatuj cislo posledniho (applied_command)
    kdyz je pauza                   -> spi, dokud neprijde prikaz nebo resume; pokracuj
    vysledek = step()
        Continue -> dal
        Wait     -> hotovo pro ted; spi, dokud neprijde prikaz
        Finished / Failed -> konec smycky
onStop()
```

Stav služby má čtyři fáze (`Stopped`, `Running`, `Waiting`, `Failed`) a příznak `paused`.
`ServiceStatus::applied_command` říká, který příkaz už publikovaný stav odráží – stránka tak pozná, že
tvar na obrazovce už obsahuje poslední tah.

**Služba žije uvnitř modulu a ven mluví jen souborem.** Typ stavu (`State`) nesmí opustit modul. Když má
na výsledek navázat jiný modul, služba svůj stav průběžně zapisuje do výstupního normalizovaného souboru
(`artifact::ThrottledWriter`, kap. 9.1) a druhý modul sleduje změnu souboru (`artifact::Watcher`). Sdílená
tabule verzí mezi službami různých modulů není (rozhodnutí D5).

**Doporučený vzor pro průběžný fit** (deformace v C++, optimalizace v Pythonu):

```
  stranka kroku  --tah kotvy-->  DeformService (C++, krok pod 2 ms)  --polohy, verze-->  stranka (viewport)
                                       ^                 |
            cile kotev / amplitudy     |                 +--> ThrottledWriter -> vystupni soubor kroku (draft)
                                       |
                                 FitService (C++ obal nad WorkerProcess, Python)
```

- **Služba deformace** je jediné místo, kde se počítá tvar: přijímá tahy kotev a cíle z fitu, po každém
  kroku kontroluje síť a publikuje polohy. Stránka nic nepočítá a nemá druhou implementaci deformace –
  odezva pod myší je rychlá, protože krok služby je rychlý.
- **Služba fitu** drží trvalý proces Pythonu a posílá službě deformace jen malé příkazy (amplitudy, cíle).
  Žádné soubory mezi nimi – obě jsou v jednom modulu.
- **Zpět / znovu** pro ruční úpravy je seznam zapracovaných příkazů ve službě deformace (každý příkaz má
  pořadové číslo); do knihovny se obecná historie příkazů v první verzi nedává.

```cpp
// modul kroku, hook vrstva: typy stavu a prikazu jedne sluzby (ukazka, kod patri do editoru)
struct DeformState   { std::shared_ptr<const std::vector<float>> positions; int flipped_triangles; };
struct DeformCommand { enum Type { DragAnchor, LockAnchor, SetAmplitude, Undo } type; uint32_t anchor; float x, y, z, value; };

// stranka kroku: jednou za snimek, zadne cekani, zadny vypocet
void FitPage::onFrameBegin() {
    if (deform_.version() != seen_version_) {
        auto state = deform_.latest();
        viewport_.updatePositions(head_layer_, state->positions->data(), state->positions->size() / 3);
        seen_version_ = deform_.version();
    }
}
void FitPage::draw(view::Ui& ui) {
    viewport_.begin(ui, "head", box_, camera_);
    view3d::ViewportEvents ev = viewport_.end();
    if (ev.dragging) deform_commands_.post({DeformCommand::DragAnchor, ev.drag_point,
                                            ev.drag_position.x, ev.drag_position.y, ev.drag_position.z, 0.f});
}
```

### 7.4 Sedí stejný vzor na legacy? `Player` jako služba

**Navenek zčásti, uvnitř ne – a je to tak správně.**

- *Navenek*: `Player` má příkazy dovnitř, stav ven a životní cyklus, ale stav čte GUI **na požádání** z atomik.
  Fasáda `PlayerHooks` proto nabízí **`ISnapshotSource<PlayerState>`** (kopie do připravené struktury, bez
  alokace), `IParamSet` a typované metody (kap. 5.7). `IStateStream` se pro přehrávač nepoužije: znamenal
  by nový sdílený snímek o velikosti přes 2 kB šedesátkrát za sekundu bez užitku.
- *Uvnitř* se `tasks::Service` na audio cestu použít **nesmí**: `Mailbox` zamyká a alokuje, `Published`
  mění `shared_ptr`, pauza spí na podmínkové proměnné a smyčku audio vlákna neřídí služba, ale zvuková
  karta. Audio cesta si ponechá bezzámkovou frontu `midi::Queue`, parametry v atomikách a čítač bloků.
- Co z legacy na `tasks` sedí (ne-RT), a co k tomu správce úloh musí umět:

| Práce | Jako | Požadavek na správce úloh |
|---|---|---|
| načtení nástroje | úloha | **nejde zrušit** (`setInstrument` zrušení nezná) → `cancellable = false`, seznam úloh neukáže Zrušit; **„poslední vyhrává“** → `replace_key`: nový požadavek nahradí čekající se stejným klíčem, běžící doběhne |
| přepnutí MIDI portu | úloha | zavření portu může trvat sekundy → `may_abandon = true`: při ukončení aplikace na ni správce nečeká déle než limit |
| analýzy a exporty extraktorů | úlohy | souběh a seznam úloh (dnes jedna naráz) |
| průběžný přepočet banky ve studiích | služba | příkaz dovnitř, nová banka ven; poslech ji odebírá uvnitř téhož nástroje |

- Úloha načtení uvnitř čeká na audio bloky (`waitBlocks`) – smí, je na pracovním vlákně. Na vlákně GUI
  ani přes `defer` se načítání nikdy nespouští.
- V nástroji běží dvě audio vlákna (přehrávač poslechu má vlastní vrstvu běhu). Žádná služba nesmí držet
  zámek, který bere `setInstrument` enginu.

Pravidlo do hlaviček: `ithaca/tasks/*` nese značku `NENI RT-SAFE`. V legacy má `layers.json` zakázat
`tasks` nejen jádrům (`engine/`), ale hlavně adaptérům modulů (`plugins/*/<m>_plugin.cpp`) a `lib/player` –
tam se `process()` skutečně volá.

### 7.5 Podproces (`ithaca/process/process.h`)

```cpp
namespace ithaca::process {

struct ProcessSpec {
    std::vector<std::string> args;       // args[0] = program; BEZ shellu
    std::string working_dir;
    std::vector<std::pair<std::string, std::string>> env;   // prida/prepise promenne
    bool merge_stderr = false;           // false: stdout = protokol, stderr = volny text do logu
    bool open_stdin = false;             // true: lze posilat radky dovnitr (trvaly pracovni proces)
    int  timeout_s = 0;                  // 0 = bez limitu
    std::string log_file;                // kam zapsat cely vystup (prazdne = nikam)
};

struct ProcessExit { int code = 0; bool signaled = false, timed_out = false, cancelled = false; };

class ILineSink {                        // vola se na vlakne, ktere proces obsluhuje
public:
    virtual ~ILineSink() = default;
    virtual void onStdoutLine(std::string_view line) = 0;
    virtual void onStderrLine(std::string_view line) = 0;
};

class Process {
public:
    Status start(const ProcessSpec& spec);
    // NE Z GUI VLAKNA: cte po radcich do konce procesu; cancel se kontroluje nejpozdeji po 200 ms.
    Result<ProcessExit> wait(ILineSink& sink, const std::atomic<bool>* cancel = nullptr);
    Status writeLine(std::string_view line);     // jen s open_stdin
    void   terminate();                          // ukonci CELY strom procesu (Python si pousti Blender)
    bool   running() const;
};

Result<std::string> venvPython(const std::string& venv_dir);       // .venv/bin/python | .venv\Scripts\python.exe
std::string joinPathList(const std::vector<std::string>& paths);   // ':' na POSIX, ';' na Windows (PYTHONPATH)

} // namespace ithaca::process
```

Implementace: POSIX `posix_spawn` s vlastní skupinou procesů, roury, `poll`, zrušení `kill(-pgid, SIGTERM)`
a po 3 s `SIGKILL`; Windows `CreateProcessW` (UTF-16 příkazová řádka se správným uvozováním), anonymní
roury, **Job Object** s `KILL_ON_JOB_CLOSE` pro celý strom. Dva soubory `process_posix.cpp`,
`process_win.cpp` za jednou hlavičkou.

### 7.6 Protokol: JSON Lines místo českých řetězců

Dnes C++ pozná průběh podle textu `"průběh:"` a `"snímek "` a výsledek podle nejnovějšího souboru ve
složce. Návrh protokolu `ithaca-job-events/1` – **jeden JSON objekt na řádek**.

Podproces → aplikace (stdout):

```
{"event":"hello","protocol":"ithaca-job-events/1","job":"fit_head","pid":4711,"capabilities":{"device":"mlx","train":true}}
{"event":"progress","phase":"tracking","done":120,"total":1370,"message":"frame 120"}
{"event":"log","level":"info","message":"model loaded"}
{"event":"state","iteration":12,"applied":41,"data":{"amplitudes":{"chin_height":0.31},"error_pct_iod":2.4}}
{"event":"result","path":"/abs/out/result.json","data":{"error_pct_iod":2.1}}
{"event":"error","code":"input_missing","message":"video not found","detail":"..."}
```

Aplikace → trvalý pracovní proces (stdin, jen služby):

```
{"cmd":"set","id":41,"key":"anchor.chin_height.target","value":[0.0,-1.2,0.4]}
{"cmd":"pause"}   {"cmd":"resume"}   {"cmd":"stop"}
```

Pravidla: `stdout` nese **jen** události; `stderr` je volný text do logu (kanál `proc.<job>`). Řádek,
který není platný JSON, není chyba – zapíše se do logu jako text (cizí knihovny občas tisknou na stdout).
Návratové kódy: `0` úspěch, `1` chyba vstupu, `2` chyba výpočtu, `130` zrušeno. Jednorázová úloha je
úspěšná jen když přišla událost `result` **a** kód je `0`. Vstup jednorázové úlohy je soubor `job.json`
(ne JSON v argumentu), výstup pevně `result.json` – schémata definuje editor.

Doplňky pro trvalý pracovní proces (z kontroly avatar):
- **Potvrzení příkazů.** Každý příkaz má `id`; událost `state` nese `applied` = `id` posledního zapracovaného
  příkazu. Služba ho promítne do `ServiceStatus::applied_command`, takže GUI ví, zda stav už odráží tah.
- **Mezivýsledky bez přibývání souborů.** Malá data (amplitudy, cíle kotev – desítky čísel) jdou přímo
  v `data`; tvar z nich spočítá služba deformace v C++. Když je pole nutné, proces **přepisuje jeden soubor**
  atomicky (dočasný soubor + přejmenování) a v události pošle jeho cestu; číslované soubory na každou
  iteraci se nepoužívají.
- **Kontrola při startu.** Neshoda `protocol` v `hello` = chyba `protocol_mismatch` a proces se ukončí.
  `capabilities` říkají, co proces na tomto stroji umí (např. trénink jen s určitým zařízením); krok, který
  schopnost potřebuje a nemá ji, je `Blocked` s důvodem.
- **Pád procesu.** `WorkerProcess::poll` vrátí událost `Exited` s kódem; služba přejde do `Failed` s cestou
  k logu. Sám se proces znovu nespouští (žádná smyčka restartů): uživatel dá Start a služba pošle procesu
  **celý svůj aktuální stav parametrů** – pravdu o parametrech drží služba v C++, ne proces.
- **Úklid.** `stop()` pošle `{"cmd":"stop"}`, po limitu ukončí strom procesů; dočasné soubory procesu leží
  ve `work_dir` kroku a krok je při `close()` smaže.
- **Přechodné období.** Starý skript, který tiskne volný text, projde jako události `Text`; aby úloha skončila
  úspěchem, potřebuje tenký obal, který vydá `result`.

```cpp
// ithaca/process/json_lines.h
namespace ithaca::process {
enum class JobEventType : uint8_t { Hello, Progress, Log, State, Result, Error, Text, Exited };   // Text = radek mimo protokol; Exited = proces skoncil
struct JobEvent { JobEventType type; std::string phase, message, path, code; int done = 0, total = 0;
                  uint64_t applied = 0; int exit_code = 0; nlohmann::json data; };
JobEvent parseEventLine(std::string_view line);            // nikdy nevyhodi vyjimku

// JEDNORAZOVA uloha: spust proces, prekladej radky na udalosti, plni JobContext, vrat JobResult.
// Pouziti: jobs.submit(spec, [=](tasks::JobContext& c) { return process::runProcessJob(process_spec, c); });
tasks::JobResult runProcessJob(const ProcessSpec& spec, tasks::JobContext& context,
                               const std::function<void(const JobEvent&)>& on_event = {});

// TRVALY pracovni proces pro sluzbu: drzi nahrane modely, prijima prikazy, vydava stavy.
class WorkerProcess {
public:
    Status start(const ProcessSpec& spec);                  // nastavi open_stdin
    Status send(const nlohmann::json& command);             // vlakno sluzby
    bool   poll(JobEvent& out, int timeout_ms);             // vlakno sluzby: dalsi udalost, nebo false
    void   stop();                                          // posle {"cmd":"stop"}, po limitu ukonci strom
    bool   alive() const;
};
}
```

**Jak se most pojí se správcem a službami:**

| Potřeba | Stavebnice |
|---|---|
| jednorázový výpočet v Pythonu (náhledy, sledování, export) | `JobManager::submit` + `runProcessJob` – úloha v seznamu, průběh z událostí `progress`, zrušení ukončí strom procesů |
| průběžný výpočet v Pythonu (fit, trénink textury) | `Service`, jejíž `step()` čte `WorkerProcess::poll` a `onCommand()` volá `WorkerProcess::send`; výsledky předává službě deformace téhož modulu (kap. 7.3) |
| výpočet v C++ (deformace, kontrola sítě) | `Service` nebo `JobManager::submit` s obyčejnou funkcí, bez podprocesu |

Trvalý pracovní proces tím přestává být „volitelný druhý krok“ z průzkumu: požadavek na průběžný fit ho
vyžaduje. Zůstává bez socketů a bez HTTP (jen stdin/stdout + soubory). Podproces patří vždy jednomu modulu;
mezi moduly se ani přes něj nic nepředává.

### 7.7 Jak se to testuje bez okna

`ithaca::tasks` a `ithaca::process` nezávisejí na GUI, testy běží v `ctest` bez displeje (a pod TSan):

1. **Správce úloh** – úlohy v testu jsou funkce řízené závorami (test rozhoduje, kdy která doběhne):
   dvě nezávislé úlohy běží současně; druhá se stejným klíčem zámku čeká a po doběhu první se spustí;
   `replace_key` nahradí čekající úlohu a běžící nechá doběhnout; úloha s `may_abandon` nezdrží ukončení;
   `reject_if_busy` vrátí `Busy`; zrušení čekající i běžící úlohy; výjimka v úloze → `Failed`;
   `on_done` se volá **na vlákně, které volá `pump()`**, a právě jednou; `pump()` s rozběhnutou
   „zaseknutou“ úlohou se vrátí do 1 ms (důkaz, že GUI nečeká).
2. **Služba** – falešná služba s počítadlem: start → N iterací → pauza (verze neroste) → příkaz během pauzy
   se uplatní po `resume` → stop; `latest()` z jiného vlákna za běhu (TSan); `applied_command` odpovídá
   poslednímu zapracovanému příkazu.
3. **Most** – malý testovací skript (Python ze standardní knihovny, nebo `sh`): řádky po částech, neplatný
   JSON, zrušení stromu procesů (potomek spustí vnuka), limit času, kód chyby, obousměrný rozhovor s
   `WorkerProcess`.
4. **Pravidlo zamykání v GUI** – přes `testkit::RecordingUi`: stránka s běžící úlohou nad `"head.anchors"` →
   výpis volání ukáže posuvníky kotev jako zamčené, kdežto záložky kroků, časová osa a viewport jsou
   aktivní a klik na ně projde; po `pump()` s dokončenou úlohou se zámek uvolní.
5. **Návaznost dvou modulů přes soubor** – dva falešné kroky nad `MemVfs` a dočasnou složkou: první průběžně
   zapisuje (`ThrottledWriter`), druhý sleduje (`Watcher`); test ověří, že čtenář nikdy neuvidí rozepsanou
   revizi (souběžný zápis a čtení v cyklu), že četnost zápisů nepřekročí limit a že `final` přijde až po
   `final` vstupu.
6. **Celá stránka bez okna** – `AppSpec::headless` + skutečný `JobManager`: test pustí 100 snímků smyčky
   s běžící úlohou a ověří, že žádný snímek netrval déle než limit (hlídač zamrznutí GUI).

## 8. Video port

Adaptér je Python + cv2 v podprocesu, takže **žádné volání portu nesmí blokovat vlákno GUI**. Port je
proto asynchronní: žádost o snímek a pozdější doručení.

```cpp
// ithaca/video/video_port.h - jen rozhrani; adapter zije v editoru
namespace ithaca::video {

struct VideoInfo { int width = 0, height = 0, frame_count = 0; double fps = 0.0; std::string fingerprint; };
struct FrameRange { int first = 0, last = 0, step = 1; };

using FrameTicket = uint32_t;
struct FrameResult {
    FrameTicket ticket = 0;  int index = 0;
    std::shared_ptr<const io::Image> image;      // prazdne pri chybe
    Error error;
};

class IVideoSource {
public:
    virtual ~IVideoSource() = default;
    // -- vse nize je BEZ CEKANI; smi se volat z vlakna GUI --
    virtual Status open(const std::string& path) = 0;        // spusti otevirani na pozadi
    virtual bool   ready(VideoInfo& out) const = 0;          // true, az jsou znama metadata
    virtual FrameTicket requestFrame(int index, int max_height) = 0;   // max_height 0 = puvodni rozliseni
    virtual void   prefetch(int center_index, int radius, int max_height) = 0;   // okno kolem pozice prehravani
    virtual void   cancel(FrameTicket ticket) = 0;
    virtual bool   poll(FrameResult& out) = 0;               // dalsi hotovy snimek, nebo false
    virtual void   close() = 0;
    // -- davka na pozadi: vola se z ULOHY, ne z GUI --
    virtual Status exportProxies(const FrameRange& range, int max_height, const std::string& out_dir,
                                 const std::function<bool(int done, int total)>& on_progress) = 0;   // false = zrusit
};

} // namespace ithaca::video
```

Stránka přehrávače: `requestFrame` → každý snímek `poll` → `Images::postUpdate(image_id, result.image)`.
`gui::ImageCache` umí vedle souborů i zdroj „funkce“ (`setLoader`), takže mezipaměť snímků funguje stejně
pro video port jako pro obrázky na disku – port přitom `gui` nezná.

Kontrakt (bude v hlavičce a v kontraktním testu, který si adaptér spustí proti referenčnímu videu):
**index snímku = číslování cv2 `CAP_PROP_POS_FRAMES`**; každý adaptér musí dát stejné snímky pro stejné
indexy, jinak nesedí detekce a fit. Žádosti se smějí vyřizovat mimo pořadí; nejnovější žádost má přednost
a zastaralé (mimo okno `prefetch`) smí adaptér zahodit. Mezipaměť náhledů patří adaptéru a **není artefakt**.

## 9. Moduly kroků workflow a normalizované soubory (rozhodnutí D4 a D5)

Zásada uživatele: každá část práce je **samostatný modul**, který se s ostatními potkává **výhradně přes
normalizované soubory** – i za běhu. Mezi moduly není žádný kanál v paměti. Modul svůj výstupní soubor
průběžně přepisuje (řádově jednou za pár sekund) a navazující moduly sledují jeho změnu. Uvnitř modulu se
mezivýsledky dál předávají jako snímky v paměti (kap. 7.3). Knihovna k tomu dává dvě malé obecné vrstvy.

```
  modul A:  sluzba --snimky v pameti--> stranka A
               |
               +--> ThrottledWriter --> [ a.artifact.json + prilohy ]  (revize 41, draft ... revize 57, final)
                                                   |
  modul B:                              Watcher (poll) --> sluzba B --snimky v pameti--> stranka B
                                                               +--> ThrottledWriter --> [ b.artifact.json ... ]
```

### 9.1 Vrstva `artifact` – normalizovaný soubor

Artefakt = **malá hlavička JSON** + **přílohy** vedle ní. Hlavička se čte rychle (stav záložek, sledování
změn); velká data (sítě, obrázky, pole, dlouhé tabulky) jsou vždy v přílohách.

```json
{
  "format": "ithaca-eye-fit",
  "version": 2,
  "revision": 57,
  "status": "draft",
  "updated": "2026-12-06T10:21:44Z",
  "fingerprint": "r57-3b9f02c1",
  "producer": { "module": "eye", "module_version": "0.3.0", "app": "ithaca-editor", "lib": "0.1" },
  "inputs": [
    { "role": "tracking", "format": "ithaca-head-tracking", "version": 1,
      "path": "../tracking/tracking.artifact.json", "revision": 17, "fingerprint": "r17-77a0e4d2" }
  ],
  "files": [
    { "name": "lid_curves", "path": "eye.r57.lid_curves.npz", "bytes": 48213, "fingerprint": "c01a55e0" }
  ],
  "data": { "frames_used": 42, "error_px": 1.8 }
}
```

Pole hlavičky:
- `revision` – pořadové číslo zápisu, roste o jedna s každým přepsáním; `status` – `draft` (rozpracováno,
  bude se měnit) nebo `final` (hotovo, modul výstup „zapekl“);
- `fingerprint` – otisk obsahu **spočítaný zapisovatelem při zápisu** (z otisků příloh a z `data`). Čtenář
  ho jen porovnává jako řetězec; nic nepřepočítává;
- `inputs` – původ: z jaké revize a otisku kterého vstupu výstup vznikl;
- `files` – přílohy. Jméno souboru přílohy nese číslo revize;
- `data` – jen malá metadata modulu (doporučený strop 64 kB; větší patří do přílohy).

```cpp
// ithaca/artifact/artifact.h
namespace ithaca::artifact {

struct ArtifactType { std::string format; int version_min = 1, version_max = 1; };

enum class Status : uint8_t { Draft, Final };
struct InputRef { std::string role, format, path, fingerprint; int version = 0; uint64_t revision = 0; };
struct FileRef  { std::string name, path, fingerprint; uint64_t bytes = 0; };
struct Producer { std::string module, module_version, app, lib; };

struct Header {
    std::string format;  int version = 0;
    uint64_t    revision = 0;
    Status      status = Status::Draft;
    std::string updated, fingerprint;
    Producer    producer;
    std::vector<InputRef> inputs;
    std::vector<FileRef>  files;
    nlohmann::json data;                 // mala metadata
};

// -- cteni: jen mala hlavicka; prilohy si modul otevre sam podle FileRef --
Result<Header> readHeader(io::Vfs& vfs, const std::string& path);
Status         checkType(const Header& header, const ArtifactType& expected);   // format a rozsah verzi

// -- zapis: ATOMICKY. Poradi: prilohy (docasny soubor + prejmenovani) -> hlavicka (docasny soubor + prejmenovani)
//    -> uklid priloh starsich nez predchozi revize. Ctenar tak vzdy vidi uplnou revizi. --
struct Attachment { std::string name, extension; std::function<Status(io::IFileWriter&)> write; };
Result<Header> write(io::Vfs& vfs, const std::string& path, Header header, const std::vector<Attachment>& attachments);

// -- uplna kontrola (testy, prikazova radka, podezreni na poskozeni): otevre prilohy a prepocita otisky --
Status validate(io::Vfs& vfs, const std::string& path, const ArtifactType& expected);

// -- aktualnost: POUZE porovnani retezcu z hlavicek, zadne pocitani --
enum class Freshness : uint8_t { Missing, Fresh, Stale, Invalid };
Freshness freshness(const Header& output, const std::vector<Header>& current_inputs);

// -- omezeni cetnosti prubezneho zapisu --
class ThrottledWriter {
public:
    ThrottledWriter(io::Vfs& vfs, std::string path, int min_interval_ms = 2000);
    // Vola sluzba po kazde iteraci (jeji vlakno). Zapise jen kdyz uplynul interval; jinak si zapamatuje,
    // ze je co zapsat. `make` se zavola jen kdyz se opravdu zapisuje (data se zbytecne nepripravuji).
    Status offer(const std::function<Status(Header&, std::vector<Attachment>&)>& make);
    Status flushFinal(const std::function<Status(Header&, std::vector<Attachment>&)>& make);   // status = final
    uint64_t revision() const;
};

// -- sledovani zmen: poll na pracovnim vlakne (velikost a cas zmeny hlavicky), zadne systemove notifikace --
struct Change { std::string path; Header header; };
class Watcher {
public:
    explicit Watcher(io::Vfs& vfs, int poll_interval_ms = 500);
    void watch(const std::string& path);                     // libovolne vlakno
    void unwatch(const std::string& path);
    bool poll(Change& out);                                  // libovolne vlakno, neblokuje: dalsi zmena revize
};

} // namespace ithaca::artifact
```

Pravidla:
- **Atomický zápis**: příloha i hlavička vznikají jako dočasný soubor ve stejné složce a přejmenují se;
  hlavička jako poslední. Přílohy nesou v názvu číslo revize a po zápisu se smažou ty starší než předchozí
  revize – čtenář, který přečetl hlavičku revize N, své přílohy ještě najde, i když už existuje N+1.
- **Četnost**: výchozí nejkratší odstup zápisů 2 s (`ThrottledWriter`); příloha, jejíž otisk se nezměnil,
  se znovu nezapisuje (hlavička odkáže na starý soubor). Sledování se ptá dvakrát za sekundu.
  Zpoždění návaznosti mezi moduly je tedy řádově sekundy – to je cena rozhodnutí D5 a je přijatá.
- **Rozpracovaný vstup → rozpracovaný výstup**: modul smí počítat nad vstupem `draft`, ale svůj výstup
  pak také značí `draft`. `final` smí vydat, jen když jsou `final` všechny vstupy, ze kterých počítal.
- **Otisky se nepočítají při dotazu.** Stav kroku se zjišťuje jen čtením malých hlaviček. Cizí vstup bez
  hlavičky (video, fotka) dostane hlavičku při importu; jeho otisk smí formát definovat jako částečný
  (začátek + konec + velikost) a drží se v hlavičce, dokud se nezmění velikost nebo čas změny souboru.
- **Mezipaměť není artefakt.** Náhledy snímků, výřezy a podobné tisíce souborů se do `files` nepíší.
- **Formáty**: jméno anglicky, jedna stránka `docs/protocols/<format>.md` v repozitáři, který formát vlastní;
  změna významu pole = nová verze; čtenář jinou verzi buď převede, nebo odmítne chybou `Format`.
  Stará data bez hlaviček (dnešní banky avatara) převede jednorázový převodník editoru.

### 9.2 Vrstva `workflow` – modul kroku a registr

```cpp
// ithaca/workflow/step.h
namespace ithaca::workflow {

struct StepInfo {
    std::string id;                      // "eye" = adresar = jmenny prostor = jmeno v CLI
    std::string title;                   // anglicky, GUI prelozi
    std::string version;                 // verze modulu (jde do Producer)
    std::string parent;                  // prazdne = hlavni zalozka; jinak id kroku, pod kterym je modul podzalozkou
    int         order = 0;               // poradi mezi sourozenci
};

struct Slot {                            // jeden vstup nebo vystup kroku
    std::string role;                    // "tracking", "head_model"
    artifact::ArtifactType type;
    bool optional = false;
    bool many = false;                   // vice souboru na roli (vice videi, vice sledovani)
};

enum class StepState : uint8_t { Blocked, Ready, Running, Draft, Done, Stale, Failed };
// Blocked = chybi povinny vstup (nebo krok ohlasil, ze na tomto stroji neumi - s duvodem);
// Ready = vstupy jsou, vystup neni; Draft = vystup je rozpracovany; Done = vystup final a cerstvy;
// Stale = vystup vznikl z jine revize vstupu; Running = bezi uloha nebo sluzba kroku.

struct StepContext {                     // vse, co krok od okoli dostane - zadny jiny modul v tom neni
    io::Vfs&            vfs;
    std::string         work_dir;        // slozka kroku v projektu (jeho vnitrni soubory)
    std::map<std::string, std::vector<std::string>> inputs;   // role -> cesty k hlavickam artefaktu
    std::map<std::string, std::string>              outputs;  // role -> cesta, kam ma krok zapisovat
    tasks::JobManager&  jobs;
    artifact::Watcher&  watcher;         // zmeny vstupu za behu
};

class IWorkflowStep {
public:
    virtual ~IWorkflowStep() = default;
    // -- identita a kontrakty --
    virtual StepInfo          info() const = 0;
    virtual std::vector<Slot> inputs() const = 0;
    virtual std::vector<Slot> outputs() const = 0;
    // -- zivot kroku --
    virtual Status open(StepContext& context) = 0;          // nacti vstupy a rozpracovany stav; spust vlastni sluzby
    virtual void   close() = 0;                             // zastav sluzby, zapis posledni stav
    virtual StepState state(std::string* reason = nullptr) const = 0;   // vychozi vypocet: workflow::defaultState(...)
    // -- vystupni kontrakt: "zapec" vysledek jako final pro dalsi krok --
    virtual Status bake() = 0;
    // -- vlastni stranka (zalozka); krok bez GUI vraci false --
    virtual bool hasPage() const { return false; }
    virtual void onFrameBegin() {}
    virtual void draw(view::Ui& ui, view::Box area) {}
    // -- vstupni bod bez okna: stejna prace z prikazove radky a v testech --
    virtual int runHeadless(const std::vector<std::string>& args) = 0;   // 0 = uspech
};

class Registrar {                        // modul se prihlasi JEDNOU funkci, zadna samoregistrace statickymi objekty
public:
    using Factory = std::function<std::unique_ptr<IWorkflowStep>()>;
    void addStep(std::string id, Factory factory);
};
// void install_eye(ithaca::workflow::Registrar& r);      // pise modul

struct Link { std::string from_step, from_role, to_step, to_role; };   // vystup jednoho kroku = vstup druheho

class StepRegistry {                     // naplni se pri startu a pak se nemeni
public:
    void install(void (*install_fn)(Registrar&));
    std::vector<StepInfo> steps() const;                    // strom: hlavni kroky a jejich podzalozky, podle order
    std::unique_ptr<IWorkflowStep> create(const std::string& id) const;
    // Propojeni je EXPLICITNI (popis workflow aplikace); registr jen overi, ze typy a verze sedi.
    Status checkLinks(const std::vector<Link>& links) const;
};

StepState defaultState(const IWorkflowStep& step, const StepContext& context, bool running, std::string* reason);

// Hotovy vstupni bod: "<program> step <id> --in role=path [--in role=path ...] --out role=path [--work dir] [-- args kroku]".
int runStepCli(const StepRegistry& registry, int argc, char** argv);

} // namespace ithaca::workflow
```

Jak z toho aplikace skládá okno: `StepRegistry::steps()` → `ui.stepTabs(...)` se stavem každého kroku
(a podzáložkami tam, kde má krok podřízené moduly) → vybraný krok dostane plochu a kreslí si svou stránku.
Které výstupy plní které vstupy, říká **popis workflow aplikace** (seznam `Link`, typicky soubor
`workflow.json` v repozitáři aplikace) – nehádá se to podle formátu, takže dva moduly smějí vydávat stejný
formát (model hlavy z fitu a model hlavy upravený modulem oka) a je jasné, který kdo čte. Přidání modulu =
nový adresář + řádek v seznamu CMake + řádky v popisu workflow.

Krok bez vstupního artefaktu (import projektu) je prostě krok s prázdnými `inputs()`: cizí soubory (video,
fotky) přijme přes svou stránku a vydá k nim hlavičky. Krok, který na daném stroji neumí pracovat (chybí
zařízení pro trénink), vrací `Blocked` s důvodem.

Pravidla modulu (hlídá lint a test shody):
- modul vkládá jen knihovnu a sebe; **nikdy jiný modul** (v `layers.json` cílového repozitáře nemá žádný
  modul jiný modul mezi povolenými závislostmi). Sdílená knihovna více modulů je dovolená jako samostatná
  komponenta, kterou moduly smějí vkládat – není to spojení modulů;
- o sousedech ví jen přes formáty artefaktů z `docs/protocols/`; **žádný typ stavu služby neopouští modul**;
- vnitřní soubory si drží ve svém `work_dir` a nikdo jiný je nečte;
- stránka modulu vkládá jen `view`, `hooks` a hook vrstvu svého modulu;
- všechno, co jde z okna, jde i přes `runHeadless` (stejný kód, ne druhá implementace).

**Test shody kroku** (`testkit/step_conformance.h`, obdoba `ITHACA_CONFORMANCE_MAIN` z legacy): nad uloženou
sadou vstupů (`tests/fixtures/<krok>/`) ověří, že krok ohlásí `Ready`, `runHeadless` skončí nulou, vzniknou
právě deklarované výstupy, každý projde `artifact::validate` a nese v `inputs` revize a otisky skutečných
vstupů; po přepsání vstupu novou revizí je stav `Stale`; z rozpracovaného vstupu vznikne rozpracovaný výstup;
bez povinného vstupu `Blocked`; stránka se vykreslí do `RecordingUi` bez pádu. Linkuje jen modul, knihovnu
a `testkit`.

### 9.3 Jak se to potká s legacy

Kontrakt modulů v legacy (`sdk/registrar.h`, `instrument::Registry`, `cmake/IthacaModule.cmake`) je tentýž
vzor, jen starší a hudební:

| Vlastnost | Legacy dnes | Workflow v knihovně |
|---|---|---|
| přihlášení modulu | `install_<m>(sdk::Registrar&)` | `install_<m>(workflow::Registrar&)` |
| kdo je v sestavení | seznam `ITHACA_PLUGINS` v CMake → generovaný soubor | stejný generátor, seznam kroků |
| registr | plní se při startu, pak neměnný | totéž |
| modul nezná jiné moduly | hlídá `check-layers` | hlídá `layers.json` |
| normalizovaný soubor mezi částmi | banka `.ithaca` (`format`, `interpreter`, `version`), výběr modulu podle metadat | artefakt (`format`, `version`), propojení podle popisu workflow |
| atomický zápis, ověření | `bank::Builder::finish`, `Bank::check` | `artifact::write`, `artifact::validate` |
| test shody | `ITHACA_CONFORMANCE_MAIN` | `step_conformance.h` |

**Kde vede hranice D4 v legacy: nástroj → banka `.ithaca` → přehrávač.** To už dnes platí a nemění se.
Výslovně:

1. **Kroky uvnitř nástroje se soubory nespojují.** Editor sampleru má čtyři záložky nad **jednou živou
   relací** v paměti; logika stříhání se nemění a relace se mezi záložkami neukládá ani nenačítá. Nástroj je
   jeden modul. Poslech rozpracované banky jde záměrně pamětí (uvnitř nástroje), ne souborem.
2. **Hudební kontrakty zůstávají v legacy.** `IPlayEngine`, `IInstrumentLoader`, `fx` nejsou kroky workflow
   (engine je real-time objekt, ne krok „vstup → výstup“). `sdk::Registrar` zůstává, `workflow` ho nenahrazuje
   a legacy vrstvu `workflow` použít nemusí. Záložky nástroje si smí skládat z registru stránek, pokud chce.
3. **Banka zůstává binární kontejner mimo vrstvu `artifact`.** Knihovna k ní žádný adaptér nedává. Pokud
   legacy chce v indexu banky vést původ, vyhradí si v `sdk/bank` jména `producer` a `inputs` sama; levný
   otisk banky (hash indexu a tabulky bloků) je také věc legacy.
4. **Společný je jen generátor registru v CMake.** `ithaca_generate_registry(NAME … ITEMS … SIGNATURE …
   NAMESPACE … HEADER … LINK_PREFIX …)` pokryje registr modulů (`sdk::Registrar&`), registr efektů
   (`fx::Registry&`, pořadí položek = výchozí řetěz) i registr kroků: ověří, že položka existuje, převede
   jméno na identifikátor a připojí knihovny položek.
5. Sdílení kódu mezi nástroji téhož modulu (studio linkuje jádro extraktoru) a společná analytická knihovna
   pro dva extraktory je sdílení knihovny, ne spojení modulů – pravidla vrstev to dovolují.

## 10. Pořadí stavby

Každý milník se sám přeloží, má testy v `ctest`, stránku `docs/api/<vrstva>.md` s překládaným příkladem (kap. 1.6) a nerozbije předchozí. Rozsah je **odhad** (řádky
včetně testů; „převzato“ = přenos s úpravou jmen a vkládání, „nové“ = psané znovu).

| Milník | Obsah | Hotovo, když | Odhad |
|---|---|---|---|
| **M0 Kostra** | kořenový CMake, volby, cíle `3rd-party` (`-w`), `ithaca_add_tests`, `ithaca_add_executable`, prázdné `CMakeLists.txt` všech vrstev, `docs/layers.json` + lint `codemap.py` v CTestu (`test_layers`), `test_public_headers`, `test_headers`, `check-docs` (testy dokumentace), kostra `docs/`, `examples/hello-cli` | čistý build s vypnutým GUI i se zapnutým (SDL3 + ImGui se přeloží), `ctest` zelený | 600 ř. CMake, nové |
| **M1 Core** | `Result`, logger s MPSC frontou a flush vláknem, util, `config_dir`, `crash_handler`, `rt_priority`, i18n | přenesené testy `test_log`, `test_log_subscriber`, `test_config_dir`, `test_crash_handler` + nový test dvou RT zapisovatelů (TSan) | 2 600 ř., z toho asi 1 800 převzato |
| **M2 IO a artefakty** | `Vfs`, soubory, nativní adaptér, `MemVfs`, plochý JSON, předvolby, `LayeredConfig`, `Image`, hash; `artifact` (hlavička + přílohy, atomický zápis, `ThrottledWriter`, `Watcher`, validace, aktuálnost) | `test_file_handle`, `test_vfs`, `test_flat_json`, obrázek PNG tam a zpět; artefakt tam a zpět, poškozený a zastaralý artefakt, souběžný zápis a čtení bez rozepsané revize | 2 800 ř., asi 1 000 převzato |
| **M3 Kontrakty GUI** | `view/*` (geometrie, mřížka, styl, vstup, `Canvas`, `Ui`), `hooks/*`, `ProbeCanvas`, `RecordingUi`, `FakeRenderer` | `test_ui_grid`, test zapisujícího Ui; kontrakt je **pracovní**, ne zmrazený | 2 200 ř., asi 500 převzato |
| **M3b Brána O1** | zkušební přepis jedné skutečné stránky legacy a jednoho panelu editoru nad `view::Ui` a `Canvas` proti `RecordingUi` (dělají úseky legacy a avatar s agentem B); doplnění chybějících funkcí | obě stránky se přeloží bez ImGui, golden výpis odpovídá, seznam mezer je prázdný → **zmrazení `view::Ui` a `Canvas`**. Bez toho nezačne M7 ani práce na GUI aplikací | asi 600 ř. v knihovně + přepisy v aplikacích |
| **M4 Úlohy, služby, proces, workflow** | `JobManager` s výlučnými zámky (`replace_key`, `cancellable`, `may_abandon`), `Mailbox`, `Published`, `Service`; `Process` (POSIX, Windows jen přeložitelný kód), JSON Lines, `runProcessJob`, `WorkerProcess`; `workflow` (krok, registr se stromem a explicitním propojením, `runStepCli`, test shody, `ithaca_generate_registry`) | testy z kap. 7.7 bodů 1–3 a 5 zelené i pod TSan; ukázkové dva kroky `examples/hello-steps` spojené jen souborem projdou testem shody a běží z příkazové řádky | 3 800 ř., nové (vzor `tooling::Job`, `IthacaModule.cmake`) |
| **M5 Zvuk a MIDI** | porty, `Queue`, `parse`, jména portů, C vrstva, adaptéry, továrny, `examples/hello-audio` | `test_midi_queue`, `test_midi_channel`, testy bez zařízení; tón na výchozím výstupu ručně | 1 500 ř., asi 900 převzato |
| **M6 Render a okno** | `IRenderer` + OpenGL 3.3, `runApp`, okno, téma, písma, `AppServices`, snímek okna, implementace `Canvas`, `examples/hello-gui` | okno s plátnem a textem ve všech motivech, PNG snímek, headless běh v testu | 3 000 ř., asi 1 500 převzato |
| **M7 Widgety** | celá sada z kap. 5.4, dialogy, obrázky, `ImageCache`, fronta aktualizací textur s rozpočtem, `logView`, `paramPanel`, `jobList`, `beginLocked`, `folderBrowser`, `NamedLayout` | ukázková galerie `examples/widget-gallery` (včetně souběžných úloh a živé textury) + golden výpisy všech widgetů + test zamykání a hlídač zamrznutí (kap. 7.7 body 4 a 6); **podmínka zahájení: M3b** | 5 000 ř., asi 2 000 převzato |
| **M8 3D** | `view3d_core` (kamera, stereo, paprsek, BVH), `Viewport` (vrstvy sítí, UV po rozích, značky s omezením tahu, `overlay`, pozadí s výřezem, `renderToImage`), stereo panel, `examples/hello-viewport` | testy matematiky stereo, pickingu a omezení tahu; `renderToImage` v headless testu; ukázka: texturovaná síť + body, tah bodu v rovině, split-screen; náhled uživateli | 2 800 ř., asi 300 převzato |
| **M9 Dokončení** | video port (asynchronní rozhraní + falešný adaptér pro test), `check-app-includes`, `docs/README.md`, `guides/`, mapa kódu, odstranění úryvků z `architecture.md`, kontrola Windows větví čtením, verze API `0.1` | oba cílové projekty knihovnu připojí přes `add_subdirectory` | 500 ř. |

Celkem asi **25 000 řádků**, z toho zhruba 8 000 převzatých. Největší nejistota je M7; proto je před ním
tvrdá brána M3b (viz O1). Proti revizi 1 se milníky neposunuly v pořadí, přibyl M3b a narostly M2 a M8.

**Co lze dělat souběžně** (po M0, který dělá jeden agent a založí všechny adresáře a `CMakeLists.txt`,
takže se agenti nepotkají v souborech; kořenový `CMakeLists.txt` a tabulku vrstev mění jen koordinátor):

| Agent | Pořadí | Adresáře (výhradně jeho) |
|---|---|---|
| A – základ | M1 → M2 → M4 | `{include/ithaca,src,tests}/{core,log,util,io,artifact,tasks,process,workflow}` |
| B – GUI | M3 → M3b (s úseky legacy a avatar) → M6 → M7 | `…/{view,hooks,gui,render,testkit}` kromě `testkit/mem_vfs.h` (ten patří A, vzniká s `io` v M2) |
| C – zařízení a 3D | M5 → `view3d_core` (část M8) → po M6 `Viewport` → M9 video port | `…/{audio,midi,video,view3d}` |

Rozdělení pro tři agenty se proti revizi 1 **nezměnilo** (stejné adresáře); přibyla jen brána M3b u agenta B
a sledování artefaktů (`artifact::Watcher`) u agenta A. Agent B může M6 stavět souběžně s M3b; na M3b čeká až M7.

Závislosti mezi agenty: B potřebuje od A `Result`, `log`, `io::Image` (hotové po M2; do té doby pracuje na
čistých hlavičkách M3). A potřebuje od B hlavičky `hooks/jobs.h` a `hooks/service.h` (malé; vzniknou jako první krok M3,
aby M4 nečekal). C potřebuje od B `IRenderer` a `Ui` (M6) až pro `Viewport`. Migrace legacy může
začít po M1 + M2 + M3 + M5 (M4 potřebuje až pro nástroje); přepis editoru na moduly kroků potřebuje M2 + M3 + M4 (jádra, moduly, CLI, testy bez GUI); GUI obou aplikací až po M7.

---

## 11. Otevřené otázky a rizika

Rozhodnuté otázky z první revize (rozhodnutí K1, D5) jsou uvedené jen stručně, aby bylo vidět, co platí.

**Rozhodnuto:**
- *O2 cizí kód*: `stb_image`, `stb_image_write` a `glad` jsou v `3rd-party`. Zápis 16bitového PNG `stb` neumí –
  export plátna v 16 bitech jde přes Python; `io::savePng` je jen 8bitový.
- *O3 chyby*: nové API `Result<T>`; převzaté porty si nechají `bool + err`, dokud se nepřepisují.
- *O4 parametry*: knihovna zůstává obecná (`hooks::IParamSet`, doplněný podle kontroly legacy), legacy si
  napíše adaptér nad `params::IParamPage`.
- *O11, O12 návaznost*: uvnitř modulu snímky v paměti, mezi moduly jen soubory s průběžným zápisem (D5).
- *O13 banky*: banka `.ithaca` zůstává mimo vrstvu `artifact` (kap. 9.3).

**Otevřené:**

**O1 – Rozsah přepisu GUI a věrnost vzhledu (největší riziko, tvrdá brána).** Podle měření koordinátora má
starý kód asi 2 300 volání ImGui (zhruba 120 různých funkcí) a hodně vlastního kreslení. Sada widgetů a
plátno jsou po dvou křížových kontrolách úplnější, ale stále odvozené z inventury, ne z přepisu. Proto
milník M3b: zkušební přepis jedné skutečné stránky legacy a jednoho panelu editoru; bez něj se kontrakt
`view::Ui` nezmrazí a M7 ani práce na GUI aplikací nezačne.

**O5 – `.npy/.npz`, `.obj`.** Zůstávají v editoru; do knihovny jen obecný hash. Přehodnotit, až budou přílohy
artefaktů v obou projektech.

**O6 – Odstranění `compact()` z plátna** a nové čistě virtuální metody plátna znamenají úpravu `ProbeCanvas`,
testů shody a golden otisků v legacy. Moduly samy změnu nepocítí.

**O7 – Windows.** Vše pro Windows (procesy, dialogy, manifest, MMCSS, přejmenování souboru přes otevřený
soubor u atomického zápisu) se zde jen píše a čte, neověřuje. Největší neznámé: uvozování příkazové řádky,
Job Object a chování přejmenování, když čtenář právě drží starou přílohu otevřenou.

**O8 – RT logger.** MPSC fronta zachovává pořadí jen v rámci jednoho vlákna. `logRT` smějí volat jen vlákna
s real-time prioritou; zapisovatel přerušený uprostřed zápisu by zdržel čtenáře a zprávy audio vlákna by se
zahazovaly. Čtení čekajících záznamů z obsluhy pádu je „nejlepší snaha“ (rozepsaný záznam se přeskočí).

**O9 – Tempo snímků a efekty přehrávače.** Regulátor záře potřebuje změřené časy snímku (doplněno jako
`FrameStats`), vlna na pozadí síť s barvou ve vrcholu a vrstvu pozadí (doplněno). Zda to stačí na věrný
vzhled, ukáže až M3b.

**O10 – Stereo.** Mockup vykresluje scénu dvakrát a používá off-axis projekci; skutečný 3D hardware může
chtít jiné rozložení obrazu nebo zkreslení čoček. Odhad bez zařízení.

**O14 – Cena průběžného zápisu (důsledek D5).** Přepsat plátno 4096×4096 jednou za pár sekund znamená
zapsat desítky MB a navazující modul je musí znovu načíst a nahrát jako texturu. Návrh to mírní (příloha se
nepřepisuje, když se nezměnila; rozpočet nahrávání textur), ale jemnější než „celá příloha“ to neumí – dělení
plátna na dlaždice nebo zápis jen změněných segmentů je věc formátu modulu. Skutečnou odezvu je třeba změřit
na prvním modulu, který to použije; do té doby je odstup 2 s odhad.

**O15 – HEIC.** `io::loadImage` umí PNG a JPG. Fotky HEIC (iPhone) dnes editor přijímá přes macOS ImageIO;
návrh počítá s volitelným dekodérem jen na macOS, na Windows se HEIC odmítne s jasnou chybou. Pokud to
nestačí, převod musí dělat Python.
