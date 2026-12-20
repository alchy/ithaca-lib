# 3rd-party – cizí závislosti `ithaca-lib`

Zdrojové kódy cizích knihoven leží přímo v této složce a jsou součástí Gitu. Nic se
nestahuje při překladu ani skriptem. Soubory se až na výslovně zdokumentované obranné
bezpečnostní záplaty níže (sekce **Obranné záplaty ve vendorovaných souborech**) **neupravují**;
přizpůsobení se jinak dělá vně (CMake, konfigurační hlavičky a obaly v knihovně).

| Knihovna | Verze | Původ | Licence | Co je zkopírováno | Ověřený otisk SHA-256 |
|---|---|---|---|---|---|
| Dear ImGui | v1.91.9b | github.com/ocornut/imgui (tag) | MIT (`imgui/LICENSE.txt`) | jádro, backendy `imgui_impl_sdl3` a `imgui_impl_opengl3`, `misc/` | strom (18 souborů): `28dddfc389e22f602d0b4bf24e854edb65880e4cb8548c6f6c564b12f550f76b` |
| SDL3 | release-3.4.14 | github.com/libsdl-org/SDL (tag) | zlib (`sdl3/LICENSE.txt`) | `CMakeLists.txt`, `cmake/`, `include/`, `src/` (bez testů, příkladů a dokumentace) | strom (1485 souborů): `5c53b0f338fa5575a7f0b331025edad44a6178a722178b44b6a11d63ac133f3c` |
| miniaudio | 0.11.21 | github.com/mackron/miniaudio (tag) | MIT-0 / public domain (`miniaudio/LICENSE`) | `miniaudio.h`, `LICENSE` | `miniaudio.h`: `6b2029714f8634c4d7c70cc042f45074e0565766113fc064f20cd27c986be9c9`, `LICENSE`: `d9dd1ea2752647ac5570a514c59125ce0cba4cdb9b6f6ee379f59a481603af29` |
| RtMidi | 6.0.0 | github.com/thestk/rtmidi (tag) | MIT-like (`rtmidi/LICENSE`) | `RtMidi.cpp`, `RtMidi.h`, `LICENSE` | `RtMidi.cpp`: `184d775e88e5d73b079897363fb42af155122e879f0bc9254a1c7edae4eadb3c`, `RtMidi.h`: `74f98ca172243b0b9c0c59f53c4e20285d879ffa86b3d61692109b013f4606f9`, `LICENSE`: `7fa091d9c1aa492ebfcafa9f919d27bbce61e4f048ece2dfc3b7f93181e9e364` |
| nlohmann/json | v3.11.3 | github.com/nlohmann/json (release) | MIT (`nlohmann_json/LICENSE.MIT`) | `nlohmann/json.hpp`, `LICENSE.MIT` | `nlohmann/json.hpp`: `9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6`, `LICENSE.MIT`: `86b998c792894ccb911a1cb7994f7a9652894e7a094c0b5e45be2f553f45cf14` |
| doctest | v2.4.11 | github.com/doctest/doctest (tag) | MIT (`doctest/LICENSE.txt`) | `doctest.h`, `LICENSE.txt` | `doctest.h`: `44faa038e9c3f9728efbda143748d01124ea0a27f4bf78f35a15d8fab2e039fb`, `LICENSE.txt`: `0fe0b331fa1513dcce8604ff1fa925f32d1cea17d8aeb1c2471fad40d291adc5` |
| pocketfft | (kopie z ithaca-legacy `main` cc676b7) | gitlab.mpcdf.mpg.de/mtr/pocketfft | BSD-3 (`pocketfft/LICENSE.md`) | `pocketfft_hdronly.h`, `VERSION.txt`, `LICENSE.md` | `pocketfft_hdronly.h`: `518a95c552aeaee352aa30122137cd9e135d23c91e2863d9272aaa758744c86d`, `VERSION.txt`: `0743505cfd3a547d695e230e9382da7a4d514029d6f8d5885159ea6d1ecfe9c1`, `LICENSE.md`: `a85ca13fdf90160b64a0698215868c13b74d835ad0a4e2ba44713b8c5058a056` |
| Eigen | 3.4.0 | gitlab.com/libeigen/eigen (tag) | MPL2 (`eigen/COPYING.MPL2`); překládá se s `EIGEN_MPL2_ONLY` | `Eigen/`, licence | strom (344 souborů): `af894be33812f7a392c4922bddc5648bb17bc8dc50dc0dc2faa4dbcdf2882fca` |
| stb | stb_image v2.34, stb_image_write v1.19 | github.com/nothings/stb (master, 2026-12-06) | MIT / public domain (`stb/LICENSE`) | `stb_image.h`, `stb_image_write.h`, `LICENSE` | `stb_image.h`: `dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020`, `stb_image_write.h`: `5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b`, `LICENSE`: `eb36e45c704dd0b59730115523e089b051852625b4db0a6fe76c991900af20e7` |
| glad | generováno glad2 2.0.8, `--api gl:core=3.3`, generátor C | glad.sh | (WTFPL OR CC0-1.0) AND Apache-2.0 (v hlavičkách) | `include/glad/gl.h`, `include/KHR/khrplatform.h`, `src/gl.c` | `include/glad/gl.h`: `e13bb52681e60c542f64bd57a2c40e8a30f1b8cf8be42ee552b463790599b613`, `include/KHR/khrplatform.h`: `7b1e01aaa7ad8f6fc34b5c7bdf79ebf5189bb09e2c4d2e79fc5d350623d11e83`, `src/gl.c`: `59caf1bab17288e901d0055f4f088c42ed88223578f4af01867dd4bd34343136` |
| Mermaid | 11.4.1 | cdn.jsdelivr.net/npm/mermaid (dist) | MIT (`mermaid/LICENSE`) | `mermaid.min.js`, `LICENSE` | `mermaid.min.js`: `a43bc1afd446f9c4cc66ac5dd45d02e8d65e26fc5344ec0ef787f88d6ddb6f9e`, `LICENSE`: `ec9fb67dcb25eccc416ed56e1aab819222c805a2a4bfe4cb19e7556bf2ffde80` |
| Mbed TLS | 3.6.8 (řada 3.6 LTS) | github.com/Mbed-TLS/mbedtls (release `mbedtls-3.6.8`, archiv `mbedtls-3.6.8.tar.bz2`, upstream SHA-256 `bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b`) | Apache-2.0 OR GPL-2.0-or-later; používáme Apache-2.0 (`mbedtls/LICENSE`) | `include/` (`mbedtls/`, `psa/`), `library/*.c` a `*.h`, `LICENSE`, `README.md` (staví se jen s `ITHACA_LIB_WITH_AP`) | strom (273 souborů): `f77698882d91a28aa256e269e955a0a434ef8b1928e3d65c6bb3ca4b5eccede0` |
| KCP | 1.7.1 + 3 obranné záplaty | github.com/skywind3000/kcp (tag 1.7.1 + záplaty níže) | MIT (`kcp/LICENSE`) | `ikcp.c`, `ikcp.h`, `LICENSE` – spolehlivá vrstva nad UDP pro přímou cestu (staví se jen s `ITHACA_LIB_WITH_AP`) | `ikcp.c`: `e98f41ab730e416a11cffb48eb996920b184d56c1f06f3e18e116b32f324bfe0`, `ikcp.h`: `ba40dc2eceae7178ba24e150e749390e30272d235f63a25749bd4b917f2a0eda`, `LICENSE`: `6587fd02a924b97dbd6758b0573ddec056fb494a84f3709c5aaa33ce1f7f029c` |
| Inter | (legacy cc676b7) | rsms.me/inter | OFL 1.1 (`fonts/OFL-Inter.txt`) | `Inter-Regular.ttf`, `Inter-Medium.ttf`, `Inter-Light.ttf`, `OFL-Inter.txt` | `Inter-Regular.ttf`: `64f8be6e55c37e32ef03da99714bf3aa58b8f2099bfe4f759a7578e3b8291123`, `Inter-Medium.ttf`: `1bda81124d6ae26ed16a7201e2bd93766af5a3b14faf79eea14d191ebbd41146`, `Inter-Light.ttf`: `1936d24cb0f4ce7006e08c6ef4243d2e42a7b45f2249f8fe54d92f76a317dfd1`, `OFL-Inter.txt`: `262481e844521b326f5ecd053e59b98c8b2da78c8ee1bdbb6e8174305e54935a` |
| JetBrains Mono | (legacy cc676b7) | jetbrains.com/mono | OFL 1.1 (`fonts/OFL-JetBrainsMono.txt`) | `JetBrainsMono-Regular.ttf`, `OFL-JetBrainsMono.txt` | `JetBrainsMono-Regular.ttf`: `e6fd0d7e91550b3ed2b735d4312474362c4716edc4fc0577a0f61ed782d5aed1`, `OFL-JetBrainsMono.txt`: `a76abf002c49097d146e86740a3105a5d00450b1592e820a1109a8c5680cd697` |
| Barlow Condensed | (legacy cc676b7) | github.com/jpt/barlow | OFL 1.1 (`fonts/OFL-BarlowCondensed.txt`) | `BarlowCondensed-Bold.ttf`, `BarlowCondensed-Light.ttf`, `OFL-BarlowCondensed.txt` | `BarlowCondensed-Bold.ttf`: `e476562ec9c1e16cf16475895b511f08c804f438cc9a9f80a44ea50a0eeb5b65`, `BarlowCondensed-Light.ttf`: `2c37e1e6b5feb71d38a42e6180d2e2f4ca1aad22cfecbd017430f3863deba67d`, `OFL-BarlowCondensed.txt`: `186d750eb496a4c17a76385f82be6aea2ac1cf2de074a811d63786cf374ea73f` |

