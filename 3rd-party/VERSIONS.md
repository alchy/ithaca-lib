# 3rd-party – cizí závislosti `ithaca-lib`

Zdrojové kódy cizích knihoven leží přímo v této složce a jsou součástí Gitu. Nic se
nestahuje při překladu ani skriptem. Soubory se **neupravují**; přizpůsobení se dělá
vně (CMake, obaly v knihovně).

| Knihovna | Verze | Původ | Licence | Co je zkopírováno |
|---|---|---|---|---|
| Dear ImGui | v1.91.9b | github.com/ocornut/imgui (tag) | MIT (`imgui/LICENSE.txt`) | jádro, backendy `imgui_impl_sdl3`, `imgui_impl_opengl3`, `imgui_impl_metal` (macOS), `imgui_impl_win32` a `imgui_impl_dx11` (Windows), `misc/` |
| SDL3 | release-3.4.14 | github.com/libsdl-org/SDL (tag) | zlib (`sdl3/LICENSE.txt`) | `CMakeLists.txt`, `cmake/`, `include/`, `src/` (bez testů, příkladů a dokumentace) |
| miniaudio | 0.11.21 | github.com/mackron/miniaudio (tag) | MIT-0 / public domain (`miniaudio/LICENSE`) | `miniaudio.h` |
| RtMidi | 6.0.0 | github.com/thestk/rtmidi (tag) | MIT-like (`rtmidi/LICENSE`) | `RtMidi.cpp`, `RtMidi.h` |
| nlohmann/json | v3.11.3 | github.com/nlohmann/json (release) | MIT (`nlohmann_json/LICENSE.MIT`) | `nlohmann/json.hpp` |
| doctest | v2.4.11 | github.com/doctest/doctest (tag) | MIT (`doctest/LICENSE.txt`) | `doctest.h` |
| pocketfft | (kopie z ithaca-legacy `main` cc676b7) | gitlab.mpcdf.mpg.de/mtr/pocketfft | BSD-3 (`pocketfft/LICENSE.md`) | hlavičková FFT |
| Eigen | 3.4.0 | gitlab.com/libeigen/eigen (tag) | MPL2 (`eigen/COPYING.MPL2`); překládá se s `EIGEN_MPL2_ONLY` | `Eigen/`, licence |
| stb | stb_image v2.34, stb_image_write v1.19 | github.com/nothings/stb (master, 2026-12-06) | MIT / public domain (`stb/LICENSE`) | `stb_image.h` (čtení PNG/JPG do textur), `stb_image_write.h` (zápis PNG, jen 8 bitů na kanál) |
| glad | generováno glad2 2.0.8, `--api gl:core=3.3`, generátor C | glad.sh | (WTFPL OR CC0-1.0) AND Apache-2.0 (v hlavičkách) | `include/glad/gl.h`, `include/KHR/khrplatform.h`, `src/gl.c` – zavaděč OpenGL 3.3 core (potřeba na Windows) |
| Mermaid | 11.4.1 | cdn.jsdelivr.net/npm/mermaid (dist) | MIT (`../orchestrator/static/vendor/mermaid/LICENSE`) | `mermaid.min.js` – kreslí mapu kódu ve webGUI orchestrátoru (lokálně, bez CDN). Neleží zde, ale u nástroje, který ji používá: `orchestrator/static/vendor/mermaid/` |
| Mbed TLS | 3.6.8 (řada 3.6 LTS) | github.com/Mbed-TLS/mbedtls (release `mbedtls-3.6.8`, archiv `mbedtls-3.6.8.tar.bz2`, SHA-256 `bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b`) | Apache-2.0 OR GPL-2.0-or-later; používáme Apache-2.0 (`mbedtls/LICENSE`) | `include/` (`mbedtls/`, `psa/`), `library/*.c` a `*.h` (včetně generovaných souborů z archivu), `LICENSE`, `README.md`; bez testů, programů, dokumentace, skriptů, `3rdparty/` (everest, p256-m – vypnuté) a vlastního CMake. Staví se jen s `ITHACA_LIB_WITH_AP` |
| Argon2 (reference, vč. BLAKE2b) | 20190702 (commit `62358ba2123abd17fccf2a108a301d4b52c01a7c`) | github.com/P-H-C/phc-winner-argon2 (tag `20190702`, archiv `20190702.tar.gz`, SHA-256 `daf972a89577f8772602bf2eb38b6a3dd3d922bf5724d45e7f9589b5e830442c`) | CC0-1.0 OR Apache-2.0; používáme CC0 (`argon2/LICENSE`) | `include/argon2.h`, `src/{argon2.c, core.c, core.h, encoding.c, encoding.h, ref.c, thread.c, thread.h}`, `src/blake2/{blake2.h, blake2-impl.h, blake2b.c, blamka-round-ref.h}`, `LICENSE`, `README.md`, `CHANGELOG.md`; bez `opt.c` a `blamka-round-opt.h` (SSE), testů, nástroje `argon2` a Makefile. Staví se jen s `ITHACA_LIB_WITH_AP` |
| KCP | 1.7.1 | github.com/skywind3000/kcp (tag; SHA-256 `ikcp.c` b476f4ae41b555f28e819f3a6f34b7e2307c93e17875b4864a8f5fc217f67f60, `ikcp.h` f04f978a0893a8209d7b82095d19c38cefcf8f30bc932a85bb7fa53b33f9e76c) | MIT (`kcp/LICENSE`) | `ikcp.c`, `ikcp.h`, `LICENSE` - spolehliva vrstva nad UDP pro primou cestu. Stavi se jen s `ITHACA_LIB_WITH_AP` |
| Inter | (legacy cc676b7) | rsms.me/inter | OFL 1.1 (`fonts/OFL-Inter.txt`) | Regular, Medium, Light |
| JetBrains Mono | (legacy cc676b7) | jetbrains.com/mono | OFL 1.1 (`fonts/OFL-JetBrainsMono.txt`) | Regular |
| Barlow Condensed | (legacy cc676b7) | github.com/jpt/barlow | OFL 1.1 (`fonts/OFL-BarlowCondensed.txt`) | Bold, Light |

