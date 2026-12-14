# apssh protokol – vrstva sítě, kryptografie a API (`ithaca::apssh`)

Část **A** zadání projektu apssh: obecný framework pro bezpečnou komunikaci mezi zařízeními
(L0–L6), který žije v `ithaca-lib`. Je to **zadání pro stavbu** – jen platný stav. Aplikace nad
ním (vzdálený přístup, chat), server `apssh-relay` a jeho nasazení, model hrozeb a milníky jsou
v repu [alchy/apssh](https://github.com/alchy/apssh) (`docs/spec/design.md`); co je odložené,
je v [apssh `docs/spec/deferred.md`](https://github.com/alchy/apssh/blob/main/docs/spec/deferred.md).
Odkazy na části **B** (aplikace), **S** (server `apssh-relay`), **D** (spiky, milníky) a **E** (hrozby) míří tam. Katalog zpráv: [`../protocols/apssh-messages.md`](../protocols/apssh-messages.md).
Přehledová stránka v obrázcích: [apssh `docs/architektura.html`](https://github.com/alchy/apssh/blob/main/docs/architektura.html).

Změny se dělají tady (v `ithaca-lib`) a commitují do upstreamu; apssh tuto knihovnu nese jako
submodul `deps/ithaca-lib`.

# Část A – apssh protokol (framework)

## A0. Principy a jak číst tuto část

- **Transparentní API:** aplikace nevidí síť, kryptografii, server ani transport; vidí uživatele,
  zařízení, kontakty, žádosti, spojení, kanály a zprávy.
- **Server nikdy nevidí obsah** spojení, zpráv ani tajemství – jen metadata (kdo, kdy, objem).
- **Dva faktory tam, kde se rozhoduje o důvěře:** zařízení (identita v čipu) + telefon (TOTP,
  později passkey); kolik vrstev bezpečnosti, volí aplikace (L6, bezpečnostní profily).
- **Navrženo i pro telefony** (iOS, Android); první implementace aplikace macOS a Windows; **Linux je
  plnohodnotná platforma protokolu v terminálovém režimu** (knihovna L0–L6, klient i cíl, Python
  i C++, bez okna) – slouží i relay a zkouškám; okenní aplikace pro Linux je odložená.
- **Aplikace jsou oddělené** jmenným prostorem (`apssh`, `chat`, …) – kanály, zprávy, politiky,
  tajemství.
- SSH je **kanálová vrstva protokolu** (multiplex kanálů RFC 4254) pro všechny aplikace.

**Spec jako plachta ve dvou směrech:**

- **vodorovně – vrstvy L0–L6** (kap. A1–A8): co vrstva dělá, její rozhraní a pravidla; tak je
  rozdělená i codebase;
- **svisle – řezy R1–R8** (kap. A9): funkce, které procházejí vrstvami (registrace, přidání
  zařízení, spojení, zprávy …) – postup a kdo v které vrstvě co dělá;
- **matice vrstvy × řezy** (kap. A10) – průsečík na jedné stránce.

## A1. Vrstvy a pravidla codebase

```
 L6  fasáda / API     Client, Registration, Contact, Request …; bezpečnostní profily; C API, Python
 ──────────────────────────────────────────────────────────────────────────────────────────────
 L5  service          rozhovor se službou: registrace, 2FA, přítomnost, schránka, pozvánky, registr
 L4  identity         zařízení, uživatelský klíč, podepsané seznamy, kontakty, kódy, tajemství
 L3  session          SSH kanály (libssh), schválení v přihlášení, datagramy (apssh media)
 L2  secure           obal relay, apssh obal, PAKE, MLS, obalení, klíče médií – jen kryptografie
 L1  transport        trubka bajtů: napřímo, WebSocket 443, CONNECT; rámce, keepalive
 ──────────────────────────────────────────────────────────────────────────────────────────────
 L0  platforma        net · crypto (čip, offload) · discovery · config · log · osauth · systémová proxy
```

Pravidla (podmínka „hotovo“ každé vrstvy):

1. **Každá vrstva = samostatná komponenta** `ithaca::apssh::<vrstva>` s vlastním portem, falešnou
   implementací, testy a stránkou `docs/api/`. Závislost **jen směrem dolů** (na nižší vrstvy podle tabulky A11, nikdy nahoru ani do strany), hlídá lint
   `layers.json`. Aplikace smí používat **jen L6**.
2. **L2, L4 a kodeky L5 jsou bez I/O** („sans-I/O“): čisté stavové automaty – dostanou bajty
   / zprávu, vrátí bajty / událost; žádné sockety, vlákna, hodiny (čas se předává). Stejný kód
   v klientu i na serveru, testy bez sítě, snadný fuzzing, volatelné z Pythonu v testech.
3. **Síť a vlákna mají jen L1 a L6.** L6 má jedno vlákno služby se smyčkou (`tasks::Service`);
   pod ní nikdo nevytváří vlastní vlákna. **Jediná výjimka:** L3 smí mít na spojení **most** –
   dvě vlákna (pro každý směr jedno), která přelévají bajty mezi apssh obalem a libssh (libssh
   chce soket, ne náš proud; jedno vlákno by muselo čekat zároveň na soket i na náš proud, což
   bez dalšího budíku nejde). Samotné spojení SSH obsluhuje vlákno, které dodá L6 (jedno na
   příchozí relaci vzdáleného přístupu).
4. **Server = jiné složení stejných vrstev:** jádro protokolu (L2 obal relay, kodeky zpráv L5)
   je jedno, v `ithaca-lib`. `apssh-relay` je **aplikace v Pythonu postavená na access-manageru**
  , která jádro volá přes Python vazby `ithaca-lib`. Žádná
   logika protokolu není dvakrát.
5. **Schémata a verze:** každá vrstva má vlastní číslo verze a vyjednává ho; formáty na drátě
   v `docs/protocols/` – **závazné, bajt po bajtu**: `apssh-messages.cddl` (schéma zpráv),
   `apssh-protocol.md` (obaly, rámce, otisky, obalení), `apssh-registry.md` (seznam zařízení),
   `apssh-log-events.md` (katalog logu), se zlatými vektory v `tests/fixtures/apssh/`
   a nezávislým generátorem `tools/apssh/` (křížová kontrola, ne implementace). **Tento dokument
   je přehled; při rozporu platí formát.** Změna L5 nesahá na L2. **Názvy polí vždy
   celými slovy, žádné zkratky** (`version`, ne `v`) – platí pro CBOR na
   drátě, `apssh.device.json`, JSON API i klíče v Redisu.
   Katalog řídicích zpráv a chyb: [`docs/protocols/apssh-messages.md`](../protocols/apssh-messages.md).
6. **Aplikace mimo protokol:** most, obrazovka, vstup, schránka, disky jsou platformní komponenty
   `ithaca-lib`, ale **nepatří do `ithaca::apssh`**; aplikace (vzdálený přístup, chat) žijí v repu
   aplikace.
7. **Volby sestavení:** `ITHACA_LIB_WITH_APSSH` (celé), server bez GUI a médií, chat bez mostu
   a disků.
8. **Rozpočet velikosti:** vrstva do ~5 000 řádků; když přeroste, dělá dvě věci.
9. **Testy ve třech patrech:** jednotkové (sans-I/O jádra, zlaté vektory), shodové (C++ = Python),
   celé spojení (L6 proti falešné službě v procesu a proti relay s Redisem v kontejneru).

---

# Vodorovně – vrstvy

## A2. L0 – platforma (`ithaca-lib`)

| Komponenta | Dává vrstvám nad sebou | Adaptéry |
|---|---|---|
| `net` | rozhraní, adresy, identita sítě, změny sítě, TCP/UDP | BSD sockety · Winsock |
| `crypto` | AEAD, ECDSA a ECDH P-256, X25519, HKDF, AES-KW/SIV, scrypt; **identita v čipu** (P-256, Secure Enclave / TPM / StrongBox); offload do HW / OS | mbedTLS (PSA) · CryptoKit · CNG |
| `discovery` | ohlášení a hledání v LAN (DNS-SD / mDNS, UDP multicast) | Bonjour · DnsService (Windows) |
| systémová proxy | nastavení proxy, PAC/WPAD, ověření přes OS (NTLM/Kerberos) | CFNetwork · WinHTTP/SSPI |
| `config` | adresář konfigurace podle konvence ithaca-legacy (`ithaca::configDir()`), **jednotně pro macOS i Windows**, rozsah uživatele – viz pod tabulkou | Known Folders · Foundation |
| `osauth` | ověření hesla účtu OS (Windows `LogonUser`, macOS PAM / Open Directory, Linux PAM), spuštění procesu pod účtem, info o účtu a verzi OS | Win32 · PAM |
| `log` | logovací subsystém `ithaca::log` z ithaca-legacy (`sdk/util/log.h`): úrovně, kanály podle komponent, soubor s rotací v adresáři konfigurace (`openAppLog`), černá skříňka; **klient loguje vše** (do profilu uživatele), nikdy tajemství, tokeny ani kódy; nad ním **deterministický log událostí** protokolu (viz pod tabulkou) | – |

**Nic nového, co knihovna už má.** Protokol stojí na hotových komponentách `ithaca-lib` a jejich
závislostech – nepřidává vlastní konfiguraci, JSON ani logger:

| Potřeba | Hotová komponenta |
|---|---|
| chyby hodnotou | `core` – `Result<T>`, `Status` |
| JSON a CBOR | `io` – `json_file.h` (nlohmann/json: text i CBOR), `flat_json.h` |
| konfigurace | `io::LayeredConfig` – výchozí hodnoty → uživatelský plochý JSON → přepsání z prostředí a příkazové řádky |
| složka konfigurace | `util::config_dir` – společná složka, přesměrování `ITHACA_CONFIG_DIR` / parametrem |
| atomický zápis souboru | `io::FileWriter` |
| log | `ithaca::log` – úrovně, kanály, odběratelé, soubor s rotací, černá skříňka |
| vlákno služby, úlohy | `tasks` |
| podprocesy (shell, `exec`) | `process` |

**Konfigurace v JSON (`io::LayeredConfig`):** nastavení klienta i **služby bez obsluhy** je plochý
JSON (klíč → hodnota, hierarchie tečkou) `apssh.json`; každý klíč jde přepsat proměnnou prostředí
`APSSH_<KLÍČ>` nebo `--klíč=hodnota`. Příklad služby s tunelem:

```json
{
  "relay": "relay.example.org",
  "realm": "apssh",
  "role": "client",
  "log.level": "info",
  "tunnel.web.target_device": "PC-doma",
  "tunnel.web.listen": "127.0.0.1:8080",
  "tunnel.web.destination": "127.0.0.1:3000",
  "tunnel.web.reconnect": true
}
```

Heslo ani jiné tajemství v konfiguraci **nikdy není** (zadává se při startu, B2). Python čte tutéž
konfiguraci přes knihovnu (`apssh.Config`), ne vlastním kódem.

**Deterministický log událostí (zákon 9) – nad `ithaca::log`:** všechno, co protokol loguje, je
**událost z katalogu** `docs/protocols/apssh-log-events.md` – žádný volný text.

- Událost jde do `ithaca::log::Logger` jako běžný záznam: **kanál** = komponenta (`apssh.secure`,
  `apssh.service`, …), **úroveň** z katalogu, **zpráva** = kompaktní JSON objekt `{"event":…,
  pole v pořadí z katalogu}`. Jména událostí a polí celými slovy, hodnoty jen z výčtů, čísla, id
  a otisky; chybový kód z katalogu zpráv. Soubor s rotací, černou skříňku a úrovně kanálů dává
  logger – nic se nestaví znovu.
- Zpráva události může být delší než 255 B, na které logger řeže běžné záznamy – události se
  zapisují **přidanou cestou bez ořezu** (přetížení v `ithaca::log`, stávající chování beze změny).
- **Stejná událost dá vždy stejnou zprávu**; čas přidává až logger. Testy si připojí odběratele
  (`addSubscriber`) a posloupnost (kanál, úroveň, zpráva) **porovnají bajt po bajtu** se zlatým
  souborem. Pořadí událostí je dané pořadím kroků protokolu, ne souběhem vláken (události píše
  jen vlákno služby L6).
- **Jeden tvar všude:** C++ i Python, klient i relay píšou stejnou zprávu stejným kodérem
  z knihovny. Python si připojí odběratele (`apssh.log.add_sink`); relay z něj skládá řádky JSON
  na `stdout` a auditní stopu (část S): `{"time", "level", "component", …pole zprávy}`.
- Nikdy tajemství, hesla, kódy, tokeny ani klíče; e-mail zkráceně.

**Kam se co ukládá (`config`, jednotně na macOS, Windows i Linuxu):** jedno pravidlo – **společná
složka `.ithaca-config`** a v ní soubory s předponou `apssh.`; liší se jen kořen podle OS (dává
ho `util::config_dir`: vytvořit, ověřit zápisem; zápis atomicky přes `io::FileWriter`, odchylku
hlásit v logu a UI).

Vše je v **rozsahu uživatele** – apssh běží pod účtem přihlášeného uživatele (B4). Složku dává
`util::config_dir` (společná složka `.ithaca-config`, **každý soubor začíná identifikátorem
aplikace `apssh`** – pravidlo knihovny):

| Windows | macOS | Linux | Co tam je |
|---|---|---|---|
| `%LOCALAPPDATA%\.ithaca-config\` | `~/Library/Application Support/.ithaca-config/` | `~/.config/.ithaca-config/` | `apssh.device.json` (profil zařízení), `apssh.json` (konfigurace), `apssh.user_key.wrapped`, `apssh.device_list.cbor`, `apssh.prefs.json` (nastavení okna), `apssh.log` |

- **Windows `%LOCALAPPDATA%`, ne `%APPDATA%`** (jediná odchylka od ithaca-legacy): `%APPDATA%`
  (Roaming) se v doménách synchronizuje mezi počítači – identita zařízení musí zůstat na jednom
  stroji. Registrace ani nic jiného nepotřebuje práva správce. `util::config_dir` dnes na Windows vrací
  `%APPDATA%` – dostane volbu „místní, nesynchronizovaná složka“ (malé rozšíření komponenty).
- **`apssh.device.json` má na všech systémech stejný formát** (plochý JSON jako `state.json`
  v ithaca-legacy): `device_id`, `name`, `device_class`, `signing_key_ref` (podpisový klíč),
  `key_agreement_key_ref` (dohodový klíč), `os_account`, `relay`, `realm` (vybraný v kroku 3),
  `service_key` (veřejný klíč relay z `compat`), `role` (`client` ·
  `server` · `both`), `registration_state`
  (`unregistered` · `registering` · `adding` · `registered`), `user_id` (po registraci),
  **`user_public_key`** (veřejný uživatelský klíč – proti němu se ověřuje každý seznam),
  `highest_device_list_version` (ochrana proti vrácení starého seznamu). Jediné pole závislé na OS
  jsou hodnoty `signing_key_ref` a `key_agreement_key_ref` (název klíče v CNG / TPM; na macOS
  `dataRepresentation` klíče Secure Enclave uložená v profilu – ověří S11); soukromý klíč
  v souboru nikdy není.
- **`os_account`** = účet OS, pod kterým apssh běží; každý uživatel OS na počítači má vlastní
  profil a vlastní identitu zařízení.
- `apssh.user_key.wrapped` = uživatelský klíč zamčený dohodovým klíčem čipu; `apssh.device_list.cbor` =
  poslední podepsaný seznam zařízení.
- **Stav stavby (profil ve verzi formátu 1, [api/apssh_profile.md](../api/apssh_profile.md)):**
  `name`, `device_class`, `role`, `relay` a `realm` mění uživatel, proto jsou v `apssh.json`
  (nastavení), ne v `apssh.device.json`; ten nese `format_version`, identitu, připnutý klíč
  služby (`relay`, `service_key`, `service_key_fingerprint`) a účet. `registration_state` má
  hodnoty `unregistered` · `registered` · `lost` – rozpracovanou registraci a přidání drží relay
  a zařízení je po startu zjistí z `hello`, do profilu se nepíšou. **Dokud není čip**, leží
  soukromé klíče zařízení v souboru `apssh.device_keys` (jen pro uživatele: `0600` / ACL)
  a `signing_key_ref` / `key_agreement_key_ref` mají hodnotu `software:apssh.device_keys`.
  Soubory s klíči, účtem a stavem jsou jen pro uživatele; složku profilu chrání zámek
  `apssh.lock` (jeden proces). Parametr `config_dir` se ve fasádě jmenuje `directory`
  (`Device::open`), v Pythonu `profile`, v programu `apssh` `--profile`.
- **Víc zařízení na jednom stroji (zkoušky):** složku jde přesměrovat tak, jak to knihovna už
  umí – proměnnou `ITHACA_CONFIG_DIR` nebo parametrem `Client.open(config_dir=…)`; každý adresář = samostatné
  zařízení s vlastní identitou. Tak jde na jednom počítači pustit dvě zařízení proti sobě
  (místní IPC a případné porty se odvozují od adresáře profilu, takže se nepotkají).
- Záložní umístění `~/.ithaca-config` jako v ithaca-legacy; když nejde zapsat, apssh to ohlásí
  v logu a v UI.

`ithaca-lib` je overlay nad HW a OS – kryptografie a síť se mohou přesunout do čipu / systému bez
změny vrstev nad ní.

## A3. L1 – transport (`apssh::transport`)

**Co dělá:** spolehlivou trubku bajtů (`Link`) a nespolehlivou (`DatagramLink`) k protějšku nebo ke
službě; nic neví o identitě ani obsahu.

| # | Cesta | Kdy |
|---|---|---|
| 1 | napřímo TCP (+ UDP) na port protokolu (výchozí 2022) | **po MVP** (deferred) – bez hledání v LAN nikdo nezná adresu |
| 2 | služba: WebSocket přes TLS :443 | běžné sítě |
| 3 | služba přes HTTP proxy: `CONNECT :443` | firemní sítě |
| 4 | tunel v HTTP/2–3 (RFC 8441, MASQUE) | po MVP |
| 5 | **hole punching** (napřímo přes NAT, UDP; vždy s pádem na službu) | **MVP – krok M1c**, po páteři |

- **Hole punching (cesta 5, M1c):** přímá cesta mezi dvěma zařízeními, když to jejich sítě dovolí;
  jinak spojení zůstane na relay – **cesta přes 443 a proxy funguje vždy** (zákon 7), přímá je
  jen rychlejší.
  - Relay je jen **domluvčí**: přes řídicí spojení předá oběma stranám kandidátní adresy
    protějšku (místní adresy zařízení a veřejnou adresu, jak ji relay vidí na svém portu UDP).
    Kandidáti od relay jsou **neověřený údaj** (zákon 2): relay tím umí jen spojení zdržet nebo
    poslat sondy jinam, proto je sond málo a jsou malé.
  - Po přímé cestě jde **tentýž apssh obal** (Noise NN + podpisy čipem, kontrola seznamu
    zařízení) a v něm SSH s heslem – důvěra je stejná jako přes relay, jen relay už nevidí ani
    objem a časy.
  - UDP je nespolehlivé, SSH chce proud: mezi UDP a apssh obalem je **spolehlivá vrstva**
    (hotová knihovna, ne vlastní; výběr ve spiku S8). `Link` nad ní vypadá pro vyšší vrstvy stejně.
  - **Přímá cesta má přednost** – přenos přes relay je pomalejší a **stojí peníze za každý GB**
    (placený server). Při `connect` startují relay noha a sondy zároveň; spojení se naváže po
    přímé cestě, je-li do krátké meze hotová (výchozí 1,5 s), jinak po relay, a sondy běží dál.
    Přímou cestu k zařízení si `Dialer` pamatuje pro další spojení, dokud žije.
  - **Běžící spojení se mezi cestami nestěhuje** (jednoduchost). Aplikace ale dostane událost
    `PathChanged` (přímá cesta je k dispozici) a **objemné proudy otevře znovu po ní** – obrazovka
    a přenos souborů se tak z relay přesunou samy (obraz začne klíčovým snímkem, sftp naváže od
    offsetu); shell a tunely doběhnou tam, kde začaly.
  - **Vidět a měřit:** `Connection.path` (`direct` · `relay`), počty bajtů po každé cestě v logu
    událostí a v okně spojení; relay počítá přenesené bajty na účet (audit) a umí **strop dat
    přes relay** na účet a den (konfigurace realmu, výchozí bez stropu) – je to jen hlídání
    nákladů, ne bezpečnost.
  - Kde neprojde: symetrický NAT na obou stranách (CGNAT), sítě jen s proxy, zakázané UDP – tam
    zůstává relay. Dvě zařízení v jedné LAN se přes místní kandidáty najdou napřímo taky.
  - Spike **S8** (před M1c): úspěšnost na skutečných sítích, volba spolehlivé vrstvy, port UDP
    na relay.
- Zkouší souběžně, drží první funkční (`Dialer`). **Páteř (M1a) a M1b: jen cesty 2 a 3**
  (přes relay); `Listener` pro port 2022 přijde s přímou cestou po MVP.
- **Inspekce TLS po cestě nevadí:** vnější TLS je jen dopravní obal, systémová důvěra, bez
  pinování; důvěra stojí na identitách v L2. Skutečné HTTPS / WebSocket, nic se nepřestrojuje.
- **Ověření TLS přes OS** (Windows `CertGetCertificateChain`, macOS `SecTrustEvaluateWithError`),
  ne přes vlastní úložiště mbedTLS – firemní CA pro inspekci jsou jen v úložišti OS. Na Linuxu je
  úložištěm systému svazek CA distribuce (`SSL_CERT_FILE` / `SSL_CERT_DIR`, jinak běžné cesty)
  a řetěz ověří mbedTLS. **Ověření nejde vypnout**; testy mají jedinou výslovnou volbu „věř
  právě tomuto kořeni“ (`crypto::TlsTrust::testRoot`).
- **Relay musí mít TLS s platným veřejným certifikátem** – minimálně od bezplatné certifikační
  autority (Let's Encrypt, obnova přes ACME); self-signed se nepřijímá, klient ověřuje systémovou
  důvěrou. Proto adresa relay je v praxi FQDN; IP jen s veřejně platným certifikátem na tu IP.
- Malé rámce, keepalive. Po výpadku **nový handshake** obalu relay (žádná obnova relace tokenem).
- **Výpadek sítě = opakování (retries):** řídicí spojení se znovu navazuje **stále**, s rostoucí
  prodlevou 1 → 2 → 4 … nejvýš 30 s (s náhodnou odchylkou), a při změně sítě hned. Spojení
  k zařízení (shell, příkaz, sftp, tunel, obrazovka) při výpadku skončí jako u `ssh`; klient
  nabídne **Připojit znovu** (heslo jen když cíl nemá povolení, B2), sftp v okně Soubory naváže od `.part`,
  tunely a obrazovka se otevřou znovu.
- **Adaptéry portu `Link`:** trubka v paměti (testy celého spojení v procesu) a **vlastní
  WebSocket nad sokety** (`net`, TLS z `crypto` s ověřením přes OS) – jeden kód se stejným chováním
  na macOS, Windows i Linuxu, s vypnutým Nagleovým algoritmem (malé rámce shellu a ovládání hned).
  **M1a: bez proxy**; cesta 3 (proxy) přijde v M1b. Před ní spike S7 změří WebSocket přes
  zásobník OS (WinHTTP; na macOS `NSURLSession`) – zpoždění malých rámců, propustnost, výpadek,
  přihlášení k proxy. Projde-li, stane se adaptérem **jen pro cestu přes proxy**; jinak se do
  vlastního zásobníku doplní `CONNECT` a přihlášení přes SSPI / GSS.
- **Postaveno (M1a):** `net` (sokety), `crypto::TlsClient`, `transport::Link` s adaptéry WebSocket
  přes TLS a trubka v paměti, `transport::LinkRunner` (vlákno spojení, opakování pokusů)
  a nad nimi `connection::ControlConnection` a `connection::SessionConnection`
  ([api/apssh_transport.md](../api/apssh_transport.md), [api/apssh_connection.md](../api/apssh_connection.md)).
  Místo pro proxy je v kódu připravené dvojí – další adaptér portu `Link`, nebo krok `CONNECT`
  mezi TCP a TLS – a vybírá se funkcí `LinkOpener`; vrstvy nad transportem se nezmění.
  Zjištění změny sítě zatím chybí (`reconnectNow()` volá vrstva nad tím).
- Formát `docs/protocols/apssh-tunnel.md`.

## A4. L2 – secure (`apssh::secure`, sans-I/O)

**Co dělá:** všechny kryptografické konstrukce protokolu na jednom místě (snadné posouzení
a fuzzing); nic jiného.

- **Obal relay** – kdo smí na službu: handshake s identitou zařízení (vůči `apssh-relay`).
  **Konstrukce: Noise NK + podpis čipem.** (1) Zařízení zná
  veřejný klíč relay (X25519) z `compat` (krok 2), uložený v `apssh.device.json`. (2) Handshake Noise NK:
  zařízení jen s jednorázovým klíčem (čip X25519 neumí), relay se prokáže svým klíčem. (3) Uvnitř
  zařízení pošle veřejný klíč a **podpis hashe handshaku klíčem v čipu** (ECDSA P-256); relay
  ověří → ví, které zařízení to je. Obal relay je jen brána (zásada E), důvěru mezi zařízeními
  nenese. Sada: `Noise_NK_25519_ChaChaPoly_SHA256`.
- **apssh obal** – šifra od konce ke konci mezi dvěma zařízeními; prolog `apssh/1` + id zařízení;
  neznámá / odvolaná identita (rozhodne L4) → zavřít bez odpovědi.
  **Konstrukce: Noise NN + podpisy čipem na obou stranách.**
  (1) Handshake Noise NN – obě strany jen s jednorázovými klíči (čip X25519 neumí). (2) Každá
  strana pošle veřejný klíč a **podpis hashe handshaku klíčem v čipu** (ECDSA P-256). (3) Každá
  ověří, že klíč protějšku je v **seznamu zařízení podepsaném uživatelským klíčem** (L4) – tady
  vzniká důvěra, relay ji nepodvrhne. (4) Prolog `apssh/1` + obě id zařízení. Stejný kód jako
  obal relay (liší se, kdo podepisuje). Sada: `Noise_NN_25519_ChaChaPoly_SHA256`. Spike S20 jen
  ověří podpis čipem na obou platformách.
- **Přesné podpisy handshaku (oba obaly):** `podpis = ECDSA-P256-SHA256(kontext ‖ role ‖ h)`,
  kde `kontext` = `apssh/1 relay` nebo `apssh/1 e2e` (ASCII), `role` = `init` nebo `resp`,
  `h` = hash handshaku Noise; podpis **surový r‖s, 64 B**. Stejný klíč čipu tak nikdy nepodepíše
  totéž pro dva účely. **Kontroly:** protějšek ≠ já (jinak zavřít – obrana proti odrazu vlastního
  podpisu); volající ověří, že protějšek = požadované `target_device_id`; obě id jsou v prologu.
  **Kdy se posílají:** `h` je **konečný** hash handshaku (po poslední zprávě Noise); každá strana,
  která podepisuje, pošle jako **první šifrovaný rámec** svým směrem CBOR `{signing_key,
  signature, protocol_versions}`; dokud protějšek rámec neověří, žádná jiná data nepřijme.
  V obalu relay podepisuje jen zařízení.
- **Verze protokolu od konce ke konci:** verze je součástí prologu (`apssh/1`); protějšky si
  podporované verze vymění **uvnitř** apssh obalu a obě ověří, že vyjednaná = nejvyšší společná
  (vyjednání přes relay se nedá snížit).
- **Párování v LAN krátkým kódem – standardní PAKE**: **CPace** (doporučení
  CFRG), záloha **SPAKE2** (RFC 9382) – protokoly navržené pro „dvě zařízení + krátký kód“, s důkazy
  bezpečnosti; ověření zlatými vektory z RFC. Pro uživatele stejné: oba vidí kód (6 číslic /
  4 emoji), porovnají a potvrdí. Výběr mezi CPace a SPAKE2 ve spiku S24.
- **Zprávy – MLS** (RFC 9420) místo vlastních obálek: standard IETF pro
  šifrované zprávy mezi více zařízeními, s **dopřednou bezpečností** a obnovou po kompromitaci;
  konverzace = skupina MLS (1:1 přítel = všechna zařízení obou; vlastní zařízení = skupina
  uživatele); **skupiny přátel** pak jsou jen další použití (dřív odložené). Služba (L5) je
  „delivery service“ MLS: schránka a úložiště key packages. Knihovna **mlspp** (Cisco, C++, BSD-2) –
  **pozor:** její kryptografie stojí na OpenSSL; spike S25 rozhodne mezi vlastním poskytovatelem
  kryptografie pro mlspp nad portem `crypto` (PSA, bez OpenSSL) a OpenMLS (Rust, MIT, vazba přes C).
  Identita v MLS = identita zařízení podepsaná uživatelským klíčem (L4).
- **Otisky klíčů (vždy aspoň 64 znaků ASCII):** otisk = **SHA-256** nad
  kanonickým tvarem veřejného klíče s předponou podle druhu (`apssh-device/1`, `apssh-user/1`,
  `apssh-service/1`) – stejné bajty klíče tak nedají stejný otisk v jiné roli. Zobrazení:
  **64 hex znaků** (0–9, A–F), ve **16 skupinách po 4**, 4 řádky po 4 skupinách; porovnává se
  vždy celý. Platí pro otisk zařízení (= id zařízení), **kód bezpečnosti** (otisk uživatelského
  klíče), **párovací kód** (R2) i otisk klíče služby. Zkrácený tvar (`3F9A…0C21`) jen jako popisek v seznamech, nikdy
  k porovnání. **Přesné bajty:** `SHA-256(role ‖ 0x00 ‖ klíč)`,
  role ASCII bez ukončení; klíč: P-256 (čipu i uživatelský) nekomprimovaný SEC1 (65 B), X25519 surový
  (32 B). Zlaté vektory v `docs/protocols/`.
- **Obalení tajemství** – pro identitu zařízení: jednorázový klíč P-256 odesílatele + **dohodový
  klíč** příjemce (ECDH), HKDF-SHA256 s `info` = `"apssh-wrap/1"` a pěti složkami s délkou: `user_id`, `device_id`
  příjemce, účel, **jednorázový veřejný klíč a dohodový klíč příjemce** (oba klíče jsou tak
  svázané s výsledkem), AES-256-GCM. Příjemce po rozbalení ověří, že veřejná část rozbaleného
  uživatelského klíče = `user_public_key`, ze kterého počítal párovací kód (relay nepodstrčí
  cizí obal). Obaluje se **jen** na dohodový klíč, jehož `key_agreement_signature`
  odesílatel ověřil podpisovým klíčem příjemce (L4).
- **Klíče médií** – HKDF z apssh obalu pro datagramy L3 (explicitní nonce, okno proti přehrání).
- Formát `docs/protocols/apssh-protocol.md`; zlaté vektory; **fuzzing je podmínka vydání**.

## A5. L3 – session (`apssh::session`)

**Co dělá:** kanály nad zabezpečenou trubkou.

- **SSH** (libssh nad mbedTLS) uvnitř apssh obalu: identitu volajícího už prokázal apssh obal
  (L2), SSH ji převezme; v SSH je jen **keyboard-interactive – heslo účtu OS na cíli** (háček,
  ověří `osauth`). Čip se do libssh nezapojuje. Multiplex kanálů.
- **Háček schválení v přihlášení SSH:** L6 doručí aplikaci `Request` s id volajícího zařízení
  (z apssh obalu); politika aplikace rozhodne, zda SSH server přijme ověření `none` (zařízení už
  má povolení), nebo chce heslo. Požadavek SSH `access-end@apssh` od volajícího povolení ruší.
  apssh: heslo při prvním spojení zařízení, povolení trvá do odvolání (B2).
- **Heslo dodává volající přes API:** `connect(cíl, password=…)` nebo zpětný dotaz
  (`PasswordRequired` → `connection.provide_password(…)`). Knihovna heslo **neukládá**; pro
  služby bez obsluhy nabízí `apssh.Credential` – tajná hodnota držená jen v paměti (nulovaná při
  zániku, nikdy v logu ani ve výpisu objektu), kterou `connect(…, reconnect=True)` použije při
  každém obnovení spojení.
- **Kanály:** proud (SSH kanál), požadavek/odpověď, **datagram** (apssh media: tenký UDP protokol
  – FEC Reed-Solomon, bez opakování, řízení toku podle zpoždění; záloha proud). Typ kanálu je ve
  jmenném prostoru aplikace (`apssh.shell`, `chat.messages`, …); standardní SSH kanály
  (`session`, `direct-tcpip`, sftp) zůstávají pro aplikace, které je chtějí.
- Formát `docs/protocols/apssh-media.md`.

**Stav stavby (první krok M1a).** Komponenta `apssh_ssh` umí `exec` s heslem účtu OS; formát je
v [`docs/protocols/apssh-ssh.md`](../protocols/apssh-ssh.md). Jak se rozhodly otevřené body:

- **Klíč hostitele SSH** není klíč zařízení (čip se do libssh nezapojuje): cíl má vlastní
  softwarový klíč Ed25519 v profilu a pošle ho **úvodní výměnou uvnitř apssh obalu** těsně před
  SSH; volající v SSH přijme jen tento klíč. Důvěru tak dál nese apssh obal, SSH nemá žádné
  „důvěřuj při prvním použití“ ani `known_hosts`.
- **`access-end@apssh`** je žádost `subsystem` na kanálu `session` (libssh neumí poslat vlastní
  globální požadavek), ne globální požadavek SSH.
- **Povolení** drží cíl jen v paměti (`ssh::AccessControl`); počítadla špatných hesel a blokace
  ukládá do profilu, aby přežily restart.
- **Heslo od volajícího** je zpětné volání (`ssh::PasswordProvider`), které knihovna zavolá, jen
  když cíl heslo chce; `apssh.Credential` a obnova spojení zatím nejsou.
- libssh je pod LGPL-2.1 a linkuje se **staticky** do programu `apssh` i do sdílené knihovny
  `apssh` (uživatel to schválil: zdroje jsou veřejné); staví se jen s volbou
  `ITHACA_LIB_WITH_APSSH_SSH` (výchozí vypnuto). Co se má při šíření přiložit:
  [api/third_party.md](../api/third_party.md#libssh).
- Chybí: shell s terminálem, sftp, přesměrování portů, datagramy, schválení relace uživatelem cíle.

## A6. L4 – identity (`apssh::identity`, sans-I/O)

**Co dělá:** komu se věří. Žádná síť – úložiště přes port `IdentityStore`.

- **Zařízení:** identita v čipu (L0), **dva klíče P-256 v čipu**: **podpisový** = identita (id, otisk, podpisy handshaků obou obalů) a **dohodový** (jen k odemčení tajemství zamčených pro toto zařízení, např. uživatelského klíče); dohodový je podepsaný podpisovým a v seznamu zařízení jsou oba; uživatel porovnává jen otisk podpisového; **vzniká po instalaci** (první start služby, ještě před registrací – potřebuje ji i místní režim) spolu s **profilem zařízení** (id, jméno, třída, odkaz na klíč v čipu, adresa služby, stav registrace; umístění viz L0 `config`), id = otisk veřejného klíče; **třída zařízení**: počítač
  (hlavní – drží uživatelský klíč, potvrzuje a odvolává zařízení) / telefon (vedlejší – přidá se jen
  potvrzením na počítači, sám nepotvrzuje, dostane jen tajemství svých aplikací).
- **Uživatelský klíč identity:** podpisový klíč uživatele (sdílené tajemství jen na počítačích);
  podepisuje **seznam zařízení**; jeho otisk = **kód bezpečnosti** (přidáním zařízení se nemění).
  **ECDSA P-256 v softwaru, podpis deterministický (RFC 6979), surový r‖s 64 B** – všechny podpisy
  protokolu tak dělá jedna křivka a jedna knihovna (mbedTLS Ed25519 neumí); na disku jen **zamčený dohodovým
  klíčem čipu** daného zařízení – bez čipu ho nikdo neotevře.
- **Seznam zařízení – přesný tvar:** **deterministické CBOR**
  (RFC 8949 §4.2.1; kóduje jen ten, kdo podepisuje – vždy jádro knihovny, i z Pythonu; všichni
  ostatní pracují s přijatými bajty a dekódují **přísně**: neznámé pole, opakovaný klíč nebo
  nekanonický tvar = `invalid`) `{version,
  previous_list_hash, user_id, realm, issued_at, devices: [{device_id,
  name, device_class, signing_key, key_agreement_key, key_agreement_signature, added_at}]}`
  + podpis ECDSA P-256 uživatelským klíčem nad těmito bajty (kontext `apssh-list/1`:
  `ECDSA-P256-SHA256("apssh-list/1" ‖ list_bytes)`). Podpis ECDSA je tvárný, proto se **porovnává
  a hashuje jen `list_bytes`**, nikdy podpis; zlaté vektory a test, že dva podpisy téhož seznamu
  jsou bajtově shodné. `version` = verze seznamu (jen roste),
  `previous_list_hash` = SHA-256 bajtů předchozí verze (řetěz, první seznam 32 nul),
  `key_agreement_signature` = `ECDSA-P256-SHA256("apssh-ka/1" ‖ device_id ‖ key_agreement_key)`
  podpisovým klíčem čipu. **Obal:** CBOR pole `[list_bytes, signature]` – podpis se ověřuje nad
  přijatými bajty, **nikdy se nekóduje znovu**; pole `devices` seřazené podle `device_id`.
- **Pravidla přijetí seznamu:** podpis se ověřuje vždy a jako první, proti `user_public_key`
  uloženému v profilu; vyšší `version` → přijmout, přičemž u verze **o 1 vyšší** musí navazovat
  `previous_list_hash` (zařízení, které bylo offline přes víc změn, má mezeru – tam rozhoduje
  podpis); **stejná `version` jen se shodnými bajty** (jinak rozdvojení →
  varování v UI, nic se nemění); nižší → odmítnout. Proti zadržení a vrácení seznamu relayem:
  zařízení si **uvnitř apssh obalu vymění `(version, hash)`** a novější seznam si předají přímo;
  `hello` nese aktuální seznam zařízení a relay převezme vyšší platný (i po obnově Redisu ze
  zálohy). Při schválení přidání schvalující počítač **ověří `key_agreement_signature`**
  podpisovým klíčem, jehož otisk uživatel porovnal, a **sám** ze svého seznamu určí, které
  zařízení se nahrazuje (údaj od relay je jen nápověda); podpisový klíč nového zařízení kryje
  párovací kód, který uživatel porovnal. Uživatelský klíč je odemčený jen po
  dobu schvalování / podpisu, pak se z paměti smaže.
- **Kontakty:** uživatelský klíč přítele + jeho podepsaný seznam; pravidla: podepsané nové
  zařízení přítele → přijmout + upozornit; nový uživatelský klíč přítele → varování, zprávy stojí
  do nového ověření. Kontakt drží **uživatelský klíč a e-mail** přítele (e-mail = jeho adresa);
  uživatel si k němu smí dát **vlastní lokální alias** (vidí ho jen on, přítel ani služba ne).
- **Sdílená tajemství:** obalené kopie pro každé zařízení (konstrukce v L2), jmenný prostor podle
  aplikace, třída zařízení, offline doba (výchozí 12 h, `standard` 30 dní). Obnovovací klíč je
  odložený (deferred).
- **Místní identity** (místní režim bez služby): kontakt platí místně; povýšení na účet = vazba
  podepsaná oběma zařízeními.
- Formát `docs/protocols/apssh-registry.md` (seznamy, obalená tajemství).

## A7. L5 – service (`apssh::service`)

**Co dělá:** rozhovor zařízení se službou po **řídicím spojení** (jedno na zařízení) a serverová
role téže logiky.

- **Služba a adresy:** relay nese jeden nebo více **realmů** (po instalaci realm `apssh`), adresy
  – **adresa uživatele = jeho e-mail**: pod ním se registruje, podle něj
  ho přítel najde a v chatu ho vidí; uvnitř systému je účet vedený pod neměnným `u_…` (změna
  e-mailu = přepis jedné vazby v relay). Federace později. Konfigurace po instalaci jde **po krocích**:
  1. zadá se **adresa relay** (FQDN nebo IP, volitelně port, výchozí 443; předvyplněná, MSI / pkg ji
     umí převzít jako parametr instalace);
  2. **„Použít“ = test:** spojení na relay a dotaz na verzi – **veřejné API** bez přihlášení
     `GET /apssh/v1/compat?client_version=<verze>`; **o kompatibilitě rozhoduje relay** (pravidlo:
     verze vydání klienta ≥ `minimum_client_version` z konfigurace relay, výchozí = hlavní a menší
     verze relay); odpověď nese verzi relay, minimální verzi klienta a **celý veřejný klíč
     služby** `service_key` (X25519, handshake obalu relay) – z konfigurace relay, v MVP bez rotace; klient ukáže **otisk
     `service_key`** (`apssh-service/1`) a MSI / pkg ho umí převzít jako parametr instalace –
     pak ho jen porovná (proxy s inspekcí TLS ho nepodstrčí);
  3. když verze projde, klient požádá o **seznam realmů**: `GET /apssh/v1/realms` → které realmy
     relay nese, **jaká je v nich kapacita** (sloty: celkem / volné) a zda jsou zamčené; uživatel realm vybere
     (instalace ho umí předvybrat). Spolu s realmem uživatel volí **Zaregistrovat** nebo **Přidat
     k mému účtu**. **Registrace jen do volného slotu:** pro registraci jdou vybrat jen nezamčené
     realmy s volným slotem; **když žádný není, nelze pokračovat**. Pro přidání zařízení jde
     vybrat i plný nebo zamčený realm (označený „jen pro přidání zařízení“). Slot definitivně
     přidělí relay až po kódu z telefonu (R1).
  - **Kapacita realmu:** po instalaci **256 slotů** v každém realmu; mění je **správce relay
    v administraci** (MVP). **Slot = uživatelský účet**: kdo už v realmu
    účet má, jen **přidává další zařízení** – slot nebere a plný ani zamčený realm mu nevadí.
  - **Zamčení realmu:** relay umí realm **uzamknout pro nové registrace** (`locked`), nastavuje
    správce v administraci (MVP); zamčený realm se v nabídce ukáže, ale vybrat nejde – jako plný.
  - **Nové realmy** zakládá správce v **konfiguraci relay** (jméno, sloty); konzole mění jen sloty
    a zámek.
  - **Klient rozliší příčinu** a chybu oznámí podle ní: nekompatibilní verze (aktualizovat) ·
    nedostupný relay / neplatný certifikát · žádný realm s volným slotem (nelze pokračovat).
  - Adresa relay, vybraný realm a klíče služby se ukládají do profilu zařízení; každý krok
    se loguje (L0 `log`). Změna relay nebo realmu = nová registrace; místní kontakty zůstávají.
- **Uživatel** = účet svázaný s **e-mailem** (neměnné interní `u_…`); druhý faktor TOTP v relay.
  E-mail se ukládá malými písmeny a je **jedinečný v realmu**. **Registrace otevřená všem**
  (rozsah se nepředpokládá velký): ověření e-mailu, limity, služba neprozradí existenci účtu,
  smazání účtu smaže registr, schránku, obalená tajemství i data na ithaca-drive; logy metadat
  30 dní. Nová registrace téhož e-mailu nahradí rozpracovanou (stará → `expired`); má-li e-mail už
  **aktivní účet**, je to **reset účtu** (R3).
- **Limity (Redis `INCR` + TTL):** registrace 5 za hodinu na IP a 3 za hodinu na e-mail; přidání
  zařízení 5 za hodinu na IP (**mez jen podle e-mailu tu není** – cizí člověk by jí zablokoval
  přidání majiteli účtu; kódy hlídá blokace na dvojici účet × zařízení níže); `compat` a `realms`
  60 za minutu na IP; neregistrované řídicí spojení nejvýš 35 minut. Zásah meze jde do auditu
  s polem `limit`, je-li znám realm; jinak do provozního logu (`request_throttled`).
- **Neodeslaný e-mail:** zařízení dostane `unavailable` s `retry_after`, relay zapíše auditní
  událost `email_failed`.
- **2FA:** ověření TOTP v relay (logika z access-manageru: okno ±1 = 30 s, ochrana proti
  opakovanému použití kódu, omezování pokusů). **3 špatné kódy → blokace 15 minut** na danou
  registraci / žádost a na dvojici účet × žádající zařízení (resp. IP u registrace) – **nikdy jen
  na e-mail**, aby cizí člověk se znalostí e-mailu nezablokoval vlastníka. TOTP **nic nešifruje** – otevírá bránu; tajemství TOTP se na
  zařízení nekopíruje. Záložní kódy a obnova jsou odložené (deferred).
- **Cesty (URL):** `/apssh/v1/compat`, `/apssh/v1/realms`, `/apssh/v1/control` (řídicí spojení,
  WebSocket), `/apssh/v1/leg/<uzel>` (datová noha; relay posílá jen číslo uzlu `leg_node`, adresu si
  klient složí sám z adresy relay, kterou zná – relay ho s tokenem nepošle jinam; `session_token`
  jde **v prvním rámci**, ne v URL; `<uzel>` jen z pevného seznamu `map` v nginx), `/reg/<token>` (registrační stránka;
  nginx pro `/reg` loguje bez cesty – tokeny nikdy v logu); konzole správce na vlastním portu jen na `127.0.0.1` hostu (správce přes SSH tunel).
- **Adresy zařízení jsou jen údaj:** relay zapisuje, odkud se zařízení připojilo, do auditu
  a ukazuje poslední adresy vlastním zařízením účtu v info bloku (označené **neověřeno**).
  **Na adrese žádné rozhodnutí nestojí** – zařízení se smí připojit odkudkoli a změna adresy nic
  neznamená. Pravidlo vymáhané jen relayem by důvěru nepřidalo (zákon 2) a TOTP patří k párování
  (zákon 5); cíl chrání identita zařízení v apssh obalu a heslo v SSH.
- **Přítomnost (soukromá):** online jen tomu, komu uživatel dovolil, pro každou aplikaci zvlášť;
  „offline“ a „skrytý“ vypadají stejně.
- **Schránka zpráv** (delivery service MLS): TTL 30 dní, strop velikosti, potvrzení doručení,
  úložiště key packages MLS. Velká data ne – aplikace má vlastní úložiště.
- **Registr:** podepsané seznamy zařízení, obalená tajemství (vydání až po 2FA podle profilu),
  pozvánky a kontakty.
- **Datová noha:** bez obalu relay – stačí **jednorázový `session_token`** (platnost 30 s,
  vázaný na spojení); uvnitř nohy rovnou apssh obal, který teprve prokáže zařízení. Noha má
  keepalive (kratší než `proxy_read_timeout`).
- Formát `docs/protocols/apssh-messages.md`, `apssh-registry.md`.
- **Dělení práce knihovna × relay:** knihovna (`apssh_control`) drží **vše, co je vidět na jednom
  spojení** – obal relay, kodek zpráv, pořadí kroků, oprávnění podle stavu zařízení, ověření
  podpisů a seznamu zařízení, zápis událostí do logu. Relay drží **jen stav sdílený mezi
  spojeními** (účty, seznamy, rozpracované registrace a žádosti, meze, e-maily, TOTP, přítomnost).
  Automat relay (`ControlServer`) vydává **typované příkazy** („založ registraci“, „ověř kód“,
  „ulož seznam“) a čeká na **typovaný výsledek**; bez výsledku kroku brány žádná operace
  neskončí. Popis: [api/apssh_control.md](../api/apssh_control.md); pro Python
  [api/apssh_python.md](../api/apssh_python.md).
- **Implementace serverové role** (`apssh-relay`: access-manager, Redis, nginx, nasazení,
  logy, administrace) je v zadání apssh, část S.

## A8. L6 – fasáda a API (`apssh`)

**Co dělá:** jediné, co vidí aplikace. Skládá L1–L5, drží vlákno služby, frontu událostí, politiku
aplikace.

### A8.1 Bezpečnostní profily – volí vývojář aplikace

**Vždy zapnuté (spodní hranice, nejde vypnout):** identita zařízení v čipu, šifrování od konce ke
konci, podepsaný seznam zařízení, server nevidí obsah.

| Vrstva | `strict` | `standard` | `minimal` |
|---|---|---|---|
| 2FA (TOTP) při registraci uživatele | ano | ano | ne – jen ověření e-mailu |
| přidání zařízení: porovnání párovacího kódu na obou | ano | ano | ano |
| 2FA při přidání zařízení | ano | ano | ne |
| schválení příchozího spojení | heslo účtu OS na cíli, pak povolení zařízení do odvolání | jen od nových protějšků | ne |
| 2FA při spojení | ne – zařízení + heslo; TOTP jen při registraci a přidání zařízení | ne | ne |
| 2FA pro sdílená tajemství | ano, offline 12 h | ano, offline 30 dní | ne |
| místní režim bez služby | ne | ano | ano |
| typické použití | apssh – vzdálený přístup | chat | testy, uzavřená LAN |

Profil jde poskládat i po vrstvách (`Security.custom(...)`); služba může vyžadovat minimum;
uživatel smí profil jen zpřísnit.

### A8.2 Žádosti a politika

Každé příchozí spojení, nové zařízení i nový kontakt je **žádost** (kód `4821`, kdo, odkud, která
aplikace, účel). L6 ji doručí aplikaci jako událost a aplikace odpoví: *povolit* · *zeptat se
uživatele* · *vyžádat 2FA* · *zamítnout*. Mechanismus (kód, háček v přihlášení L3, ověření 2FA
v L5) je v protokolu, rozhodnutí v aplikaci. Fáze 2: passkey (WebAuthn) v telefonu.

### A8.3 Dvě patra API a třídy

- **Jednoduché API** (výchozí) nad **pokročilým** (volby transportu, vlastní kanály, datagramy,
  diagnostika cesty).

| Třída | K čemu | Hlavní metody / vlastnosti |
|---|---|---|
| `Security` | volba vrstev bezpečnosti | `Security.strict()`, `.standard()`, `.minimal()`, `.custom(...)` |
| `Client` | vstupní bod | `Client.open(app=…, security=…)`, `.registered`, `.register(email)`, `.add_to_account(email)` → `DevicePairing`, `.devices`, `.contacts`, `.nearby`, `.connect(cíl)`, `.listen()`, `.events()`, `.secret(název)`, `.close()` |
| `Registration` | registrace uživatele | `.code`, `.expires_at`, `.complete(totp)`, `.safety_code`, `.cancel()` |
| `DevicePairing` | přidání zařízení | nové zařízení: `.expires_at`, `.submit_code(totp)`, `.pairing_code`, `.confirm()`, `.wait_for_approval()`, `.cancel()`; na počítači jako `Request` (`purpose = "add_device"`): `.pairing_code`, `.approve()`, `.deny()` |
| `Device` | zařízení uživatele | `.name`, `.kind` (počítač / telefon), `.fingerprint`, `.online`, `.info` (účet OS, verze apssh, verze OS, poslední adresy – neověřeno), `.remove()` |
| `Nearby` | hledání a párování v LAN | `.start()`, `.found`, `.pair(zařízení)` → `NearbyPairing` (`.code`, `.confirm()`, `.reject()`), `.stop()` |
| `Contact` | přítel | `.address` (e-mail), `.alias` (lokální, volitelný), `.safety_code`, `.verify()`, `.send(…)`, `.connect()`, `.remove()` |
| `Request` | příchozí žádost | `.code`, `.who`, `.purpose`, `.approve()`, `.deny()`, `.require_2fa()`, `.ask_user()` |
| `Connection` | spojení | `.open_stream(název)`, `.open_datagram(název)`, `.path`, `.close()` |
| `Stream` | spolehlivý tok | `.write(data)`, `.read()`, `.close()` |
| `Message` | zpráva (i offline) | `.sender`, `.text` / `.data`, `.sent_at`, `.ack()` |
| `Secret` | sdílené tajemství | `.key`, `.locked`, `.unlock(totp)` |

Události: `NearbyFound`, `MessageReceived`, `RequestReceived`, `ConnectionOpened`,
`ConnectionClosed`, `DeviceAdded`, `ContactChanged`, `SafetyCodeChanged`, `PresenceChanged`,
`RegistrationEmailConfirmed`, `RegistrationExpired`.

### A8.4 Ukázky

Python (chat):

```python
import apssh

client = apssh.Client.open(app="chat",
                           security=apssh.Security.standard())   # vrstvy bezpečnosti volí vývojář

if not client.registered:
    reg = client.register(email="tomas@firma.cz")
    print("Kód registrace:", reg.code)                # porovnej se stránkou z e-mailu, naskenuj QR
    reg.complete(totp=input("Kód z telefonu: "))      # do 5 minut od potvrzení e-mailu
    print("Kód bezpečnosti:", reg.safety_code)

petr = client.contacts.get("petr@example.org")
petr.send("Ahoj!")                                    # doručí se, i když Petr není online

for event in client.events():                         # nebo: async for event in client.events_async()
    match event:
        case apssh.MessageReceived(message=m):
            print(m.sender, m.text)
            m.ack()
        case apssh.RequestReceived(request=r):
            r.ask_user()                              # nebo r.approve() / r.deny() / r.require_2fa()
```

C++ (vzdálený shell):

```cpp
#include <ithaca/apssh/client.h>

auto client = apssh::Client::open({.app = "apssh",
                                  .security = apssh::Security::strict()});
if (!client) { log(client.error()); return; }        // chyby hodnotou (Result), žádné výjimky

auto conn = client->connect("mac@tomas");          // schválení a 2FA řeší framework
auto shell = conn->openStream("apssh.shell");
shell->write("ls\n");

while (auto event = client->nextEvent()) {            // z vlákna aplikace, nikdy neblokuje GUI
    if (auto* data = event->as<apssh::StreamData>()) print(data->bytes);
}
```

### A8.5 Jazyky a pravidla API

- **Jádro C++** (`ithaca::apssh`), pod ním **ploché C API** `apssh_c.h` (C11, neprůhledné ukazatele,
  kódy chyb).
- **Verzování:** do 1.0 se API smí měnit; **od 1.0 semver** – menší verze jen
  přidávají, nekompatibilní změna = nová hlavní verze; **C API se stabilním ABI** (jen přibývají
  funkce, struktury jen za neprůhledným ukazatelem), test kompatibility ABI v CI; zastaralé metody
  s varováním aspoň jednu hlavní verzi. Protokol na drátě se verzuje zvlášť (vyjednávání po
  vrstvách, A1).
- **Python – plnohodnotné API vrstvy sítě** (požadavek 2026-12-13): celý protokol jde používat
  z Pythonu přes **kompilovaná rozhraní – cffi nad plochým C API** (`apssh_c.h`; tvar funkcí si
  Python čte přímo z hlavičky, takže se s knihovnou nerozejde; **jedno kolo na platformu** pro
  všechny verze Pythonu; stejné C API později pro Swift a Kotlin). Třídy, výjimky, `asyncio`
  a typové anotace jsou čistý Python nad ním; události čte Python ve vedlejším vlákně a předává
  je smyčce `asyncio` (C API do Pythonu nevolá). Test hlídá, že C++, C API a Python mají stejný
  seznam metod. Klientské API v Pythonu vzniká **spolu s C++ od M1a** (zákon 8) – nejen v relay, ale v jakémkoli
  pythonovém programu (nástroje, skripty, testy, další aplikace). Balíček `apssh`:
  - **`apssh`** – klientské API L6 se stejnými třídami jako C++ v `snake_case` (`Client`,
    `Registration`, `DevicePairing`, `Connection`, kanály, zprávy), výjimky
    (`apssh.ApprovalDenied`, `apssh.NotRegistered` …), **sync i `asyncio`**, typové anotace
    (`.pyi`);
  - **`apssh.server`** – serverová strana pro `apssh-relay` a další servery: obal relay
    (handshake Noise NK + ověření podpisu čipem), kodeky a schéma zpráv L5, sans-I/O kontroly
    (seznam zařízení a pravidla přijetí, otisky); **bez sítě a vláken** –
    I/O si dělá Python (asyncio, WebSocket), knihovna jen přetváří bajty a zprávy;
  - **`apssh.crypto`** – otisky, ověření podpisů, obalení / rozbalení tajemství (zlaté vektory
    z C++ platí i v Pythonu);
  - **`apssh.testing`** – falešná služba v procesu (`FakeService`), falešný čip;
  - **kola (wheels)** pro macOS, Windows a **Linux** (relay), jedna verze s knihovnou; logika
    protokolu se v Pythonu **nikdy nepíše podruhé** – testy shody C++ = Python (A1 bod 9).
- **C++:** `Result<T>`, události frontou, žádná zpětná volání ze služby do aplikace, nic neblokuje GUI.
- **Jména:** anglicky, celá slova, sloveso pro akci, podstatné jméno pro třídu; jedna třída = jedna
  věc nebo operace.
- **Pro začátečníky:** návod „za 10 minut“ (`docs/api/apssh.md`, Python i C++), ukázky jako testy,
  **falešná služba v procesu** (`apssh.testing.FakeService`), chybové hlášky s radou.

---

# Svisle – řezy (funkce přes vrstvy)

## A9. Řezy R1–R8

### R1 – Registrace uživatele (první zařízení)

1. Aplikace zavolá registraci s **e-mailem** a ukáže **kód registrace** (`7319`).
2. **Relay** pošle na e-mail **jednorázový odkaz** (SMTP), platí **30 minut**.
3. Stránka služby ukáže kód k porovnání; po kliknutí (POST) relay založí uživatele `u_…`
   a tajemství TOTP (Redis) a ukáže **QR** pro autentikátor. Zařízení dostane
   `register_email_confirmed`.
4. Uživatel QR naskenuje.
5. **Do 5 minut od potvrzení e-mailu** zadá kód z telefonu. Relay nejdřív zkontroluje volný slot
   a zámek realmu, pak kód; ok → obsadí slot, účet je „zakládá se“ (TTL 5 min). Jinak se vše
   zneplatní (účet i tajemství TOTP se smažou, slot se uvolní).
6. Spárovaný QR je dál nepřístupný.
7. Zařízení vytvoří **uživatelský klíč identity** a první podepsaný seznam (`account_init`);
   účet → aktivní. `account_init` jde opakovat, dokud běží TTL.

Vrstvy: L6 `Registration` · L5 registrace, e-mail, 5min okno, 2FA · L4 uživatelský klíč, první
seznam zařízení · L2 obal relay · L1 cesta ke službě · L0 identita v čipu.

### R2 – Přidání dalšího zařízení

Nové zařízení vytvoří identitu → přihlásí se (e-mail + TOTP) → relay mu pošle **veřejný uživatelský
klíč** účtu a počítačům účtu **klíče nového zařízení** → obě strany spočítají a ukážou **párovací
kód** → uživatel ho **jednou porovná** a potvrdí **na obou** → počítač zapíše zařízení do seznamu
podepsaného **uživatelským klíčem** a v odpovědi (`device_add_approve` → `device_add_result`) mu
doručí zamčená tajemství (počítači i uživatelský klíč, telefonu jen tajemství jeho aplikací).
Telefon se přidá jen přes počítač. Po přidání relay pošle na **e-mail účtu upozornění „bylo
přidáno nové zařízení“** (jméno, třída, kdy, odkud).
**Párovací kód** = `SHA-256("apssh-pair/1" ‖ 0x00 ‖ signing_key nového zařízení ‖ veřejný
uživatelský klíč)`, zobrazený jako otisk (64 hex, A4) – **nikdy se nezkracuje** (útočník může
zkoušet klíče na obou stranách zároveň, rezerva je 2¹²⁸). Jedno porovnání chrání oba směry
(zákon 2): podstrčí-li relay počítači cizí zařízení, vyjde jiný kód na počítači; podstrčí-li
novému zařízení cizí účet, vyjde jiný kód na něm. **Počítač podepíše až po potvrzení na něm;
nové zařízení přijme uživatelský klíč a seznam až po potvrzení na něm, a jen když je seznam
podepsaný tím veřejným klíčem, ze kterého kód počítalo** – jinak vše zahodí.
**Párování nese jen `pairing_id`** (náhodné, stav v Redisu, platí **5 minut**, **jednorázové –
žádné párování nejde přehrát**). **Relay nic nepodepisuje:** relay je vždy nedůvěryhodný
(zásada E), jeho podpis by důvěru nepřidal – tu nese jen porovnání otisku a kódu bezpečnosti.
Stejně `session_token` datové nohy je náhodná hodnota v Redisu, bez podpisu. Celé přidání se musí vejít do 5 minut, takže **vypnuté zařízení
spárovat nejde**. Žádost dostanou **všechny počítače účtu online**; platí první rozhodnutí,
ostatní dostanou „vyřízeno“. Žádný online → `peer_offline`.
**Rozeslání seznamu:** relay pošle aktuální podepsaný seznam (`device_list_update`) po každém
`hello` a po každé změně.

Vrstvy: L6 `DevicePairing` · L5 2FA, doručení přes schránku, rozeslání seznamu · L4 třída
zařízení, podpis seznamu, výběr tajemství · L2 obálky a obalení tajemství · L0 čip.

### R3 – Odebrání, ztráta, obnova

- **V MVP se zařízení neodebírá – přepíše se novým přidáním:** přidání zařízení se stejným
  jménem (např. po přeinstalaci) **nahradí** jeho starý záznam v seznamu – nová verze seznamu
  už starý klíč nemá. Schvalující počítač to v P3 ukáže („nahradí MacBook 3F9A…0C21“). Výchozí
  jméno = `počítač (účet)` (dva uživatelé OS na jednom PC se nepřepíšou); porovnání po
  normalizaci NFC a bez rozdílu velikosti písmen; shodu určí schvalující počítač sám.
- **Pozor – nahrazení neodvolává:** starý počítač má dál uživatelský klíč (zamčený svým čipem),
  takže umí podepsat vlastní seznam. Bez rotace uživatelského klíče (po MVP) platí: **ztracený
  nebo ukradený počítač = trvalé riziko účtu**, dokud se účet nezaloží znovu (část E).
- **Stav stavby – odvolání a přejmenování:** knihovna umí vydat novou verzi seznamu **bez**
  zařízení (`identity::removeDeviceFromList`, `ControlClient::revokeDevice`, fasáda
  `Device::revoke`, program `apssh revoke`) i s novým jménem (`rename`). Seznam jde relay
  v novém `hello`; relay ho uloží, rozešle a odvolanému zařízení zavře spojení důvodem
  `revoked`. Ostatní zařízení pak odvolané neověří (`peer_unknown`). Platí ale stejné „pozor“
  jako výše: **odvolaný počítač dál zná uživatelský klíč** a uměl by podepsat vlastní vyšší
  verzi seznamu – odvolání chrání před ztraceným telefonem a před zařízením, které klíč nikdy
  nedrželo, ne před kompromitovaným počítačem (to řeší až rotace uživatelského klíče).
- **Ztráta čipu** (vymazání TPM, reset firmware, přeinstalace macOS) = ztráta identity
  i uživatelského klíče na tom počítači; s jediným počítačem = ztráta účtu (obnova je odložená).
  Proto GUI po registraci **důrazně doporučí přidat druhý počítač**. Virtuální stroj bez vTPM
  apssh nespustí.
- **Odebrání** z počítače (seznam bez něj, smazání jeho kopií tajemství, rotace) je **po MVP**
  (deferred).
- **Reset účtu – založení znovu pod stejným e-mailem** (ztráta všech počítačů, vymazaný čip):
  účet se neobnovuje, zakládá se **nový**. Postup je registrace (R1) s jediným rozdílem v kroku
  3: stránka z e-mailu **neukáže nové QR** a chce **kód ze stávajícího autentikátoru**. Po
  správném kódu relay smaže starý registr účtu (seznam zařízení, zamčené klíče, schránku), `u_…`
  a slot ponechá; zařízení vytvoří **nový uživatelský klíč** a nový seznam (verze 1).
  - **Důvěra se nepřenáší** (zákon 2): nový účet má nový kód bezpečnosti. Staré zařízení dostane
    v `hello` stav `unregistered`, ač je místně registrované; seznam podepsaný jiným klíčem **samo
    nepřijme**, ukáže „toto zařízení už k účtu nepatří (účet byl založen znovu)“ a nabídne
    přidat se jako nové zařízení (R2). Místní profil smaže až na pokyn uživatele.
  - Relay reset zapíše do auditu (`account_reset`) a pošle na e-mail účtu upozornění.
  - Kdo má e-mail i autentikátor (např. ukradený telefon), umí účet resetovat a majitele tím
    odříznout; k počítačům se nedostane (nemá klíče ani hesla).
- **Ztráta telefonu** (autentikátoru): obnovovací klíč a záložní kódy jsou odložené (deferred).

Vrstvy: L6 přidání (R2) · L5 rozeslání · L4 seznam (odebrání a rotace po MVP).

### R4 – Spojení a schválení

`connect(peer, app)` → L1 vybere cestu → L2 apssh obal (identita z L4) → L3 SSH přihlášení →
**háček schválení**: L6 doručí aplikaci `Request` → podle politiky aplikace (apssh: heslo účtu OS
na cíli, B2; jiné aplikace: panel / 2FA) → kanály.

Vrstvy: L6 politika, `Request`, `Connection` · L5 `connect`, token nohy · L4 je volající registrovaný
a neodvolaný? · L3 SSH, háček · L2 apssh obal · L1 cesta (443 / proxy; napřímo po MVP).

### R5 – Zprávy (i offline)

`send(peer, app, data)` → L4 seznam zařízení příjemce (i ostatních vlastních) = členové skupiny MLS
→ L2 MLS (šifrování, dopředná bezpečnost) → L5 schránka (TTL 30 dní) → doručení při připojení,
potvrzení. Online
konverzace kanálem L3.

Vrstvy: L6 `Message`, `Contact.send` · L5 schránka · L4 komu · L2 obálky · L1 řídicí spojení.

### R6 – Sdílená tajemství

`secret(app, jméno)` → L4: je v paměti a v offline době? → jinak L5 vydá obalenou kopii až po 2FA
→ L2 rozbalí (čip v L0) → klíč do paměti. Nové tajemství: obalit pro všechna zařízení dané třídy.

Vrstvy: L6 `Secret` · L5 vydání po 2FA · L4 výběr zařízení, offline doba, obnova · L2 obalení.

### R7 – Kontakty (přátelé)

Pozvánka adresou (e-mail přítele) / QR → přijetí → **porovnání kódu bezpečnosti** (otisk uživatelského klíče) →
kontakt. Nové podepsané zařízení přítele → přijmout + upozornit; nový uživatelský klíč přítele →
varování, zprávy stojí. Které aplikace smí kontakt používat, rozhoduje aplikace (chat ano,
vzdálený přístup ne). Skupiny později.

Vrstvy: L6 `Contact`, `SafetyCodeChanged` · L5 pozvánky, rozeslání seznamů · L4 pravidla důvěry.

### R8 – Místní síť: hledání a párování (hlavně chat)

> **On-hold** (2026-12-12) – viz [apssh `deferred.md`](https://github.com/alchy/apssh/blob/main/docs/spec/deferred.md).

„Hledat v okolí“ (jen na pokyn, **2 minuty**) → L0 `discovery` (DNS-SD / mDNS, UDP multicast;
ohlášení jen dočasné id a jméno) → výběr → L2 párování přes **PAKE** (CPace / SPAKE2) → **stejný kód** na obou →
potvrzení → stejný účet = vlastní zařízení, jiný = přítel. **Místní režim bez služby:** párování
a chat i bez účtu a internetu, kontakt platí místně, po registraci se povýší (vlastní zařízení
v místním režimu – otevřená otázka O1). Spárovaní se pak najdou podle **měnícího se
identifikátoru**. Meze: izolace klientů (hotely), firewall (S24). Vzdálený přístup (`strict`)
místní režim nepoužívá.

Vrstvy: L6 `Nearby` · L4 místní identity, povýšení · L2 párovací výměna, měnící se id · L1 napřímo
v LAN · L0 `discovery`.

## A10. Matice vrstvy × řezy

| | R1 registrace | R2 zařízení | R3 ztráta | R4 spojení | R5 zprávy | R6 tajemství | R7 přátelé | R8 LAN |
|---|---|---|---|---|---|---|---|---|
| **L6 API** | `Registration` | `DevicePairing` | – (po MVP) | `Request`, `Connection` | `Message` | `Secret` | `Contact` | `Nearby` |
| **L5 service** | e-mail, QR, 5 min, 2FA | 2FA, doručení | rozeslání | `connect`, noha | schránka | vydání po 2FA | pozvánky | – |
| **L4 identity** | uživatelský klíč | podpis seznamu, třída | nahrazení (rotace po MVP) | registrován? | komu | výběr, offline | pravidla důvěry | místní identity |
| **L3 session** | – | – | – | SSH, háček | živý kanál | – | – | – |
| **L2 secure** | obal relay | MLS, obalení | – | apssh obal | MLS | obalení | – | PAKE |
| **L1 transport** | ke službě | ke službě | ke službě | 443 / proxy | řídicí spojení | ke službě | ke službě | napřímo v LAN |
| **L0 platforma** | čip | čip | – | čip | – | čip | – | discovery |

---


## A11. Komponenty v ithaca-lib (dříve D1)

| Vrstva | Komponenta | Co dá | Pod ní |
|---|---|---|---|
| L7 | `ithaca::apssh_chat` (aplikace chat) | chat mezi zařízeními účtu: Poznámky a konverzace dvou zařízení, šifrovaná historie v profilu, doručení po zápisu, přítomnost, „píše…“; relace aplikace `chat` (`docs/protocols/apssh-chat.md`), C API 1.5.0, Python, příkazy `apssh chat` | L6 |
| L6 | `ithaca::apssh` (fasáda) | jednoduché API, profily, politika, vlákno služby, C API, Python | L1–L5 |
| L5 | `ithaca::apssh::service` | klientská role: registrace, přidání zařízení, spojení, rozeslání seznamu, schránka; kodeky zpráv (`docs/protocols/apssh-messages.md`) a sans-I/O kontroly (token, seznam) i pro relay přes Python vazby | L4, L2, L1 |
| L4 | `ithaca::apssh::identity` (sans-I/O) | zařízení, uživatelský klíč, podepsané seznamy (verze), kontakty a aliasy, tajemství, místní identity | L2, `crypto` |
| L3 | `ithaca::apssh::session` | SSH kanály, přihlášení klíčem zařízení + heslem účtu OS (háček), datagramy (apssh media) | `ssh` (libssh), `osauth`, L2, L1 |
| L2 | `ithaca::apssh::secure` (sans-I/O) | obal relay, apssh obal, otisky (SHA-256, 64 hex), obálky, obalení, klíče médií | `crypto` |
| L1 | `ithaca::apssh::transport` | žebříček cest, WebSocket přes TLS 443 (platný certifikát), řídicí spojení a datové nohy, rámce, keepalive, obnova | `net`, `crypto` (TLS), systémová proxy |
| L0 | `net`, `crypto`, `discovery`, `ssh`, `config`, `log`, `osauth` | platforma a cizí knihovny za adaptéry; `config` (rozsah uživatele), `log` (`ithaca::log`), `osauth` (ověření hesla účtu OS: Windows `LogonUser`, macOS PAM / Open Directory; info o účtu a verzi OS) | OS, HW, 3rd-party |

**Stav stavby a jména v kódu.** Postavené jsou `crypto` a `net` (L0), transport L1 (WebSocket
přes TLS, bez proxy), jádro L2, jádro L4 a řídicí spojení L5 (obě role) – jádro L2–L5 bez I/O,
ověřené proti zlatým vektorům – spojení nad sítí (`apssh_connection`), **první podoba fasády L6**
(`apssh_profile`, `apssh_device`: profil na disku, registrace, přidání zařízení, seznam,
přejmenování a odvolání, relace jako proud bajtů) a nad tím vším ploché C API se sdílenou
knihovnou a balíčkem Pythonu. Fasáda zatím nemá bezpečnostní profily, žádosti s politikou,
kontakty, zprávy ani službu na pozadí (A8); třídy z tabulky A8.3 jsou cíl, dnešní rozhraní je
`device::Device` / `apssh.Device`. Jmenný prostor odpovídá tabulce (`ithaca::apssh::secure`,
`ithaca::apssh::identity`); komponenty a cíle CMake mají kvůli lintu vrstev plochá jména:

| Komponenta (lint, cíl `ithaca::…`) | Jmenný prostor | Co obsahuje | Stránka |
|---|---|---|---|
| `apssh_codec` | `ithaca::apssh::codec` | přísné deterministické CBOR, hex, UTF-8 (společné pro L2, L4, L5) | [api/apssh_codec.md](../api/apssh_codec.md) |
| `apssh_events` | `ithaca::apssh::events` | katalog a kodér událostí logu, zápis do `ithaca::log` | [api/apssh_events.md](../api/apssh_events.md) |
| `apssh_secure` | `ithaca::apssh::secure` | L2: obal relay, apssh obal, rámce, otisky, obalení tajemství | [api/apssh_secure.md](../api/apssh_secure.md) |
| `apssh_identity` | `ithaca::apssh::identity` | L4: seznam zařízení, pravidla přijetí, nová verze seznamu | [api/apssh_identity.md](../api/apssh_identity.md) |
| `apssh_control` | `ithaca::apssh::control` | L5: typované řídicí zprávy s přísným kodekem, automat zařízení `ControlClient`, automat relay `ControlServer` (příkazy a výsledky), relace mezi zařízeními `DeviceSession` | [api/apssh_control.md](../api/apssh_control.md) |
| `net` | `ithaca::net` | L0: sokety TCP (Winsock, BSD sokety), čekání s budíkem | [api/net.md](../api/net.md) |
| `apssh_transport` | `ithaca::apssh::transport` | L1: port `Link`, klient WebSocketu přes TLS, trubka v paměti, HTTP GET, vlákno spojení `LinkRunner`, adresa relay | [api/apssh_transport.md](../api/apssh_transport.md) |
| `apssh_connection` | `ithaca::apssh::connection` | L1 + L5 dohromady: `fetchCompat`, řídicí spojení `ControlConnection` (vlákno, fronta událostí, obnova po výpadku), relace nad datovou nohou `SessionConnection` | [api/apssh_connection.md](../api/apssh_connection.md) |
| `osauth` | `ithaca::osauth` | L0: port `PasswordVerifier` – ověření hesla účtu procesu (Windows `LogonUserW`, Linux a macOS PAM), testovací ověřovač | [api/osauth.md](../api/osauth.md) |
| `apssh_ssh` | `ithaca::apssh::ssh` | L3 (jen s `ITHACA_LIB_WITH_APSSH_SSH`): server a klient SSH nad proudem bajtů (libssh), klíč hostitele z úvodní výměny, povolení a počítání pokusů, `exec` | [api/apssh_ssh.md](../api/apssh_ssh.md) |
| `apssh_access` | `ithaca::apssh::access` | L6 (jen s `ITHACA_LIB_WITH_APSSH_SSH`): služba cíle `AccessService` (klíč hostitele a pokusy v profilu) a spojení volajícího `RemoteConnection` / `exec` nad fasádou | [api/apssh_access.md](../api/apssh_access.md) |
| `apssh_chat` | `ithaca::apssh::chat` | L7: rámce relace `chat`, šifrované úložiště historie, automat relace `ChatPeer` a služba `ChatService` nad fasádou | [api/apssh_chat.md](../api/apssh_chat.md) |
| `apssh_profile` | `ithaca::apssh::profile` | L6: profil zařízení na disku – identita, nastavení, účet, připnutý klíč služby, zámek | [api/apssh_profile.md](../api/apssh_profile.md) |
| `apssh_device` | `ithaca::apssh::device` | L6: fasáda `Device` (profil + řídicí spojení + relace, události frontou) a relace `Session`; nad ní program `apssh` | [api/apssh_device.md](../api/apssh_device.md) |
| `apssh_c` | – (C, `apssh_*`) | ploché C API `apssh_c.h` a sdílená knihovna `apssh` (cíl `ithaca::apssh_shared`) | [api/apssh_c.md](../api/apssh_c.md) |
| `apssh-python` | balíček `apssh` | Python nad C API (cffi): `apssh.Device` (fasáda), `apssh.core`, `apssh.server` | [api/apssh_python.md](../api/apssh_python.md) |

L2 na L4 nezávisí: co apssh obal potřebuje od seznamu zařízení, říká port `secure::DeviceListPort`,
který implementuje `identity::DeviceListKeeper`. Z L2 zatím chybí obálky zpráv a klíče médií, z L4
kontakty, tajemství a místní identity (ukládání účtu a seznamu dělá profil L6), z L5 schránka
zpráv.
Relaci mezi zařízeními nad datovou nohou (token nohy, apssh obal, šifrovaný proud, zavírací rámec)
dává `control::DeviceSession`, v C API `apssh_session_*` a v Pythonu `apssh.core.DeviceSession`;
nad skutečnou nohou ji vede `connection::SessionConnection` (`apssh_session_connection_*`,
`apssh.core.SessionConnection`). Z L1 chybí cesta přes proxy (M1b) a přímá cesta (M1c). Z L3 je
postavený první krok M1a – `exec` s heslem účtu OS a povolením (A5, „Stav stavby“); shell, přenos
souborů a datagramy chybí.

Aplikační komponenty (`ithaca-lib`, ale **mimo** `ithaca::apssh`): `bridge`, `screen`, `video`,
`input`, `clipboard`, `audio` (most, B3); `term`, `process`, `desktop`, `fsmount`, `clouddrive`,
`gui` (přepis, shell, lišta a služba, disky, okno; dialogy Nastavení · Služba, Registrace, Přidat zařízení, info blok; B4–B6).

`ithaca-lib` je overlay nad HW a OS; změny a nové funkce knihovny jsou povolené. Pravidla codebase
jsou v kap. A1; obecná pravidla knihovny platí (port + adaptér, vrstvy jen dolů, dokumentace
a formáty s verzí, GUI nikdy nečeká, agent = jeden úkol, do `main` jen koordinátor).
