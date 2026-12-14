# Testovací certifikáty TLS – JEN PRO TESTY

Soubory v této složce slouží **výhradně testům transportu apssh** (`test_apssh_network_*`,
`test_apssh_python`). Soukromé klíče serverů (`*.key.pem`) jsou tu záměrně a jsou tím veřejné:

- **nikdy je nepoužívat mimo testy** a žádný z certifikátů **nikdy nepřidávat do úložiště důvěry**
  systému ani aplikace;
- všechny certifikáty mají v subjektu `O=apssh TEST ONLY` a platí jen pro `localhost`, `127.0.0.1`
  a `::1` (kromě listu se schválně jiným jménem);
- soukromé klíče kořenů se neukládají vůbec – skript je po podepsání listů zahodí.

Knihovna testovacímu kořeni věří jen tehdy, když ho test výslovně předá volbou
`crypto::TlsTrust::testRoot()` (v C API a v Pythonu pole `test_root` voleb transportu). Výchozí
důvěra je úložiště systému, které tuto autoritu nezná – i to testy ověřují.

| Soubor | K čemu |
|---|---|
| `test-root.pem`, `test-root.der` | kořen, kterému testy věří (tentýž certifikát ve dvou tvarech) |
| `server-localhost.pem` + `.key.pem` | platný list pro `localhost`, `127.0.0.1`, `::1` |
| `server-wrong-name.pem` + `.key.pem` | list podepsaný kořenem, ale na jiné jméno |
| `server-expired.pem` + `.key.pem` | list s platností v minulosti |
| `other-root.pem`, `server-other-root.pem` + `.key.pem` | list podepsaný jinou autoritou, které test nevěří |
| `make_test_certificates.sh` | vyrobí vše znovu (openssl 3); platnost 100 let, aby testy nezačaly padat časem |

Server pro testy je `tests/apssh/transport/tls_test_server.py`.