## Odkud kopie pocházejí

- ImGui, SDL3, nlohmann/json, doctest a písma: z vendorované kopie
  `ithaca-avatar3/native/third-party` (ta vznikla z ithaca-legacy `main` cc676b7, verze připnuté
  v jeho `tools/fetch-third-party.sh`).
- Dear ImGui – doplněné backendy pro vložený pohled (`ithaca::gui_embedded`): neupravené oficiální
  soubory z téhož tagu `v1.91.9b` (`github.com/ocornut/imgui/tree/v1.91.9b/backends`). Ověřené
  SHA-256 otisky souborů v `3rd-party/imgui/backends/`:
  `imgui_impl_metal.h` `844082bd61e9a0af39431efebc83124a99b1ea903847a64c23b19c983d73cded`,
  `imgui_impl_metal.mm` `0acbdfa0eec6f73e4e9847c6f1c8263363bda7cf7eece146678100e66f96ddb7`,
  `imgui_impl_win32.h` `606df46db972371ac6b5f5ad94bba75a09657da47b259105c4845c1f8638fa0c`,
  `imgui_impl_win32.cpp` `e572de10045298bbf833aa7a15e28d2777df57603b4e50b9c8aa4c878f1e4cfa`,
  `imgui_impl_dx11.h` `cf55f23132dcd240c31995494e0828abb84e552adee71be20f384d68eca21697`,
  `imgui_impl_dx11.cpp` `7a8f7294b86065d514a9e19f1bed3bc84d4587f0142b2c551a584b4067cb2902`.
- pocketfft: z `ithaca-legacy/third-party/pocketfft`.
- miniaudio, RtMidi: jednorázově staženy 2026-12-06 z oficiálních tagů ve verzích, které
  připíná `tools/fetch-third-party.sh` v ithaca-legacy.
