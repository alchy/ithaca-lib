# Predavaci list: fix/android-system-ca-dirs

Vetev ithaca-lib `fix/android-system-ca-dirs` (z origin/main 38e98dc). Aktualizovano 2026-12-22; stav = posledni
commit vetve. Vlastnik: agent android (Opus 5.5). Slouceni do main dela koordinator.

## Cil
`TlsTrust::system()` na Androidu nenasel zadne CA (system_trust_files.cpp znal jen cesty desktopoveho Linuxu),
`TlsClient::create` vracel NotFound -> TLS k serveru i DoH pro DNS TXT pin (dns_pin.cpp, vyzaduje isSystem())
na Androidu selhaly (bezpecne, ale nefunkcne).

## Hotovo
- `src/crypto/system_trust_files.cpp`: vetev `__ANDROID__` - slozka `/apex/com.android.conscrypt/cacerts`,
  jinak `/system/etc/security/cacerts`; prvni slozka, ze ktere jde rozebrat aspon jeden certifikat, druha se
  necte (jako Conscrypt TrustedCertificateStore). SSL_CERT_FILE/SSL_CERT_DIR maji prednost dal. Linux beze
  zmeny chovani (krome textu chyby).
- CA vypnute uzivatelem (Q2 koordinatora, v1.0): `src/crypto/ca_directory.cpp` `addCaDirectory` vynecha
  certifikat, kdyz v `/data/misc/user/<uid/100000>/cacerts-removed` lezi `<hash>.<i>` se shodnymi bajty
  (pravidlo Conscrypt). Plati po restartu aplikace (cache procesu).
- Testy: `test_crypto_system_trust` (tvar souboru, SSL_CERT_DIR, Android: slozka systemu, Linux: svazek
  distribuce), `test_crypto_ca_directory` (vnitrni, mimo Windows; vypnute CA podle obsahu, <hash>.1, jine
  bajty pod stejnym jmenem).
- Dokumentace: docs/api/crypto.md, tls.h, tls_internal.h, CHANGELOG, code-map crypto.

## Overeni (2026-12-22)
- macOS: ctest cely (viz commit), test_crypto_ca_directory 57/57 asercí.
- Linux (podman, Debian 13 trixie, GCC 14, s ca-certificates): test_crypto_system_trust + ca_directory Passed.
- Android 15 (emulator AVD, arm64, NDK r27): oba testy Passed (uzivatel shell).
- Mutace: (1) Android - test_crypto_system_trust sestaveny s system_trust_files.cpp z origin/main spadne
  na NotFound (pripad "Android najde slozku CA systemu"); (2) macOS - vypnuti kontroly isRemoved shodi
  test_crypto_ca_directory, porovnani jen podle jmena (bez bajtu) shodi pripad "stejne jmeno, jiny certifikat".
- Na zarizeni: CA ACCVRAIZ1 vypnuta v Nastaveni -> cacerts-removed/3c9a4d3b.0. Ad-hoc sonda (necommitnuta)
  addCaDirectory nad skutecnymi slozkami: shell uid 2000 parsed 145/added 145 (slozku cist nesmi);
  uid aplikace 10207 + skupina everybody 9997: 145/144; v kontextu SELinux untrusted_app (permissive
  kvuli auditu) 145/144 a zadne AVC pro misc_user_data_file -> politika cteni povoluje. Vsech 145 CA
  mbedTLS precte. Pak CA znovu zapnuta, emulator zastaven.

- Opus re-check Q2 (8245cd6): merge-ready po opravach -> opraveno: test Linux preskoci jen bez souboru
  svazku, podpripady mezera v cislovani a necitelny <hash>.0 (obe mutace chyceny), chyba "vsechny CA
  vypnute", unique_ptr pro DIR, komentar k hashi. Po opravach znovu: macOS ctest 194/194, Linux kontejner
  2/2, Android emulator 2/2.

## Otevrene
1. ithaca main fast-forward (koordinator), pak vetev bumpu v novem repu.
2. Varianta B (JNI X509TrustManagerExtensions) = backlog v1.1 (#253).
