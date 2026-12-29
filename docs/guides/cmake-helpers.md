# Pomocné funkce CMake pro aplikace

Aplikace, která knihovnu připojila přes `add_subdirectory`, dostane spolu s cíli `ithaca::*` i funkce
z `cmake/IthacaLib.cmake`. Tento průvodce popisuje tři, které slibuje
[`architecture.md`](../architecture.md) (kap. 1.2, 1.5 a 9.3): spustitelný program, kontrolu verze
knihovny a generovaný registr. Malý úplný příklad je v `tests/cmake/` (v sestavení knihovny) a
`tests/cmake/consumer/` (cizí projekt).

```cmake
set(ITHACA_LIB_WITH_AUDIO OFF)                                   # volby před připojením
add_subdirectory(${ITHACA_LIB_DIR} ${CMAKE_BINARY_DIR}/ithaca-lib EXCLUDE_FROM_ALL)
ithaca_lib_require(VERSION 0.1)
message(STATUS "ithaca-lib ${ITHACA_LIB_FOUND_VERSION}")
```

## `ithaca_lib_require(VERSION x.y[.z])`

Zkontroluje verzi knihovny proti požadavku aplikace. Verzi čte z jediného zdroje pravdy,
`include/ithaca/core/version.h`.

- Projde, když má knihovna **stejnou hlavní verzi** a je stejná nebo novější.
- Jinak konfigurace skončí chybou, která řekne, jakou verzi knihovna má, jakou aplikace chce a co
  udělat (aktualizovat knihovnu, nebo upravit aplikaci).
- Nastaví `ITHACA_LIB_FOUND_VERSION` ve volajícím rozsahu – wrapper ji zapíše do logu.

Nahrazuje ruční čtení verze v `cmake/FindIthacaLibDir.cmake` cílových repozitářů (hledání složky
knihovny tam zůstává – to je věc aplikace a jejího wrapperu).

## `ithaca_add_executable(<jméno> [GUI] [NO_DEFAULTS] SOURCES … [DEPS …] [OUTPUT_DIR <složka>])`

| Argument | Význam |
|---|---|
| `SOURCES` | zdrojové soubory (povinné) |
| `DEPS` | knihovny k přilinkování (`PRIVATE`) |
| `GUI` | přilinkuje `ithaca::gui` (samostatné okno nad SDL3 + OpenGL 3.3); bez `ITHACA_LIB_WITH_GUI` je to chyba konfigurace. Pro vložený pohled bez SDL3 a OpenGL (DAW pluginy) se používá `ithaca::gui_embedded` přímo v `DEPS` / `target_link_libraries` bez příznaku `GUI` |
| `NO_DEFAULTS` | nenastaví standard jazyka a varování knihovny (`ithaca_target_defaults`) – pro aplikaci s vlastními volbami překladu (legacy: bitová shoda zvuku závisí na jejích volbách) |
| `OUTPUT_DIR` | kam program uložit, například `${PROJECT_BINARY_DIR}`, kde ho hledá wrapper |

Na Windows přidá ke zdrojům `cmake/win/utf8.manifest`: kódová stránka procesu je UTF-8 (cesty a
texty s diakritikou v `argv`, `fopen`, `std::filesystem`) a program smí používat dlouhé cesty.
Podsystém okna se nenastavuje – program má obyčejný `main()`.

**Zdvojené knihovny.** Knihovna aplikace, která sama linkuje `ithaca::gui` (např. stránky editoru), spolu
s volbou `GUI` dávala `libithaca_gui.a` a `libithaca_core.a` na řádek linkeru dvakrát a nový linker
Apple (Xcode 15+) hlásil `ld: warning: ignoring duplicate libraries`. `ithaca_add_executable` i
`ithaca_add_test` proto program zakládají s politikou CMake `CMP0156 NEW` (CMake 3.29+: řádek linkeru
se prořeže podle schopností linkeru) – jen pro svůj program, politiky aplikace se nemění. Se starším
CMake se na macOS potlačí jen hláška (`-no_warn_duplicate_libraries`, když ji linker zná). Ověřuje
`test_cmake_gui_app` (knihovna nad `ithaca::gui` + `GUI`) a `examples/hello-gui`; varování by se
objevilo v logu překladu.

S MSVC ověřeno (stejný manifest dostávají i testy z `ithaca_add_test`, hlídá ho `test_util_utf8_path`).
Manifest jako zdrojový soubor slučuje jen MSVC; MinGW by potřeboval soubor `.rc` (neověřeno). Manifest platí od Windows 10 verze 1903.

```cmake
ithaca_add_executable(ithaca-editor GUI SOURCES app/main.cpp DEPS editor_pages ithaca::tasks)
ithaca_add_executable(ithaca-legacy-cli NO_DEFAULTS SOURCES cli/main.cpp DEPS ithaca_legacy::player
                      OUTPUT_DIR "${PROJECT_BINARY_DIR}")
ithaca_legacy_target_defaults(ithaca-legacy-cli)                # vlastní volby aplikace
```

## `ithaca_generate_registry(…)`

Z výčtu položek (moduly, efekty, kroky workflow) vygeneruje zdroj a statickou knihovnu s funkcí,
která **v pořadí z CMake** zavolá přihlašovací funkci každé položky. Žádná samoregistrace statickými
objekty – linker by je ze statické knihovny zahodil a seznam by nebyl vidět.

