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
| Mbed TLS | 3.6.8 (řada 3.6 LTS) | github.com/Mbed-TLS/mbedtls (release `mbedtls-3.6.8`, archiv `mbedtls-3.6.8.tar.bz2`, SHA-256 `bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b`) | Apache-2.0 OR GPL-2.0-or-later; používáme Apache-2.0 (`mbedtls/LICENSE`) | `include/` (`mbedtls/`, `psa/`), `library/*.c` a `*.h` (včetně generovaných souborů z archivu), `LICENSE`, `README.md`; bez testů, programů, dokumentace, skriptů, `3rdparty/` (everest, p256-m – vypnuté) a vlastního CMake. Staví se jen s `ITHACA_LIB_WITH_APSSH` |
| libssh | 0.12.2 | libssh.org (archiv `https://www.libssh.org/files/0.12/libssh-0.12.2.tar.xz`, SHA-256 `49560f677d96e3706a904ac2de1116e25f3680937d51e5c92198fcba4a1c1e9f`, podpis GPG klíčem vydání libssh `88A2 28D8 9B07 C2C7 7D0C 7809 03D5 DF8C FDD3 E8E7`) | **LGPL-2.1** (`libssh/COPYING`), části BSD (`libssh/BSD`) | `include/libssh/`, `src/*.c` a `*.h`, `src/external/`, `src/threads/`, `COPYING`, `BSD`, `AUTHORS`, `README`, `README.mbedtls`; bez testů, příkladů, dokumentace a vlastního CMake. Staví se jen s `ITHACA_LIB_WITH_APSSH_SSH`, **staticky** do programu `apssh` a sdílené knihovny `apssh` |
| KCP | 1.7.1 | github.com/skywind3000/kcp (tag; SHA-256 `ikcp.c` b476f4ae41b555f28e819f3a6f34b7e2307c93e17875b4864a8f5fc217f67f60, `ikcp.h` f04f978a0893a8209d7b82095d19c38cefcf8f30bc932a85bb7fa53b33f9e76c) | MIT (`kcp/LICENSE`) | `ikcp.c`, `ikcp.h`, `LICENSE` - spolehliva vrstva nad UDP pro primou cestu. Stavi se jen s `ITHACA_LIB_WITH_APSSH` |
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
- Mbed TLS: 3.6.8 stažen 2026-12-13 z oficiálního vydání na GitHubu (kontrolní součet ověřen proti
  `mbedtls-3.6.8-sha256sum.txt`). Záměrně řada **3.6 LTS**, ne 4.x: libssh, která přijde později,
  potřebuje řadu 3. Konfigurace je mimo `3rd-party/` v `src/crypto/mbedtls/ithaca_mbedtls_config.h`:
  PSA Crypto a od transportu apssh i **klient TLS 1.3 / 1.2** se čtením certifikátů X.509 (jen
  zapnuté moduly v konfiguraci; soubory v `3rd-party/mbedtls/` se nezměnily). Co je zapnuté a co
  ne, popisuje `docs/api/third_party.md`.
- libssh: 0.12.2 stažen 2026-12-13 z oficiálního místa projektu (libssh.org); ověřen kontrolní
  součet SHA-256 i podpis archivu klíčem vydání libssh. Archiv byl rozbalen do prázdné složky mimo
  repozitář a žádný jeho skript se nespouštěl; zkopírovány jsou jen zdrojové soubory, **beze změny**.
  Vlastní CMake libssh se nepoužívá – cíl je v `cmake/ThirdParty.cmake`, ručně psaná konfigurace
  a pomocné soubory jsou mimo `3rd-party/` v `src/apssh/ssh/libssh/` (`config.h`,
  `libssh/libssh_version.h` – vyplněná šablona `libssh_version.h.cmake` z libssh, proto pod LGPL –,
  `threads_mbedtls.c`). Kryptografii libssh dělá **stejná kopie Mbed TLS jako komponentě `crypto`**;
  sestavení s SSH k její konfiguraci přidává doplněk `src/crypto/mbedtls/ithaca_mbedtls_ssh_config.h`
  (zámky vláken, SHA-1, MD5, CTR, zápis klíčů). **Licence:** libssh se linkuje **staticky** do
  programu `apssh` a do sdílené knihovny `apssh` (rozhodnutí uživatele 2026-12-13: zdroje celého
  programu jsou veřejné). LGPL-2.1 §6 to dovoluje, když příjemce dostane text licence, upozornění,
  že program libssh obsahuje, a zdroje celého programu s postupem sestavení na přesném commitu, aby
  si mohl libssh upravit a program slinkovat znovu. Co přesně přiložit: `docs/api/third_party.md`,
  část libssh.
- Eigen: 3.4.0 stažen 2026-12-06 z oficiálního tagu. Starý legacy připínal 3.3.7, ten se ale
  v C++20 na současném překladači nepřeloží; povýšení rozhodl uživatel.

Video: knihovna nese jen rozhraní (port) pro čtení snímků; implementace je v aplikaci
(Python + OpenCV), proto tu žádná video knihovna není.

## Aktualizace

Zkopírovat novou verzi ze stejného zdroje, upravit tabulku, přeložit vše včetně GUI a pustit testy.
