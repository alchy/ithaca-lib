# Predavaci list: add/linux-keys

Vetev ithaca-lib `add/linux-keys` (z origin/main d948fc2). Cil: PlatformDeviceKeys a PlatformSecretStore
na Linuxu (Secret Service pres libsecret, jinak soubor 0600 v profilu). Zadani: koordinator (server s branou SSH,
mazani klicu). Slouceni do main dela koordinator.

## Navrh (zavazny)
- Druhy na Linuxu: `linux_keyring` (skalary P-256 v Secret Service) a `linux_file` (skalary v souboru
  profilu, 0600, softwarove). Oba jako nehardwarove `nativeKinds()` v poradi keyring -> file.
- Port `os_store.h` rozsiren (add-only) o `openNativeAt/createNativeAt/deleteNativeAt` se slozkou profilu;
  macOS/Windows/none jen preposilaji na stavajici funkce.
- `Unsupported` = sluzba neni / preklad bez libsecret -> zaloha na soubor (jen pri zakladani, duvod ve
  fallbackReason). Zamceny trezor a jine chyby = `Device` (zadne tiche oslabeni).
- PlatformSecretStore na Linuxu: per-slot soubor `.ithaca_pss_<32hex>.bin`: bud tajemstvi (soubor), nebo
  ukazatel na polozku Secret Service (keyring). Bez souboru = NotFound; ukazatel + nedostupna sluzba = Device.
- Logika Linuxu je platformove nezavisla (POSIX) a testuje se na macOS s fake Secret Service.

## Stav (aktualizuj pri kazdem commitu)
- [x] kod: linux_store.cpp, secret_file_posix.cpp, secret_service_{libsecret,none}.cpp, os_store_linux.cpp,
      os_store_native_at.cpp (forwardery *At pro macOS/Windows/none), device_keys.cpp (kKinds 5/6, *At, Keyring)
- [x] volba Options::allow_software_file (C API "allow_software_file", Python allow_software_file=):
      aplikace muze souborovou zalohu pri zakladani zakazat (bez trezoru pak Unsupported)
- [x] testy macOS: cely beh 219/219 (e9ae576; tests/crypto_platform/linux proti ithaca_crypto_platform_linux_sim)
- [x] Linux kontejner (podman, debian bookworm, gcc 12, libsecret 0.20.5) nad e9ae576 + oprava testu eae01e7:
      191 testu - 189 prošlo, 2 opraveny a znovu spusteny OK (test_layers padal jen na pomocny skript
      v kopii zdroje; test_ap_python ocekaval "unsupported"); priklad: bez D-Bus linux_file, gnome-keyring
      odemceny linux_keyring + uklid 0 polozek, zamceny/aktivovany zamceny = Device (zadna zaloha).
      Opraveno navic: chybejici <cstring> v tests/ap/transport/test_udp_link.cpp (GCC 12).
- [x] docs/api/crypto_platform.md, ap_c.h, python platform.py + test_platform.py (LinuxFileTests), code-map
- [x] Haiku H2 kola 1-3 (+4) - viz add-linux-keys/haiku-log.md
- [x] Opus review souborove zalohy a soubehu: opraveny nalezy 1 (vypadek trezoru = Device), 2 (libsecret
      bez odemykani; zbytkove okno zdokumentovano), 3 (uklid .tmp v remove), 4 (zapis plati po link/rename),
      5 (zamek slotu .ithaca_pss_<id>.lock), 6 (load znovu pri zmene ukazatele), 7 (zamcena polozka = Device),
      9b, 10b (hardlink), 11 (allow_software_file + doc). Neopraveno: 8 (zdokumentovano), 9a (stary obsah
      pri replace bez nul, zdokumentovano), 10a (predci slozky), 12 (GDBus pamet - limit libsecret).
- Nove repo: vetev add/linux-file-keystore (worktree .testenv/wt-new-linux-file): KeyStoreKind
  "linux_file" v contract/schema/account.toml (+ apgen code), device_translate, fallback.used
  device_keys_file_store v app_runtime.cpp, slovnicek.

## Jak overit
- macOS: `./ithaca-lib-run.sh test -DITHACA_LIB_WITH_AP=ON`
- Linux: podman image z Containerfile (debian:bookworm + build-essential cmake ninja pkg-config
  python3 python3-cffi libsecret-1-dev gnome-keyring dbus dbus-x11), `ITHACA_JOBS=2`.

## Dalsi krok
Viz nezaskrtnute body.
