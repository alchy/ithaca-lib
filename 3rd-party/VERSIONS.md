# 3rd-party – cizí závislosti `ithaca-lib`

Zdrojové kódy cizích knihoven leží přímo v této složce a jsou součástí Gitu. Nic se
nestahuje při překladu ani skriptem. Soubory se **neupravují**; přizpůsobení se dělá
vně (CMake, obaly v knihovně).

| Knihovna | Verze | Původ | Licence | Co je zkopírováno |
|---|---|---|---|---|
| Dear ImGui | v1.91.9b | github.com/ocornut/imgui (tag) | MIT (`imgui/LICENSE.txt`) | jádro, backendy `imgui_impl_sdl3` a `imgui_impl_opengl3`, `misc/` |
| SDL3 | release-3.4.14 | github.com/libsdl-org/SDL (tag) | zlib (`sdl3/LICENSE.txt`) | `CMakeLists.txt`, `cmake/`, `include/`, `src/` (bez testů, příkladů a dokumentace) |
| miniaudio | 0.11.21 | github.com/mackron/miniaudio (tag) | MIT-0 / public domain (`miniaudio/LICENSE`) | `miniaudio.h` |
| RtMidi | 6.0.0 | github.com/thestk/rtmidi (tag) | MIT-like (`rtmidi/LICENSE`) | `RtMidi.cpp`, `RtMidi.h` |
| nlohmann/json | v3.11.3 | github.com/nlohmann/json (release) | MIT (`nlohmann_json/LICENSE.MIT`) | `nlohmann/json.hpp` |
| doctest | v2.4.11 | github.com/doctest/doctest (tag) | MIT (`doctest/LICENSE.txt`) | `doctest.h` |
| pocketfft | (kopie z ithaca-legacy `main` cc676b7) | gitlab.mpcdf.mpg.de/mtr/pocketfft | BSD-3 (`pocketfft/LICENSE.md`) | hlavičková FFT |
| Eigen | 3.4.0 | gitlab.com/libeigen/eigen (tag) | MPL2 (`eigen/COPYING.MPL2`); překládá se s `EIGEN_MPL2_ONLY` | `Eigen/`, licence |
| stb | stb_image v2.34, stb_image_write v1.19 | github.com/nothings/stb (master, 2026-12-06) | MIT / public domain (`stb/LICENSE`) | `stb_image.h` (čtení PNG/JPG do textur), `stb_image_write.h` (zápis PNG, jen 8 bitů na kanál) |
| glad | generováno glad2 2.0.8, `--api gl:core=3.3`, generátor C | glad.sh | (WTFPL OR CC0-1.0) AND Apache-2.0 (v hlavičkách) | `include/glad/gl.h`, `include/KHR/khrplatform.h`, `src/gl.c` – zavaděč OpenGL 3.3 core (potřeba na Windows) |
| Mermaid | 11.4.1 | cdn.jsdelivr.net/npm/mermaid (dist) | MIT (`mermaid/LICENSE`) | `mermaid.min.js` – kreslí mapu kódu ve webGUI orchestrátoru (lokálně, bez CDN) |
| Inter | (legacy cc676b7) | rsms.me/inter | OFL 1.1 (`fonts/OFL-Inter.txt`) | Regular, Medium, Light |
| JetBrains Mono | (legacy cc676b7) | jetbrains.com/mono | OFL 1.1 (`fonts/OFL-JetBrainsMono.txt`) | Regular |
| Barlow Condensed | (legacy cc676b7) | github.com/jpt/barlow | OFL 1.1 (`fonts/OFL-BarlowCondensed.txt`) | Bold, Light |

## Odkud kopie pocházejí

- ImGui, SDL3, nlohmann/json, doctest a písma: z vendorované kopie
  `ithaca-avatar3/native/third-party` (ta vznikla z ithaca-legacy `main` cc676b7, verze připnuté
  v jeho `tools/fetch-third-party.sh`).
- pocketfft: z `ithaca-legacy/third-party/pocketfft`.
- miniaudio, RtMidi: jednorázově staženy 2026-12-06 z oficiálních tagů ve verzích, které
  připíná `tools/fetch-third-party.sh` v ithaca-legacy.
- Eigen: 3.4.0 stažen 2026-12-06 z oficiálního tagu. Starý legacy připínal 3.3.7, ten se ale
  v C++20 na současném překladači nepřeloží; povýšení rozhodl uživatel.

Video: knihovna nese jen rozhraní (port) pro čtení snímků; implementace je v aplikaci
(Python + OpenCV), proto tu žádná video knihovna není.

## Aktualizace

Zkopírovat novou verzi ze stejného zdroje, upravit tabulku, přeložit vše včetně GUI a pustit testy.
