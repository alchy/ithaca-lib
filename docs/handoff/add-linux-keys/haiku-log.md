# Denik kol Haiku H2: docs/api/crypto_platform.md (vetev add/linux-keys)

Manifest: docs/haiku-manifest.md aplikacniho repa (commit uveden v zadani kola). Headless
`claude -p --model claude-haiku-5-5`, vstupy: manifest, slovnicek, docs/README.md, seznam docs/api,
predmet. Kriticka cast: nejvys 4 kola.

## Kolo 1 (zmrazeny commit cce80a8)
- Verdikt: s vyhradami (0 blokujicich, 6 podstatnych, 2 drobne). Vystup: haiku-h2-r1.md.
- Overeni: ukazka C++ se prelozi (-std=c++20 -fsyntax-only proti hlavickam), Python py_compile OK
  (spusteni na macOS by sahalo na skutecny Keychain - spusteno v linuxovem kontejneru, viz report).
- Opraveno: ErrorCode / Status / Result v Pojmech; Low-S, SEC1, port DeviceKeys; fallback.used jen jako
  priklad aplikace; Python a bytes s tajemstvim; znacka linux_file bez souboru klicu = Device; proc ne
  io::writePrivateFile (2a); veta o ensurePrivateDirectory.
- Neopraveno: zamek profilu vs ap_profile (2a) - stavajici chovani, mimo rozsah doplnku.

## Kolo 2 (zmrazeny commit 21e67ba)
- Verdikt: s vyhradami (3 blokujici, 7 podstatnych, 4 drobne). Vystup: haiku-h2-r2.md.
- Overeni: ukazka C++ se prelozi, Python py_compile OK.
- Opraveno: Ucel - souborova zaloha jako vedoma vyjimka (windows_cng, linux_file u klicu i tajemstvi);
  slovnicek aplikacniho repa (uloziste OS na Linuxu, KeyStoreKind) ve vetvi add/linux-file-keystore;
  vyjasneno pravidlo neviditelneho cipu (profil bez znacky nemel identitu); podpis
  ensurePrivateDirectory; <id> u tajemstvi; co delat pri zamcenem trezoru; atributy polozek trezoru;
  omezeni prepisu nulami (SSD, CoW); Busy u loadOrCreateSecret; backendName muze blokovat;
  metadata_dir; docs/README.md (Linux uz neni Unsupported); test prejmenovan na
  test_crypto_platform_linux_store.
- Neopraveno: volba knihovny, ktera zalohu linux_file zakaze (rozhodnuti koordinatora, viz report);
  zamek profilu vs ap_profile (mimo rozsah); Python ImportError (obecne ap_python).

## Kolo 3 (zmrazeny commit f0ac197, slovnicek z add/linux-file-keystore 0a0e129)
- Verdikt: s vyhradami (0 blokujicich, 7 podstatnych, 4 drobne). Vystup: haiku-h2-r3.md.
- Overeni: ukazka C++ se prelozi, Python py_compile OK.
- Opraveno: tabulka odpoved trezoru -> ErrorCode; nova volba Options::allow_software_file (C API
  "allow_software_file", Python allow_software_file=) s testy C++ i Python; deleteKeys na Linuxu;
  deleteStoredKeys maze i znacku; use_hardware na Linuxu; zkouska novych klicu na Linuxu; tabulka
  stavu PlatformSecretStore na Linuxu; pojmy link a secret-tool; priklad reportStorage; slovnicek.
- Neopraveno: odkazy na io/core/crypto mimo vstupy (H2 dava jen dokument komponenty - zamer).

## Kolo 4 - posledni (zmrazeny commit b812148)
- Verdikt: s vyhradami (1 blokujici, 9 podstatnych, 4 drobne). Vystup: haiku-h2-r4.md.
- Overeni: ukazka C++ se prelozi, Python py_compile OK.
- Opraveno: blokujici - allow_software_file=false odmitne i existujici profil linux_file (Unsupported,
  nic nesmaze; test); storage() File vs storeKind() (politika podle storeKind); deleteKeys linux_file pri
  zamcenem trezoru (co znamena Device, jak uklidit); link/EEXIST a FS bez pevnych odkazu (Io);
  zduvodneni neohlasovaneho fsync slozky; cesta ven z poskozeneho zaznamu; Busy - doporucene opakovani.
- Neopraveno (mimo predmet nebo zamer): ErrorCode Timeout/Cancelled a slovnicek "Chyba ap" (obecne core);
  Status vs Result.error() (popsano v Pojmech); prekryv s io/ap_profile (zduvodneno v dokumentu);
  drobne: describe(), nazvy create/create_if_missing (stavajici API), kdo loguje fallback.used.
- Stop pravidlo: 4 kola vycerpana; zbyvajici podstatne body uz kryje cilene Opus review (bezpecnost
  a soubeh souborove zalohy) - viz add-linux-keys.md.
