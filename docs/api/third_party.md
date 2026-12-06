# Cizí knihovny (`3rd-party/`)

## Účel

Cizí zdrojové kódy leží ve složce `3rd-party/` beze změn a jsou součástí Gitu; překlad nic
nestahuje. Verze, původ a licence jsou v [`3rd-party/VERSIONS.md`](../../3rd-party/VERSIONS.md).
Cíle CMake pro ně definuje soubor `cmake/ThirdParty.cmake` (mimo `3rd-party/`).

## Cíle CMake

Skutečná jména cílů mají předponu `ithaca_3p_`, aby se nesrazila se jmény v aplikacích; používají
se aliasy z tabulky.

| Alias | Druh | Knihovna | Staví se | Kdo ho smí linkovat |
|---|---|---|---|---|
| `ithaca::json` | INTERFACE | nlohmann/json | vždy | knihovna i aplikace |
| `ithaca::pocketfft` | INTERFACE | pocketfft (jednovláknově, `POCKETFFT_NO_MULTITHREADING`) | vždy | aplikace (legacy); knihovna ho nepoužívá |
| `ithaca::eigen` | INTERFACE | Eigen (`EIGEN_MPL2_ONLY`) | vždy | aplikace (legacy); knihovna ho nepoužívá |
| `ithaca::3p_doctest` | INTERFACE | doctest | vždy | testy (přes `ithaca::test_main`) |
| `ithaca::3p_stb` | INTERFACE | stb_image, stb_image_write | vždy | jen adaptér obrázků ve vrstvě `io` |
| `ithaca::3p_miniaudio` | INTERFACE | miniaudio | `ITHACA_LIB_WITH_AUDIO` | jen adaptér ve vrstvě `audio` |
| `ithaca::3p_rtmidi` | STATIC | RtMidi (CoreMIDI na macOS, WinMM na Windows) | `ITHACA_LIB_WITH_MIDI` | jen adaptér ve vrstvě `midi` |
| `ithaca::3p_glad` | STATIC | glad, OpenGL 3.3 core | `ITHACA_LIB_WITH_GUI` | jen vrstva `render` |
| `SDL3::SDL3-static` | STATIC | SDL3 (vlastní `CMakeLists.txt`) | `ITHACA_LIB_WITH_GUI` | jen vrstva `gui` |
| `ithaca::3p_imgui` | STATIC | Dear ImGui + backendy `sdl3` a `opengl3` | `ITHACA_LIB_WITH_GUI` | jen vrstva `gui` |

Cíle s `3p_` v názvu jsou vnitřní detail knihovny: vrstvy je linkují jako `PRIVATE` a žádná veřejná
hlavička z `include/ithaca/` cizí hlavičku nevkládá (architecture.md, kap. 0.2 bod 3).

## Pravidla

- Do `3rd-party/` se nezapisuje. Přizpůsobení se dělá definicemi a volbami v `cmake/ThirdParty.cmake`.
- Hlavičky cizích knihoven se přidávají jako `SYSTEM`, překládané cizí cíle mají varování vypnutá
  (`-w`, MSVC `/w`). Vlastní kód se překládá s `-Wall -Wextra` (MSVC `/W4`).
- Hlavičkové knihovny s implementací v makru (`STB_IMAGE_IMPLEMENTATION`,
  `STB_IMAGE_WRITE_IMPLEMENTATION`, `MINIAUDIO_IMPLEMENTATION`) smí implementaci vložit právě jeden
  `.cpp` – adaptér příslušné vrstvy. Do vzniku adaptérů to dělají jen smoke testy.

## Známé obezličky

| Knihovna | Problém | Řešení (mimo `3rd-party/`) |
|---|---|---|
| Eigen 3.3.7 | používá `std::result_of`, které C++20 odstranilo; s novým libc++ se nepřeloží | definice `EIGEN_HAS_STD_RESULT_OF=0` na cíli `ithaca::eigen` (Eigen použije vlastní náhradu) |
| RtMidi | na Windows přidává ke jménu portu pořadové číslo | definice `RTMIDI_DO_NOT_ENSURE_UNIQUE_PORTNAMES`; jedinečnost jmen řeší vrstva `midi` |
| SDL3 | podsystémy, které knihovna nepoužívá | vypnuto `SDL_AUDIO`, `SDL_CAMERA`, `SDL_SENSOR`, `SDL_HAPTIC`, testy, příklady a instalace; joystick zůstává (potřebuje ho backend ImGui) |
| ImGui / OpenGL na macOS | OpenGL je označené jako zastaralé | definice `GL_SILENCE_DEPRECATION` na cíli ImGui |

## Testy

Smoke testy v `tests/third_party/` (`test_third_party_*`) ověřují, že se každá knihovna přeloží,
slinkuje a základní volání funguje. Popis je v [README.md](../README.md).