*Poznámka ke stromovým otiskům (`strom (N souborů)`):* SHA-256 nad seřazenými řádky `<relativní_cesta_od_3rd-party>:<sha256_souboru>\n` pro všechny soubory v dané podsložce.

## Obranné záplaty ve vendorovaných souborech

Jediným upraveným vendorovaným souborem je `3rd-party/kcp/ikcp.c` (upstream KCP 1.7.1), který nese
tři cílené obranné záplaty proti pádu procesu a zablokování proudu nedůvěryhodným protějškem:

1. **`ikcp_ack_push` (`3rd-party/kcp/ikcp.c:656`) – bezpečné selhání alokace místo `abort()`:**
   Při selhání `ikcp_malloc` (`acklist == NULL`) se funkce čistě vrátí (`return;`) namísto
   upstreamového `assert(acklist != NULL); abort();`, aby nedostatek paměti neshodil celý proces.
2. **`ikcp_input` (`3rd-party/kcp/ikcp.c:794-795`) – odmítnutí neplatných `PUSH` segmentů ve stream módu:**
   Ve streamovém režimu (`kcp->stream != 0`) se příchozí segmenty `IKCP_CMD_PUSH` s nulovou délkou
   (`len == 0`) nebo nenulovým příznakem fragmentace (`frg != 0`) okamžitě odmítnou s chybou `-3`,
   aby poškozený či podvržený segment nemohl trvale zablokovat skládání proudu ve frontě přijímače.
