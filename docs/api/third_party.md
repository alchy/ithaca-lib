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
| `ithaca::3p_mbedtls` | STATIC | Mbed TLS 3.6 (PSA Crypto a klient TLS) | `ITHACA_LIB_WITH_AP` | jen komponenta `crypto` |
| `ithaca::3p_argon2` | STATIC | Argon2 reference (Argon2id, BLAKE2b), bez vláken | `ITHACA_LIB_WITH_AP` | jen komponenta `crypto` |

Cíle s `3p_` v názvu jsou vnitřní detail knihovny: vrstvy je linkují jako `PRIVATE` a žádná veřejná
hlavička z `include/ithaca/` cizí hlavičku nevkládá (architecture.md, kap. 0.2 bod 3).

## Pravidla

- Do `3rd-party/` se nezapisuje. Přizpůsobení se dělá definicemi a volbami v `cmake/ThirdParty.cmake`.
- Hlavičky cizích knihoven se přidávají jako `SYSTEM`, překládané cizí cíle mají varování vypnutá
  (`-w`, MSVC `/w`). Vlastní kód se překládá s `-Wall -Wextra` (MSVC `/W4`).
- Hlavičkové knihovny s implementací v makru (`STB_IMAGE_IMPLEMENTATION`,
  `STB_IMAGE_WRITE_IMPLEMENTATION`, `MINIAUDIO_IMPLEMENTATION`) smí implementaci vložit právě jeden
  `.cpp` – adaptér příslušné vrstvy. Do vzniku adaptérů to dělají jen smoke testy.

## Mbed TLS

- Cíl je definovaný v `cmake/ThirdParty.cmake` ze všech souborů `3rd-party/mbedtls/library/*.c`
  (vlastní CMake knihovny se nepoužívá). Soubory vypnutých modulů se přeloží jako prázdné.
- **Konfigurace** je v `src/crypto/mbedtls/ithaca_mbedtls_config.h` a knihovně se předává definicí
  `MBEDTLS_CONFIG_FILE`. Zapnuto jen to, co potřebuje komponenta [`crypto`](crypto.md): PSA Crypto
  (rozhraní kryptografie mbedTLS, přes které se klíče importují a používají; bez trvalého
  úložiště klíčů, klíče jen v paměti procesu), SHA-256, SHA-512, SHA-1 (jen pro HMAC-SHA1, viz níže), HMAC, HKDF, ChaCha20-Poly1305, AES-256-GCM (s AES-NI / ARMv8 CE),
  křivky secp256r1 a Curve25519, ECDSA včetně deterministického (RFC 6979), ECDH, CTR-DRBG nad
  entropií systému.
- **Klient TLS** (`crypto::TlsClient`, transport ap): TLS 1.3 a 1.2 jen jako klient
  (`MBEDTLS_SSL_CLI_C`), výměna klíče jen ECDHE (X25519, P-256, P-384) s AEAD, SNI, čtení
  certifikátů X.509 (RSA včetně PSS, ECDSA, SHA-256/384/512, PEM), zpětné volání pro důvěru
  (`MBEDTLS_X509_TRUSTED_CERTIFICATE_CALLBACK` – na Windows a macOS řetěz posuzuje systém),
  `MBEDTLS_USE_PSA_CRYPTO` (vyžaduje ho TLS 1.3), čas systému pro platnost certifikátů, čtení
  souborů (`MBEDTLS_FS_IO`, svazek CA na Linuxu).
- **Vypnuto zůstává:** server TLS, DTLS, obnova relace (tickets), renegociace, sady s CBC, PSK,
  zápis certifikátů, sokety mbedTLS (`MBEDTLS_NET_C` – síť dělá komponenta `net`), trvalé úložiště klíčů
  PSA, vlákna mbedTLS.
- **Úložiště klíčů PSA v paměti roste podle potřeby** (`MBEDTLS_PSA_KEY_STORE_DYNAMIC`, výchozí stav
  mbedTLS 3.6). Týká se jen klíčů v paměti; trvalé úložiště (`MBEDTLS_PSA_CRYPTO_STORAGE_C`) zůstává
  vypnuté. Bez této volby má celý proces pevnou tabulku 32 klíčů (`MBEDTLS_PSA_KEY_SLOT_COUNT`). Každé
  otevřené spojení TLS 1.3 v ní drží dva klíče záznamové vrstvy (klíče šifrování přenášených dat) a při
  navazování spojení dočasně další, takže zhruba 15 souběžných spojení TLS tabulku vyčerpá a navázání
  dalšího selže s `MBEDTLS_ERR_SSL_ALLOC_FAILED` (-0x7F00). S touto volbou počet klíčů v paměti omezuje
  jen paměť procesu; klíče spojení se uvolní, když spojení TLS zanikne. Paměť samotné tabulky roste po
  blocích a vrací se až při ukončení PSA (`mbedtls_psa_crypto_free`), tedy zůstává na maximu dosaženém
  za běhu. Ověřuje to test `test_third_party_mbedtls_key_store`.