| Argument | Význam |
|---|---|
| `NAME` | jméno vytvořené knihovny (STATIC) |
| `ITEMS` | položky v pořadí volání; smí být prázdné |
| `SIGNATURE` | typ parametru přihlašovací funkce, například `"ithaca::sdk::Registrar&"` |
| `NAMESPACE` | jmenný prostor funkcí položek: `void <ns>::install_<položka>(<SIGNATURE>)` |
| `INSTALL_ALL` | plné jméno generované funkce `void <fn>(<SIGNATURE>)` |
| `ENTRIES`, `ENTRY_TYPE` | volitelně tabulka `const std::vector<ENTRY_TYPE>& <fn>()` s řádky `{"jméno", &funkce}` |
| `HEADER` | hlavičky vložené do generovaného zdroje (typy a deklarace generovaných funkcí) |
| `FUNCTION_PREFIX` | předpona funkcí položek (výchozí `install_`) |
| `AVAILABLE` | volitelně všechny existující položky; položka mimo seznam je chyba s výčtem dostupných |
| `LINK_PREFIX` | každá položka má vlastní knihovnu `<předpona><položka>`; přilinkuje se (chybějící cíl je chyba) |
| `LINK` | další knihovny registru (například jedna knihovna se všemi položkami) |
| `ALIAS` | volitelný alias knihovny |

Jméno položky se převede na identifikátor C++ (`beta-two` → `install_beta_two`); v tabulce zůstává
původní jméno. Knihovna registru nemá vnucené volby překladu – volající jí smí doplnit vkládací
cesty i vlastní volby. Registr se generuje **až po přidání všech položek** (kontroluje existenci
jejich cílů).

Oba registry `ithaca-legacy` (dosud vlastní `ithaca_generate_registries` v `cmake/IthacaModule.cmake`)
jsou dvě volání:

```cmake
# moduly: každý ve vlastní knihovně, tabulka jméno -> funkce
get_property(_all GLOBAL PROPERTY ITHACA_ALL_PLUGINS)
ithaca_generate_registry(
    NAME ithaca_legacy_builtin_plugins
    ITEMS ${ITHACA_PLUGINS}
    AVAILABLE ${_all}
    SIGNATURE "ithaca::sdk::Registrar&"
    NAMESPACE ithaca::plugins
    INSTALL_ALL ithaca::instrument::installBuiltinPlugins
    ENTRIES ithaca::instrument::builtinPlugins
    ENTRY_TYPE ithaca::sdk::Plugin
    HEADER ithaca_legacy/runtime/builtin_plugins.h
    LINK_PREFIX ithaca_legacy_plugin_)

# efekty: všechny v jedné knihovně, pořadí položek = výchozí řetěz
ithaca_generate_registry(
    NAME ithaca_legacy_builtin_effects
    ITEMS ${ITHACA_EFFECTS}
    SIGNATURE "ithaca::fx::Registry&"
    NAMESPACE ithaca::effects
    INSTALL_ALL ithaca::fx::installBuiltinEffects
    HEADER ithaca_legacy/runtime/builtin_effects.h
    LINK ithaca_legacy::effects)

target_include_directories(ithaca_legacy_builtin_plugins PUBLIC "${PROJECT_SOURCE_DIR}/host/include")
target_include_directories(ithaca_legacy_builtin_effects PUBLIC "${PROJECT_SOURCE_DIR}/host/include")
```

Registr kroků workflow je totéž se `SIGNATURE "ithaca::workflow::Registrar&"` a funkcí, kterou
aplikace předá `StepRegistry::install`.

## Vložený pohled (`ithaca::gui_embedded`) a křížový překlad pro Windows

Pro DAW pluginy (AUv3 / AU / VST3) a další nativní hostitele, kteří vkládají `view::IApp` do cizího
okna (`NSView*` na macOS, `HWND` na Windows) **bez SDL3 a bez OpenGL**, slouží cíl
`ithaca::gui_embedded` nad sdíleným jádrem `ithaca::gui_core` (podrobnosti v
[`api/gui.md`](../api/gui.md)):

```cmake
# Plugin (SHARED / MODULE / .appex): bez SDL3 a OpenGL; na macOS Metal (-fapplication-extension),
# na Windows Win32 + Direct3D 11.
target_link_libraries(my_plugin_editor PRIVATE ithaca::gui_embedded)
```

Křížový překlad pro Windows (`x86_64`) z macOS využívá toolchain
`cmake/toolchains/mingw-w64-x86_64.cmake` a přenosný skript generování písem
`cmake/RunFontEmbed.cmake` (funguje i při `CMAKE_CROSSCOMPILING`):

```bash
./ithaca-lib-run.sh cross-windows
# případně ručně:
cmake -S . -B build-win-cross -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-x86_64.cmake
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_cmake_helpers` | program postavený těmito funkcemi: pořadí volání, tabulka, jméno s pomlčkou, prázdný registr, verze z `ithaca_lib_require` |
| `test_cmake_consumer` | cizí projekt s `add_subdirectory` (všechny volby vypnuté) se nakonfiguruje: dva registry jako v legacy, `NO_DEFAULTS`, `OUTPUT_DIR`, alias |
| `test_cmake_consumer_bad_item` | neexistující položka registru zastaví konfiguraci |
| `test_cmake_require_ok`, `_newer`, `_major`, `_malformed` | kontrola verze projde / odmítne novější, jinou hlavní a špatně zapsanou verzi |