3. **`ikcp_input` (`3rd-party/kcp/ikcp.c:840`) – kontrola `NULL` po `ikcp_segment_new`:**
   Pokud alokace příchozího segmentu selže (`seg == NULL`), `ikcp_input` okamžitě vrátí `-4` místo
   dereference `NULL` ukazatele.

## Odkud kopie pocházejí

- ImGui, SDL3, nlohmann/json, doctest a písma: z vendorované kopie
  `ithaca-avatar3/native/third-party` (ta vznikla z ithaca-legacy `main` cc676b7, verze připnuté
  v jeho `tools/fetch-third-party.sh`).
- pocketfft: z `ithaca-legacy/third-party/pocketfft`.
- miniaudio, RtMidi: jednorázově staženy 2026-12-06 z oficiálních tagů ve verzích, které
  připíná `tools/fetch-third-party.sh` v ithaca-legacy.
- Mbed TLS: 3.6.8 stažen 2026-12-13 z oficiálního vydání na GitHubu (kontrolní součet ověřen proti
  `mbedtls-3.6.8-sha256sum.txt`). Záměrně řada **3.6 LTS**, ne 4.x: knihovny nad stejnou kopií (např. libssh)
  potřebuje řadu 3. Konfigurace je mimo `3rd-party/` v `src/crypto/mbedtls/ithaca_mbedtls_config.h`:
  PSA Crypto a od transportu ap i **klient TLS 1.3 / 1.2** se čtením certifikátů X.509 (jen
  zapnuté moduly v konfiguraci; soubory v `3rd-party/mbedtls/` se nezměnily). Co je zapnuté a co
  ne, popisuje `docs/api/third_party.md`.
- Eigen: 3.4.0 stažen 2026-12-06 z oficiálního tagu. Starý legacy připínal 3.3.7, ten se ale
  v C++20 na současném překladači nepřeloží; povýšení rozhodl uživatel.

Video: knihovna nese jen rozhraní (port) pro čtení snímků; implementace je v aplikaci
(Python + OpenCV), proto tu žádná video knihovna není.

## Aktualizace

Zkopírovat novou verzi ze stejného zdroje, znovu aplikovat případné obranné záplaty, přepočítat
otisky SHA-256 v tabulce, přeložit vše včetně GUI a pustit testy.