- Mbed TLS: 3.6.8 stažen 2026-12-13 z oficiálního vydání na GitHubu (kontrolní součet ověřen proti
  `mbedtls-3.6.8-sha256sum.txt`). Záměrně řada **3.6 LTS**, ne 4.x: knihovny nad stejnou kopií (např. libssh)
  potřebuje řadu 3. Konfigurace je mimo `3rd-party/` v `src/crypto/mbedtls/ithaca_mbedtls_config.h`:
  PSA Crypto a od transportu ap i **klient TLS 1.3 / 1.2** se čtením certifikátů X.509 (jen
  zapnuté moduly v konfiguraci; soubory v `3rd-party/mbedtls/` se nezměnily). Co je zapnuté a co
  ne, popisuje `docs/api/third_party.md`.
- Argon2: stažen 2026-12-20 archiv tagu `20190702` z GitHubu (SHA-256 viz tabulka); obsah je shodný
  s klonem tagu. Mbed TLS 3.6 Argon2 ani BLAKE2b nemá, proto referenční kód autorů (RFC 9106).
  Soubory se nezměnily; překládá se `ref.c` s `ARGON2_NO_THREADS` a všechny globální symboly se
  definicemi v `cmake/ThirdParty.cmake` přejmenují na `ithaca_3p_argon2_*`. SHA-256 souborů:
  `argon2.h` df20cb726a2fe6bccc736b81ea0d86219766a0d17f1794c19e048a34830ca1cc,
  `argon2.c` 72a93deebc5fd76bec0c6d300a2d92b500fb354b26babbddbc6d8b88681e663d,
  `core.c` 0f53eb2370f8971f04fcf043b8083bf81d1530c48b2ead71c0b6c4e22a01aeec,
  `core.h` c9665623cb3d306f63b6a3effd87bcfab971c28253c77e111445e42c1523235e,
  `encoding.c` e20124ec0f780f88527e79cf00825e839624ed1f469c7e231596bf070f8c7b14,
  `encoding.h` 42f283d12ec445cfb423ac2f1f5a5d1a7f152ce2b9363f6ec3e1d5b61cd4ee6d,
  `ref.c` 4ec47b080c22f4ee416b9dbcfae70ee6007fcfba427f870d7b84395846fa1bc7,
  `thread.c` 1402085e2f54b021ea31b0d301f4b689a8b300832e2d11901502e62835185e3e,
  `thread.h` 9eab7f9ff356862a00a3075478dd0059344953ed79daab8b29185be2010efe78,
  `blake2.h` 3c2de197dd23179f78c57deac7b73a6049778bf651c5db57e508b2cfce5e7559,
  `blake2-impl.h` 8ac91f1f57d94235f8de0069b7809be1deb365c3b37adb8e30423cd364aff09a,
  `blake2b.c` 52519ccbc1e48f489ff444091f630d05dadcc8f1ee61c5b7361e3a9618299c9a,
  `blamka-round-ref.h` bcfdcf785218cf897f05b144e80b659e611188fee3887d533bdcb7a6aa4c336b.
- Mbed TLS: od 2026-12-20 je v konfiguraci navíc `MBEDTLS_SHA1_C` (jen pro HMAC-SHA1 / TOTP; TLS
  SHA-1 dál nepřijímá, viz `docs/api/third_party.md`).
- Eigen: 3.4.0 stažen 2026-12-06 z oficiálního tagu. Starý legacy připínal 3.3.7, ten se ale
  v C++20 na současném překladači nepřeloží; povýšení rozhodl uživatel.

Video: knihovna nese jen rozhraní (port) pro čtení snímků; implementace je v aplikaci
(Python + OpenCV), proto tu žádná video knihovna není.

## Aktualizace

Zkopírovat novou verzi ze stejného zdroje, upravit tabulku, přeložit vše včetně GUI a pustit testy.
