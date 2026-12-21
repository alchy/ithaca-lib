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

## Stav
- [ ] kod, [ ] testy macOS, [ ] Linux kontejner, [ ] docs + code-map, [ ] Haiku H2 kola, [ ] Opus review

## Dalsi krok
Viz Stav.