- mbedTLS se překládá **bez vlastních zámků** (`MBEDTLS_THREADING_C` je vypnuté); souběh řeší
  komponenta `crypto` jedním zámkem. Kdo by mbedTLS volal mimo `crypto`, musí to respektovat.
- Na Windows se linkují systémové knihovny `bcrypt` (zdroj entropie) a `crypt32` (úložiště
  důvěry), na macOS `Security.framework` a `CoreFoundation`.

## Argon2

- Cíl `ithaca::3p_argon2` (STATIC, `ITHACA_LIB_WITH_AP`) z `3rd-party/argon2` – referenční
  implementace autorů Argon2 (PHC `phc-winner-argon2`, tag `20190702`, CC0 / Apache-2.0), kterou
  přebírá RFC 9106. Linkuje ji jen komponenta [`crypto`](crypto.md) (`argon2id`, `blake2b`).
- **Proč cizí kód:** Mbed TLS 3.6 Argon2 ani BLAKE2b nemá (PSA má jen identifikátory pro budoucí
  verze). Vlastní implementace hashe pro hesla by byla zbytečné riziko; referenční kód je
  nejprověřenější dostupný, je malý (≈ 1 500 řádků C), bez závislostí a jeho výsledky ověřují testy
  vektorem RFC 9106 i nezávislou implementací (OpenSSL přes Python `cryptography`).
- **Co se překládá:** `argon2.c`, `core.c`, `encoding.c`, `ref.c` (přenositelné jádro, ne `opt.c`
  s SSE), `thread.c` (s `ARGON2_NO_THREADS` je prázdný – je tu jen proto, aby sestava odpovídala
  návodu autorů) a `blake2/blake2b.c`. Soubory jsou převzaté beze změny.
- **Definice:** `ARGON2_NO_THREADS` – knihovna nezakládá vlákna, dráhy se počítají po sobě (výsledek
  je stejný).
- **Přejmenování symbolů – jak:** soubory v `3rd-party/argon2` se neupravují. `cmake/ThirdParty.cmake`
  přidá při překladu pro každé globální jméno definici preprocesoru, např.
  `-Dargon2_ctx=ithaca_3p_argon2_argon2_ctx`, `-Dblake2b=ithaca_3p_argon2_blake2b`,
  `-Dinitialize=ithaca_3p_argon2_initialize`. Preprocesor tak jméno nahradí v kódu Argon2 i v obálce,
  která jeho hlavičku vkládá (veřejná jména jsou definice `PUBLIC`, vnitřní jako `initialize`,
  `finalize`, `fill_memory_blocks` jen `PRIVATE`). Definice `PUBLIC` platí jen pro cíle, které
  `ithaca::3p_argon2` linkují – to je jedině komponenta `crypto`, a ta ho linkuje `PRIVATE`, takže se do
  aplikace ani do veřejných hlaviček nedostanou. Výsledek: v knihovně není žádný symbol se jménem
  Argon2, takže se nesrazí s jinou kopií Argon2 nebo libsodium v aplikaci (ověřeno `nm`). Protože
  definice `blake2b` by přejmenovala i `crypto::blake2b`, obálka `src/crypto/blake2b.cpp` nejdřív vloží
  hlavičku Argon2, zavolá cizí funkci přes vlastní pomocnou funkci a pak dá `#undef blake2b`; ostatní
  soubory `crypto` jméno `blake2b` nepoužívají.
- **Licence:** kód je pod CC0-1.0 nebo Apache-2.0 (volba příjemce); používáme CC0, která uvedení autorů
  nevyžaduje. `LICENSE` a `README.md` zůstávají ve složce kvůli původu.
- Pracovní paměť Argon2 alokuje cizí kód (`malloc`) a po výpočtu ji vynuluje
  (`FLAG_clear_internal_memory`, výchozí zapnuto). Meze parametrů kontroluje obálka **před** alokací.

## Mbed TLS – SHA-1

`MBEDTLS_SHA1_C` je zapnuté jen kvůli `crypto::hmacSha1` (TOTP podle RFC 6238). TLS to neovlivní:
výchozí profil ověřování certifikátů X.509 i výchozí seznam podpisových algoritmů klienta SHA-1
nepřijímají a klient TLS je nastavuje výchozí předvolbou (`MBEDTLS_SSL_PRESET_DEFAULT`).

## Mbed TLS – doplněk konfigurace aplikace

`ITHACA_LIB_MBEDTLS_USER_CONFIG` (cesta k hlavičce, výchozí prázdné): aplikace nad knihovnou smí
ke konfiguraci Mbed TLS přidat vlastní doplněk (`MBEDTLS_USER_CONFIG_FILE`). Knihovna pak navíc
překládá zámky vláken `src/crypto/mbedtls/ithaca_mbedtls_threading.c` (`MBEDTLS_THREADING_ALT` nad
`SRWLOCK` na Windows, jinde pthread); zapíná je jedno volání `ithaca_mbedtls_threading_setup()`,
které volá `crypto` před `psa_crypto_init`. Doplněk nesmí komponentě `crypto` nic ubrat ani změnit
nabídku klienta TLS. Umožňuje to dalším knihovnám v aplikaci (např. libssh) sdílet stejnou kopii Mbed TLS.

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
