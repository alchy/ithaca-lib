# Predavaci list: fix/android-system-ca-dirs

Vetev ithaca-lib `fix/android-system-ca-dirs` (z origin/main 38e98dc). Aktualizovano 2026-12-22; stav = posledni
commit vetve. Vlastnik: agent android (Opus 5.5). Slouceni do main dela koordinator.

## Cil
`TlsTrust::system()` na Androidu nenasel zadne CA (system_trust_files.cpp znal jen cesty desktopoveho Linuxu),
`TlsClient::create` vracel NotFound -> TLS k serveru i DoH pro DNS TXT pin (dns_pin.cpp, vyzaduje isSystem())
na Androidu selhaly (bezpecne, ale nefunkcne).

## Hotovo
- `src/crypto/system_trust_files.cpp`: vetev `__ANDROID__` - slozka `/apex/com.android.conscrypt/cacerts`,
  jinak `/system/etc/security/cacerts`; prvni slozka, ze ktere prijde aspon jeden certifikat, druha se necte
  (jako Conscrypt TrustedCertificateStore - zdroj overen v google/conscrypt). SSL_CERT_FILE/SSL_CERT_DIR maji
  prednost dal. Linux beze zmeny chovani (krome textu chyby).
- Test `tests/crypto/test_system_trust.cpp` (ctest `test_crypto_system_trust`): tvar souboru CA Androidu,
  slozka z SSL_CERT_DIR (Linux/Android), na Androidu nalezeni slozky systemu bez SSL_CERT_*.
- Dokumentace: docs/api/crypto.md (tabulka, odstavec Android, zname odchylky od Javy, rucni beh na zarizeni),
  tls.h, tls_internal.h, CHANGELOG, code-map crypto.
- Overeni: zmeneny kod (system_trust_files.cpp i pripady testu se slozkami) se na macOS NEPREKLADA (macOS ma
  system_trust_macos.cpp) a zatim NEBEZEL nikde. macOS ctest 193/193 jen dokazuje, ze nic jineho nespadlo
  (z noveho testu tam bezi jen pripad tvaru souboru pres testRoot). Krizovy preklad NDK r27 arm64
  (android-33) test_crypto_system_trust OK; .cpp i test prelozeny s -Wall -Wextra pro Android i s -U__ANDROID__
  (vetev Linux) bez varovani. codemap lint 0.
- Pred sloucenim chybi dva behy: (a) Linux `ctest -R system_trust` (smycka slozek je spolecna s Linuxem
  a relay), (b) Android 14+ beh testu + mutace (vratit .cpp na origin/main -> pripad "Android najde slozku
  CA systemu" musi spadnout na NotFound).
- Review: Opus (merge-ready po opravach -> opraveno v b72f951), Haiku H1 (s vyhradami -> doplneno).

## Otevrene
1. Beh testu na Android 14+ (a idealne 13) - jediny dukaz vetve __ANDROID__ i mutacni overeni (bez opravy
   pripad "Android najde slozku CA systemu" musi spadnout na NotFound). Postup v docs/api/crypto.md.
   Ceka na AVD (backlog #203 nove repo) - rozhodne koordinator.
2. CA vypnute uzivatelem v Nastaveni se nectou (zdokumentovano). Mozne doplnit (preskocit soubor se stejnym
   jmenem v /data/misc/user/<uid/100000>/cacerts-removed), az se na zarizeni overi, ze ho aplikace smi cist.
3. Alternativa B (overeni retezu pres JNI X509TrustManagerExtensions, obdoba macOS/Windows) - otazka pro
   koordinatora/uzivatele, navrh v1.1.
