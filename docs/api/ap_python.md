# Balíček Pythonu `ithaca.ap` – vývojářská příručka a reference (`ap-python`)

Složka `python/ithaca/ap/`. Balíček `ithaca.ap` zpřístupňuje celé kompilované jádro protokolu **ap**
ze sdílené knihovny `ap` ([`ap_c`](ap_c.md)) v čistém Pythonu:

- **`ithaca.ap`** (`ap.Device`, `ap.Session`, `ap.HardwareKeys`, `ap.p256_der_to_raw64`,
  `ap.last_error_info`) – **vysokoúrovňová fasáda pro aplikace**. Spravuje profil na disku,
  šifrované řídicí spojení s bránou (relay), registraci, párování zařízení, pozvánky kontaktů
  i koncově šifrované relace (včetně přímé cesty P2P).
- **`ithaca.ap.server`** – **bezstavové jádro protokolu pro stavbu vlastního relay serveru**
  (`ControlServer`, `create_relay_core`, `result`). Veškerou kryptografii, ověřování podpisů,
  stavový automat spojení a auditní log řeší C++ knihovna; Python server obsluhuje pouze sítě a své
  úložiště (např. PostgreSQL / Redis / SQLite).
- **`ithaca.ap.core`** – nízkoúrovňové automaty bez sítě a hodin (`ControlClient`, `DeviceSession`),
  síťové třídy bez profilu na disku (`compat`, `Connection`, `SessionConnection`), otisky klíčů a
  kodér katalogu událostí.

V Pythonu není duplikovaná žádná protokolová ani kryptografická logika – každé volání jde přes
`cffi` (režim ABI) přímo do přeložené knihovny `libap.so` / `libap.dylib` / `ap.dll`.

---

## 1. Instalace a nalezení sdílené knihovny

Potřebujete **Python 3.9+**, balíček **`cffi`** a přeloženou sdílenou knihovnu `ap`
(CMake volba `-DITHACA_LIB_WITH_AP=ON`):

```sh
python3 -m pip install -r python/ithaca/ap/requirements.txt
cmake -S . -B build -DITHACA_LIB_WITH_AP=ON
cmake --build build --target ithaca_ap_shared
```

Balíček hledá sdílenou knihovnu (`libap.dylib` na macOS, `libap.so` na Linuxu, `ap.dll` na Windows)
v tomto pořadí:

1. **Explicitní volba v kódu:** `ap.use_library("/cesta/k/libap.so")` zavolaná **před** prvním
   použitím tříd balíčku (samotný `from ithaca import ap` knihovnu ještě nenačítá).
2. **Proměnná prostředí `AP_LIBRARY`** (a volitelně `AP_HEADER` s cestou k `ap_c.h`).
3. **Složka balíčku** `python/ithaca/ap/` (pro přibalený wheel).
4. **Složka sestavení** `build*/ap/` v kořeni `ithaca-lib`.

Ověření z příkazové řádky:

```sh
PYTHONPATH=python python3 -c "from ithaca import ap; import ithaca.ap.core as c; print(c.API_VERSION)"
```

---

## 2. Rychlý start za 5 minut (`with ap.Device(...)`)

Pro 95 % klientských i serverových aplikací potřebujete jedinou třídu: **`ap.Device`**.
Objekt `ap.Device` i `ap.Session` podporují `with` blok (`__enter__` / `__exit__`), který po
skončení automaticky řádně uzavře spojení a odemkne profil na disku.

```python
from ithaca import ap

# 1. Otevře (nebo vytvoří) profil zařízení na disku a zamkne jej pro tento proces.
with ap.Device(profile="/tmp/moje-zarizeni") as dev:
    # 2. Nastaví jméno zařízení a adresu relay brány (před connect()).
    dev.set_setting("name", "Pracovni-notebook")
    dev.set_setting("relay", "relay.example.org")

    # 3. Ověří kompatibilitu brány, připne její veřejný klíč a naváže řídicí spojení.
    # Chyby (vše ap.ApError, pole err.name; tabulka v kap. 9): connect() - InvalidArgumentError
    # (chybí relay), NotFoundError (DNS), VerificationFailedError (jiný klíč brány), Io, Unsupported;
    # wait_connected() - Timeout (err.name == "Timeout") nebo Io.
    dev.connect()
    dev.wait_connected(timeout_ms=20_000)

    stav = dev.status()
    print("ID zařízení:", stav.device_id.hex())
    print("Stav brány:", dev.gateway_state)       # "connected_primary"
    print("Registrace:", stav.registration)       # "unregistered" nebo "registered"
```

Co vrací `dev.status()` a jaké datové typy čekat:

- Každý strukturovaný výsledek i událost je `Record` (podtřída `dict`), takže k polím můžete
  přistupovat jak přes klíč (`stav["device_id"]`), tak přes tečku (`stav.device_id`).
- Všechna binární pole (`device_id`, `pairing_id`, `session_id`, `service_key`, `safety_code`,
  `pairing_code`, `handle`, `box`, …) balíček **automaticky převádí na `bytes`** (a při odesílání
  zase z `bytes` na hex).
- Kódy určené k porovnání člověkem mají vedle bajtů vždy i čitelnou skupinovou podobu
  `<jméno>_display` (např. `safety_code_display`, `pairing_code_display`).

---

## 3. Zero-TOFU připnutí klíče brány, `GatewayState` a Active-Passive failover

Ve produkčním nasazení nechcete spoléhat na důvěru při prvním použití (TOFU), ale chcete mít veřejný
X25519 klíč brány (32 B) připnutý předem, případně mít záložní (sekundární) bránu pro automatické
přepnutí při výpadku.

```python
from ithaca import ap

PRIMARY_KEY = bytes.fromhex("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef")
SECONDARY_KEY = bytes.fromhex("fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210")

with ap.Device(
    profile="/var/lib/moje-app/profil",
    primary_service_key_pin=PRIMARY_KEY,
    require_service_key_pin=True,   # zakáže jakýkoliv TOFU fallback bez pinu
    secondary_relay={
        "relay": "backup-relay.example.org:443",
        "service_key": SECONDARY_KEY,
    },
    invisible=True,                 # potlačí automatické route_share měření už před connect()
) as dev:
    dev.set_setting("relay", "primary-relay.example.org:443")
    try:
        dev.connect()
        dev.wait_connected(20_000)
        print("Připojeno přes:", dev.gateway_state)  # "connected_primary" nebo "connected_secondary"
    except ap.VerificationFailedError:
        # Neshoda připnutého klíče služby (možný MITM útok na bránu)!
        assert dev.gateway_state == "pin_mismatch_mitm"
        print("POZOR: Brána vrátila neočekávaný service_key!", ap.last_error_info())
```

### 6 stavů `dev.gateway_state`

| Hodnota `gateway_state` | Význam |
|---|---|
| `"unconfigured"` | Spojení nebylo spuštěno a v nastavení zatím není vyplněna adresa `relay`. |
| `"connecting"` | Probíhá úvodní dotaz `compat` nebo navazování prvního řídicího spojení. |
| `"connected_primary"` | Řídicí spojení i `hello` jsou aktivní na primární bráně. |
| `"connected_secondary"` | Primární brána je nedostupná; zařízení běží přes ověřenou sekundární bránu (včetně cold-start failoveru při nedostupném primárním `compat`). |
| `"offline_retrying"` | Spojení vypadlo ze síťových důvodů; vlákno na pozadí zkouší obnovu s exponenciálním odstupem (1, 2, 4 … 30 s). |
| `"pin_mismatch_mitm"` | **Trvalý (sticky) bezpečnostní stav:** klíč služby v `compat` nebo v Noise NK handshaku nesouhlasil s připnutým klíčem. Automatické opakování spojení se **okamžitě zastaví**, dokud aplikace explicitně nezasáhne (`set_primary_pin`, `set_secondary_relay`, `forget_service_key` nebo `disconnect`). |

Pravidla pro sekundární relay a invisible režim za běhu:

- Primární a sekundární relay **nesmějí** mít stejný kanonický endpoint (`host:port`, bez ohledu na
  velikost písmen) ani stejný `service_key` – jinak `InvalidArgumentError`.
- Sekundární relay lze změnit nebo zrušit (když spojení neběží) voláním
  `dev.set_secondary_relay("backup.example.org", SECONDARY_KEY)` nebo
  `dev.set_secondary_relay(None)`.
- Režim `dev.invisible` / `dev.set_invisible(True)` lze přepnout i před `connect()`; při zapnutí
  zařízení automaticky nerozesílá topologická měření `route_share`.

---

## 4. Registrace účtu a spárování dalšího zařízení

### 4.1 Registrace prvního zařízení (R1)

```python
dev.register_account("jana@example.org")

while dev.status().registration != "registered":
    for event in dev.wait_events(timeout_ms=1000):
        if event.event == "registration_started":
            print("Ověřte e-mail. Kontrolní kód stránky:", event.registration_code)
        elif event.event == "registration_email_confirmed":
            kod = input("Zadejte 6místný TOTP kód z autentikátoru: ").strip()
            dev.complete_registration(kod)
        elif event.event == "operation_failed":
            print(f"Chyba operace {event.operation}: {event.error}")
        elif event.event == "registration_completed":
            print("Účet založen:", event.user_id)
            print("Kód bezpečnosti účtu:\n" + event.safety_code_display)
```

Po registraci (nebo přidání zařízení) vrací `dev.self_user_key()` veřejný klíč účtu (65 B, P-256
nekomprimovaný) – z něj aplikace sestaví bezpečnostní kód kontaktu; `core.fingerprint("user", klic)`
je `dev.status().safety_code`. Dokud účet není, vyhodí `ap.NotFoundError`. `dev.profile_created()`
řekne, zda profil založilo toto otevření (první spuštění).

### 4.2 Přidání druhého zařízení a porovnání párovacího kódu (R2)

**Od `AP_API_VERSION` 10800 jde zařízení přidat jen s řídicími zprávami verze 4:** obě zařízení
otevřete s `protocol_versions=[1, 2, 3, 4]` a relay musí verzi 4 umět (viz [4.2c](#42c-verze-4-přidání-zařízení-vázané-na-účet)).
Bez ní `request_device_add` vyhodí `ap.UnsupportedError` (podtřída `ap.ApError`, `err.name == "Unsupported"`,
`err.code == 5`): verze 4 chybí buď v `protocol_versions` tohoto zařízení, nebo ji relay nevyjednal. Žádost se
neodešle; řešení je otevřít zařízení s verzí 4, případně počkat na novější relay.

Na **novém zařízení**:

```python
novy.request_device_add("jana@example.org")

for event in novy.wait_events(timeout_ms=5000):
    if event.event == "device_add_started":
        novy.confirm_device_add(input("6místný TOTP kód účtu: ").strip())
    elif event.event == "pairing_code_ready":
        print("Porovnejte párovací kód se stávajícím počítačem:\n" + event.pairing_code_display)
        if input("Souhlasí kód na obou obrazovkách? [a/n]: ").lower() == "a":
            novy.confirm_pairing_code()   # bez tohoto potvrzení zařízení seznam ani klíč nepřijme!
        else:
            novy.discard_device_add()
```

Na **schvalujícím počítači** (který už v účtu je):

```python
for req in pocitac.pending_requests():
    print(f"Žádost o přidání: {req.device_name} ({req.device_class}) z {req.client_address}")
    print("Párovací kód:\n" + req.pairing_code_display)
    pocitac.approve_device_add(req.pairing_id)   # nebo pocitac.reject_device_add(req.pairing_id)
```

Tato krátká ukázka odpovídá žádosti bez závazku (verze 1). Ve verzi 4, která je od 10800 pro
přidání zařízení nutná, nese žádost závazek: schvalující počítač smí `approve_device_add` volat až
po ověřeném QR této žádosti nebo po potvrzeném krátkém kódu (`verify_pairing_qr` /
`confirm_pairing_sas`), jinak vyhodí `ap.InvalidArgumentError`. Celý postup ukazuje
[4.2a](#42a-verze-2-qr-a-krátký-kód-protocol_versions1-2) (kroky platí i ve verzi 4).

### 4.2a Verze 2: QR a krátký kód (`protocol_versions=[1, 2]`)

Kroky QR a krátkého kódu platí i ve verzi 4 (od 10800 nutné pro přidání zařízení – příklady proto
otevírají `ap.Device` s `protocol_versions=[1, 2, 3, 4]`).
S `ap.Device(..., protocol_versions=[1, 2])` na obou zařízeních (a relay s verzí 2) nové zařízení
ukáže **QR** (`event.pairing_qr` v `pairing_code_ready`), schvalující počítač ho naskenuje
(`verify_pairing_qr`), otevře žádost (`claim_device_add`) a obě strany dostanou krátký kód
`pairing_sas_ready` (6 číslic, záloha bez kamery). Celý příklad, chyby a rozbor hrozeb:
[`../ap/pairing.md`](../ap/pairing.md), kap. 5.1.

Schvalující počítač si `pairing_id` z `device_add_requested` drží a QR ověřuje až při skenu
(QR se ukáže později). Schválit smí **jen** po ověřeném QR této žádosti nebo po potvrzení SAS.
Úplný příklad A (sken, tlačítko bez kamery, všechny události): [`../ap/pairing.md`](../ap/pairing.md), kap. 5.1.

```python
import threading

pocitac = ap.Device("/cesta/k/profilu", protocol_versions=[1, 2, 3, 4], require_pairing_commitment=True)
# v aplikaci: with ap.Device(...) as pocitac: (uvolni profil i pri vyjimce)
pocitac.set_setting("relay", "relay.example.org")
pocitac.connect()                                       # chyby: kap. 9; bez spojení žádná žádost nedojde
pocitac.wait_connected(timeout_ms=20_000)
cekajici, qr_ok = set(), set()
zamek = threading.Lock()                                # stav mění smyčka událostí i kamera (jiné vlákno)

def zkus(co, volani, *args):                            # každou chybu ukázat, nic nezahodit
    try:
        volani(*args)
        return True
    except ap.ApError as err:                           # InvalidArgumentError, Io, ... (kap. 9)
        print(co, "selhalo:", err.name, err.message)
        return False

def na_sken(text):                                      # volá kamera
    with zamek:
        for pid in list(cekajici):
            try:
                pocitac.verify_pairing_qr(pid, text.strip())
            except ap.InvalidArgumentError:
                continue                                # QR jiné žádosti (nebo žádost skončila)
            except ap.VerificationFailedError:
                cekajici.discard(pid); zkus("reject", pocitac.reject_device_add, pid); return   # podvrh
            except ap.ApError as err:                   # Format / Unsupported / Io: skenovat znovu
                print("QR nejde ověřit:", err.name); return
            cekajici.discard(pid); qr_ok.add(pid)
            zkus("claim", pocitac.claim_device_add, pid)
            return

while True:
    for event in pocitac.wait_events(timeout_ms=1000):
        if event.event == "device_add_requested" and event.commitment:
            with zamek:
                cekajici.add(event.pairing_id)          # bez kamery: tlačítko -> zkus("claim", pocitac.claim_device_add, pid)
        elif event.event == "pairing_sas_ready" and event.approver:
            pid = event.pairing_id
            with zamek:                                 # zámek jen nad stavem, ne nad input()
                overeno = pid in qr_ok
                qr_ok.discard(pid)
            if overeno:
                zkus("approve", pocitac.approve_device_add, pid)
            elif input(f"Kód {event.pairing_sas[:3]} {event.pairing_sas[3:]} souhlasí? [a/n] ") == "a":
                if zkus("confirm", pocitac.confirm_pairing_sas, pid):   # bez toho knihovna schválení odmítne
                    zkus("approve", pocitac.approve_device_add, pid)
            else:
                zkus("reject", pocitac.reject_device_add, pid)
        elif event.event in ("pairing_commit_mismatch", "device_add_claimed_elsewhere", "device_add_resolved"):
            with zamek:
                cekajici.discard(event.pairing_id); qr_ok.discard(event.pairing_id)
        elif event.event == "operation_failed":
            print("relay odmítl", event.operation, event.error)
# nové zařízení: po "pairing_sas_ready" (approver False) a porovnání kódu novy.confirm_pairing_code()
```

Chyby metod párování (výjimky podle [kap. 9](#9-tabulka-chyb-a-strukturovaná-diagnostika-last_error_info)):
`claim_device_add` – `InvalidArgumentError` (neznámé `pairing_id`, žádost bez závazku, už otevřená
nebo zamítnutá), `ApError` s `err.name == "Unsupported"` (bez verze 2) nebo `"Io"` (bez spojení);
`confirm_pairing_sas` a `approve_device_add` – `InvalidArgumentError` (stav, viz
[`../ap/pairing.md`](../ap/pairing.md) kap. 5.1); `verify_pairing_qr` – `InvalidArgumentError` (QR jiné
žádosti), `FormatError`, `VerificationFailedError` (podvrh). Odmítnutí od relay přijde až událostí
`operation_failed` (`event.operation`, `event.error`). Otevřenou mějte nejvýš jednu žádost – událost
nenese `pairing_id`; po chybě `device_add_challenge` jde `claim_device_add` zopakovat (kromě
`already_resolved` a `expired`).

Funkce bez sítě v `ithaca.ap.core`: `pairing_commit`, `verify_pairing_commit`, `pairing_sas`,
`pairing_qr_text`, `parse_pairing_qr`, `verify_pairing_qr`, `connect_failure_name`.

### 4.2b Verze 2: offline schránka, push a `PeerOfflineError`

```python
try:
    session = dev.connect_to(peer_device_id, "notes")
except ap.PeerOfflineError:                       # cíl nemá spojení; err.failure == "peer_offline"
    box = dev.seal_to_device(peer_device_id, obsah, aad)   # obsah i aad (bytes) určuje aplikace
    dev.mailbox_put(peer_device_id, box, expires_in=3600)   # -> "mailbox_stored"
dev.register_push("fcm", token)   # jen po "connected" s registered == True; -> "push_registered"; token nelogovat
# obsah: uvnitř podpis odesílatele (signing_key), cíl ho ověří - viz ../ap/mailbox.md kap. 1 a 3a
# cíl: obsah = dev.open_from_device(item.box, aad)
# "mailbox_available" -> dev.mailbox_fetch(64) -> "mailbox_fetched": event["items"], event.more
# -> dev.mailbox_ack([item.item_id for item in event["items"]]) -> "mailbox_acked"
```

Pozor: pole `items` čtěte `event["items"]` – `event.items` je metoda slovníku. Podrobně:
[`../ap/mailbox.md`](../ap/mailbox.md).

### 4.2c Verze 4: přidání zařízení vázané na účet

Od `AP_API_VERSION` 10800 nové zařízení podepíše svůj dohodový klíč až **pro účet** (ap-ka/2), do
kterého se přidává, takže záznam zařízení nejde přenést do seznamu cizího účtu. Zapnutí:
`ap.Device(..., protocol_versions=[1, 2, 3, 4])` na obou zařízeních a relay s verzí 4. Aplikace volá
stejné metody jako ve verzi 2; rozdíly:

- `request_device_add(email)` bez vyjednané verze 4 vyhodí `ap.UnsupportedError` (podtřída `ap.ApError`,
  `err.name == "Unsupported"`) – ať verze 4 chybí ve vlastním `protocol_versions`, nebo ji nenabízí relay.
- `approve_device_add(pairing_id)` na schvalujícím počítači nejdřív pošle novému zařízení účet;
  **schválení odešle knihovna sama**, až dorazí podpis nového zařízení a platí pro tento účet.
  Výsledek je jako dřív událost `device_add_resolved`. Druhé volání před příchodem podpisu vyhodí
  `ap.InvalidArgumentError` – nevolat znovu, čekat na událost. Při `operation_failed` s
  `operation == "device_add_account"` jde `approve_device_add` zavolat znovu. Neplatný podpis nového
  zařízení = knihovna žádost sama zamítne.
- Nové zařízení nic nového nevolá; když účet od schvalujícího počítače neprojde kontrolou, nebo
  výsledek patří jinému účtu, skončí přidání událostí `device_add_ended` s `reason == "discarded"`
  (podrobný důvod `account_invalid` · `account_mismatch` · `signed_failed` je v logu).
- `core.DeviceKeys.describe()` už nevrací `key_agreement_signature`; podpis pro účet dává
  `describe_for_account(realm, user_id)`. `primitives.verify_key_agreement_signature` (bez účtu) vyvolá
  vždy `VerificationFailedError` – použijte `verify_key_agreement_signature_for_account`.
- `set_contact_peers` potřebuje u kontaktu `realm` a `user_id` ([5.2](#52-relace-mezi-různými-účty-kontakty-pozvánky-a-skupiny)).

Průběh a pravidla: [`../ap/pairing.md`](../ap/pairing.md), kap. 3a.

### 4.3 Seznam zařízení, přejmenování a okamžité odvolání (`revoke`)

- `dev.devices()` vrátí seznam zařízení z podepsaného seznamu účtu (kryptograficky ověřeno; záznam má pole jako `DeviceRecord` v [ap_device](ap_device.md), mj. `device_id`, `name`, `this_device`, `online`)
  doplněný o stav `online` z brány (informativní, nedůvěryhodný údaj).
- `dev.rename(peer_device_id, "Novy-nazev")` vydá novou verzi seznamu s novým jménem.
- `dev.revoke(peer_device_id)` vydá novou verzi seznamu bez daného zařízení a **okamžitě uzavře
  všechny aktivní relace `Session` (včetně přímých P2P UDP/KCP spojení)** s odvolaným zařízením.
- Obě volání jen odešlou změnu; výjimka znamená chybu hned (`ap.InvalidArgumentError`: předchozí
  změna čeká na verdikt, bez uživatelského klíče, `revoke` sebe – přejmenovat sebe `rename` smí –,
  neplatné nebo obsazené jméno; `ap.NotFoundError`: neznámé zařízení). Výsledek přijde událostí: potvrzení = `devices_changed` a `dev.devices()` změnu obsahuje;
  odmítnutí = `operation_failed` s `operation == "hello"` a `error == "stale_list"` (zopakovat hned)
  nebo jiným kódem relay; `error == "unavailable"` = bez verdiktu (rozhodne další `devices_changed`,
  při konci spojení přijde před `connection_changed`; opakovat hned, když `dev.status().connected` (vypršela
  mez 30 s), jinak po dalším `connected`; před tím se podívej do `dev.devices()`: zařízení tam už není,
  resp. nese nové jméno = změna prošla, nic neopakovat; pozdě došlý seznam relay dá `stale_list`). Podrobně
  [ap_device](ap_device.md#přejmenování-a-odvolání).

---

## 5. Koncově šifrované relace (`Session`) – vlastní zařízení i kontakty

Každá relace je obousměrný koncově šifrovaný proud bajtů (Noise NN + oboustranný podpis P-256
svázaný s oběma `device_id` i jménem `application` v prologu). Relay brána nikdy nevidí otevřená
data. Jméno `application` volí vaše aplikace (`[a-z][a-z0-9]{0,31}`, např. `"notes"`, `"chat"`,
`"shell"`, `"remoteadmin"`).

### 5.1 Relace mezi vlastními zařízeními

**Volající strana:**

```python
# Najdeme cílové zařízení v našem účtu:
peers = [d for d in dev.devices() if not d.this_device and d.online]
target_id = peers[0].device_id

with dev.connect_to(target_id, "notes", timeout_ms=15_000) as session:
    session.wait_open(timeout_ms=15_000)   # počká na dokončení E2E handshaku a ověření podpisu
    session.send(b"Ahoj z Pythonu!")

    while True:
        chunk, info = session.receive(timeout_ms=5_000)
        if chunk:
            print("Přijato:", chunk)
        if info.closed:
            print("Relace uzavřena, clean =", info.clean, "reason =", info.reason)
            break
```

**Přijímající strana:**

> **Pozor na roli `client`:** Zařízení má ve výchozím nastavení roli `"both"` (přijímá příchozí
> relace). Pokud nastavíte `dev.set_setting("role", "client")`, musíte při otevírání `ap.Device`
> výslovně vyjmenovat povolené příchozí aplikace v `client_role_applications=["notes"]`, jinak
> zařízení příchozí relaci z bezpečnostních důvodů samo odmítne.

```python
for event in dev.wait_events(timeout_ms=5_000):
    if event.event == "incoming_session" and event.application == "notes":
        with dev.accept_incoming(event.session_id) as session:
            session.wait_open(timeout_ms=15_000)
            data, info = session.receive(timeout_ms=5_000)
            session.send(b"Potvrzuji prijeti: " + data)
```

Pro `asyncio` aplikace mají `Device` i `Session` neblokující varianty `await dev.wait_events_async()`,
`await dev.connect_to_async(...)`, `await session.wait_open_async()`, `await session.send_async(...)`
a `await session.receive_async()`.

### 5.1a Probuzení relace z jiného vlákna (`wake`)

Vlákno relace čeká v `receive(-1)` a jiná vlákna mu přes frontu dávají data k odeslání.
`session.wake()` čekající `receive` hned vrátí s `info.woken == True` (data, která přišla zároveň,
vrátí také – nic se neztratí). Když zrovna nikdo nečeká, probuzení se zapamatuje pro příští
`receive` (i `receive(0)`); více `wake()` = jedno probuzení. Po `close()` nic nedělá; chyby
nevrací (jen `ValueError("object is closed")` po `free()` – ten po `free()` vyhodí každá metoda). `wake()` smí volat libovolné vlákno, i souběžně
s `receive`.

```python
import queue, threading

from ithaca import ap                        # ap.Session, ap.ApError

outgoing = queue.Queue()

def session_loop(session):                   # session = dev.connect_to(...) / dev.accept_incoming(...)
    session.wait_open(30000)                 # chyba = ap.ApError
    while True:
        data, info = session.receive(-1)     # data, konec, nebo wake(); data smi byt b""
        handle(data)
        if info.closed:
            break
        while True:                          # po kazdem navratu poslat, co ostatni zaradili
            try:
                item = outgoing.get_nowait()
            except queue.Empty:
                break
            session.send(item)               # ap.ApError (name "Io"), kdyz relace skoncila

def type_key(session, payload: bytes):       # libovolne jine vlakno
    outgoing.put(payload)
    session.wake()

worker = threading.Thread(target=session_loop, args=(session,))
worker.start()
# konec: session.close(); worker.join(); teprve pak session.free() (nebo konec bloku with)
```

Totéž v C++: `device::Session::wake()` a `Received::woken` ([ap_device](ap_device.md#probuzení-relace-wake)).
Nízkoúrovňová `ap.core.SessionConnection` má stejné `wake()`; probuzení přijde jako poslední
událost `{"event": "woken"}` z `wait()`.

### 5.2 Relace mezi různými účty (kontakty, pozvánky a skupiny)

Ve výchozím stavu zařízení cizí účty striktně odmítá. Pro meziúčtovou komunikaci (např. aplikace
`"chat"`):

1. Při otevření `ap.Device` povolte meziúčtové aplikace v `contact_applications=["chat"]` (a na
   serveru realmu musí být `"chat"` v `cross_account_applications`).
2. Vyměňte a ověřte klíče kontaktu (např. přes pozvánky `dev.invite_create(handle8, box)` →
   `dev.invite_fetch(handle8)` → `dev.invite_accept(handle8, reply_box)` → `dev.invite_done(handle8)`).
   Pole `event.handle` (8 B) i `event.box` (u pozvánky až 16 KiB; box výsledku pozvánky 1–256 B může chybět – čtěte `event.get("box")`) jsou v událostech přímo `bytes`.
3. Zaregistrujte ověřená zařízení kontaktu do fasády:

```python
dev.set_contact_peers([
    {
        "device_id": peer_device_id,               # 32 B
        "signing_key": peer_signing_pub,           # 65 B SEC1 P-256
        "key_agreement_key": peer_agreement_pub,   # 65 B SEC1 P-256 (volitelné)
        "key_agreement_signature": peer_ka_sig,    # 64 B: kontakt podepsal svůj dohodový klíč pro svůj účet (ap-ka/2;
                                                   # u něj DeviceKeys.describe_for_account(realm, user_id)); přichází
                                                   # s vizitkou kontaktu, ověřit jde
                                                   # primitives.verify_key_agreement_signature_for_account
        "realm": peer_realm,                       # str, od 10800: realm (aplikace) a user_id účtu kontaktu
        "user_id": peer_user_id,                   # str  ze záznamu kontaktu uloženého při přijetí pozvánky,
                                                   #      nikdy z pole zprávy; podpis musí platit pro tento účet;
                                                   #      bez nich seal_to_device vyhodí ap.NotFoundError
        "user_fp": peer_user_fingerprint,          # 32 B otisk uživatelského klíče kontaktu
    }
])

# Nyní funguje dev.connect_to(peer_device_id, "chat") stejně jako u vlastních zařízení!
```

`seal_to_device` kontaktu: bez `key_agreement_signature`, `realm` nebo `user_id` `ap.NotFoundError`,
s podpisem pro jiný účet nebo bez účtu (ap-ka/1) `ap.VerificationFailedError`.

4. Pro skupinovou komunikaci synchronizujte členské hrany na bráně pomocí
   `dev.group_edges_sync("tym-projekt-1", ["u_0123...", "u_89ab..."], remove=False)`
   (po vyřízení přijde událost `group_edges_sync` / `group_edges_synced`). Při rozpuštění skupiny
   zavolejte `dev.group_edges_sync("tym-projekt-1", [], remove=True)`.
   Jednotlivý kontakt odeberete `dev.contact_remove(peer_user_id)`.

---

## 6. Vlastní hardwarové klíče přes `ap.HardwareKeys` (TPM, Secure Enclave, HSM, KMS)

Pokud chcete soukromé klíče zařízení P-256 držet v hardwarovém čipu nebo KMS místo souboru
v profilu, použijte čistý Python adaptér **`ap.HardwareKeys`**. Nemusíte psát žádné `cffi`
deklarace ani spravovat životnost paměti C ukazatelů – adaptér vše ošetří automaticky (včetně
ochrany proti uvolnění při neúspěšném otevření profilu).

> **Tip pro DER podpisy:** Většina Python knihoven (`cryptography`), PKCS#11 modulů a cloudových
> KMS vrací podpisy ECDSA ve formátu **ASN.1 DER**, zatímco protokol ap vyžaduje kanonický 64bajtový
> surový podpis `r || s` (Low-S). Použijte vestavěnou přísnou konverzi **`ap.p256_der_to_raw64(der)`**!

```python
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from ithaca import ap

# Ukázka (v praxi volání PKCS#11 / TPM / Secure Enclave / Cloud KMS):
signing_priv = ec.generate_private_key(ec.SECP256R1())
agreement_priv = ec.generate_private_key(ec.SECP256R1())

def pub65(priv) -> bytes:
    return priv.public_key().public_bytes(
        serialization.Encoding.X962,
        serialization.PublicFormat.UncompressedPoint,
    )

def hw_sign(message: bytes) -> bytes:
    der_sig = signing_priv.sign(message, ec.ECDSA(hashes.SHA256()))
    return ap.p256_der_to_raw64(der_sig)   # přísný DER -> 64 B kanonický Low-S (r || s)

def hw_agree(peer_public_key: bytes) -> bytes:
    peer_pub = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), peer_public_key)
    return agreement_priv.exchange(ec.ECDH(), peer_pub)   # 32 B ECDH X-souřadnice

deleted = False
def hw_delete() -> None:
    global deleted
    deleted = True

hw = ap.HardwareKeys(
    signing_public_key=pub65(signing_priv),     # 65 B bytes nebo callable() -> bytes
    agreement_public_key=pub65(agreement_priv), # 65 B bytes nebo callable() -> bytes
    sign=hw_sign,                               # callable(bytes) -> 64 B bytes
    agree=hw_agree,                             # callable(65 B bytes) -> 32 B bytes
    key_store_name="tpm2",
    delete_keys=hw_delete,                      # volitelné; None = AP_UNSUPPORTED
)

with ap.Device(profile="/tmp/profil-hw", hardware_keys=hw) as dev:
    assert dev.status().key_store == "tpm2"
    dev.delete_hardware_keys()                  # vyvolá hw_delete()
    assert deleted
```

Stejný objekt `ap.HardwareKeys` lze předat i do nízkoúrovňového
`ithaca.ap.core.DeviceKeys.from_callbacks(hw)` (kde je k dispozici `keys.delete_hardware()`).

---

### 6.1 Úložiště OS, soukromá složka a pin z DNS (`ithaca.ap.platform`, S19 body 17–20)

Na macOS a Windows nemusí aplikace psát vlastní `HardwareKeys`: knihovna umí klíče zařízení
v úložišti OS sama ([crypto_platform](crypto_platform.md)). Na Linuxu vrací `Unsupported`.

```python
from ithaca import ap
from ithaca.ap import platform

platform.ensure_private_directory(profile)                      # POSIX 0700 / Windows DACL
with ap.Device(profile, key_store="platform", verify_dns_pin=True) as dev:
    print(dev.status().key_store)    # "macos_secure_enclave" | "macos_keychain" | "windows_tpm" | "windows_cng" | "linux_keyring" | "linux_file"
    dev.set_setting("relay", "relay.example.org")
    dev.connect()                    # pin relay z TXT _ap.relay.example.org; bez záznamu žádné TOFU
    print(dev.status().pin_source)   # "dns_txt" | "dns_txt_dnssec" | "stored"

db_key = platform.load_or_create_secret("moje.aplikace", "db-key", profile)   # 32 B v klíčence / DPAPI
```

| Funkce / třída | Co dělá |
|---|---|
| `ensure_private_directory(cesta)`, `is_private_directory(cesta)` | soukromá složka (S19 bod 19) |
| `secret_backend()`, `load_or_create_secret`, `store_secret`, `load_secret`, `delete_secret` | tajemství v úložišti OS (bod 18) |
| `PlatformDeviceKeys.open(service, metadata_dir, account=None, create=True, use_hardware=True)` → `store_kind`, `created`; `PlatformDeviceKeys.delete(...)` | klíče zařízení v úložišti OS (bod 17); objekt je `DeviceKeys` |
| `parse_dns_txt_pin(text)`, `is_public_dns_hostname(jméno)`, `parse_doh_pin_response(body, fqdn, source)`, `lookup_dns_pin(host, transport=None)` | pin relay z DNS TXT (bod 20) |
| `ap.Device(..., verify_dns_pin=True, key_store="platform")`; `status()` navíc `pin_source`, `primary_pin_mismatch`, `dns_pin` | volby fasády |

## 7. Stavba vlastního relay serveru nad `ithaca.ap.server`

Modul `ithaca.ap.server` poskytuje stavový automat **`ControlServer`** (bez I/O a bez hodin).
Server přijme WebSocket spojení, předává bajty metodě `receive(data, now_ms)`, zpracuje typované
příkazy z `take_commands()`, vrátí výsledky přes `complete(cmd.id, server.result(...), now_ms)` a
odešle `take_output()`.

```python
import ithaca.ap.core as core
import ithaca.ap.server as server

service_priv = core.generate_service_key()
relay_core = server.create_relay_core(service_priv, node="1")
# relay_core.service_public_key() -> 32 B veřejný klíč pro HTTPS endpoint GET /ap/v1/compat

conn = relay_core.create_connection(
    client_address="203.0.113.10",
    now_ms=1_700_000_000_000,
    max_devices=64,
    allow_phone_user_key=False,
    cross_account_applications=["chat"],
)

# Smyčka obsluhy příchozích rámců z WebSocketu:
def on_ws_frame(frame_bytes: bytes, now_ms: int) -> bytes:
    conn.receive(frame_bytes, now_ms)
    for cmd in conn.take_commands():
        if not cmd.awaits_result:
            continue
        if cmd.command == "lookup_device":
            # Můžeme vrátit i dynamickou politiku realmu (realm_policy):
            conn.complete(
                cmd.id,
                server.result(
                    "ok",
                    account=najdi_ucet(conn.state().device_id),
                    realm_policy={
                        "allow_phone_user_key": False,
                        "max_devices": 32,
                        "cross_account_applications": ["chat"],
                    },
                ),
                now_ms,
            )
        elif cmd.command == "session_ready":
            conn.complete(cmd.id, server.result("ok"), now_ms)
        # ... ostatní příkazy z server.COMMANDS ...
    for entry in conn.take_log():
        zapis_audit(core.relay_line(entry.timestamp_us, entry.level, entry.channel, entry.message))
    return conn.take_output()
```

### Přehled příkazů (`server.COMMANDS`) a stavů (`server.STATUSES`)

- **Příkazy (`COMMANDS`):** `lookup_device`, `store_device_list` (povoluje i `not_allowed` pro
  odmítnutí zápisu bez shození `hello`), `session_ready`, `start_registration`,
  `verify_registration_code`, `create_account`, `cancel_registration`, `start_device_add`,
  `verify_device_add_code`, `approve_device_add`, `reject_device_add`, `open_session`,
  `refresh_presence`, `close_transport`, `invite_create`, `invite_cancel`, `invite_fetch`,
  `invite_accept`, `invite_done`, `invite_reject`, `invite_status`, `contact_remove`,
  `group_edges_sync`; verze 2: `device_add_challenge`, `device_add_reveal`, `push_register`,
  `push_unregister`, `mailbox_put`, `mailbox_fetch`, `mailbox_ack`
  ([`../ap/pairing.md`](../ap/pairing.md), [`../ap/mailbox.md`](../ap/mailbox.md)); verze 4 (od
  10800): `device_add_account` (pole `realm`, `user_id`, `pairing_id`, `sealed`; relay pošle
  novému zařízení oznámení `device_add_account_delivered` s `pairing_id` a `sealed`) a
  `device_add_signed` (`realm`, `user_id`, `pairing_id`, `key_agreement_signature` – automat ho
  už ověřil; relay ho uloží k žádosti a pošle schvalujícímu zařízení `device_add_signature`).
  Výsledek obou: `ok`, `expired`, `not_allowed`, `peer_offline`, `unavailable`. Bez nich se
  zařízení nepřidá. `start_device_add` ve verzi 4 nenese `key_agreement_signature`; relay musí
  nabídnout `protocol_versions` s 4.
- **Stavy výsledku (`STATUSES`):** `ok`, `invalid`, `not_allowed`, `expired`, `bad_code`,
  `throttled`, `realm_unknown`, `realm_full`, `realm_locked`, `peer_offline`, `already_resolved`,
  `stale_list`, `email_failed`, `unavailable`, `invite_invalid`, `invite_expired`, `contact_limit`;
  verze 2: `mailbox_full`, `group_limit`, `group_member_limit`.
- **Pole výsledku (`RESULT_FIELDS`):** `retry_after`, `limit`, `user_id`, `email`, `id`,
  `registration_code`, `expires_at`, `account` (toleruje i volitelné `device_list_hash`),
  `realm_policy`, `pending`, `user_public_key`, `account_reset`, `session_token`, `leg_node`,
  `handle`, `box`, `expires_in`, `outcome`; verze 2: `item_id` (výsledek `mailbox_put`),
  `items` a `more` (výsledek `mailbox_fetch`; položka = `{item_id, from_device_id, box, stored_at, expires_at}`).
- **Bezpečnostní kontroly v `ControlServer`:** jádro samo blokuje podvržení cizích `device_id`
  v `hello` i `device_add_approve` (Cross-Account Device Hijack), hlídá `max_devices`, odmítá
  `connect` na sebe sama (`not_allowed`) a pustí meziúčtový `open_session` pouze pro aplikace
  uvedené v `cross_account_applications`.

---

## 8. Stručný přehled API (`ap.Device`, `ap.Session`, `ap.core`)

| Třída / funkce | Hlavní metody a vlastnosti |
|---|---|
| `ap.Device(profile=None, *, create=True, log=True, transport=None, reconnect=None, client_role_applications=None, contact_applications=None, default_realm=None, primary_service_key_pin=None, secondary_relay=None, require_service_key_pin=False, invisible=False, allow_phone_user_key=False, hardware_keys=None, callbacks=None, protocol_versions=None, require_pairing_commitment=False)` (`protocol_versions=[1, 2]` zapne verzi 2, `[1, 2, 3, 4]` verzi 4 – od 10800 nutnou pro přidání zařízení; `require_pairing_commitment=True` odmítne žádost o přidání bez závazku i na verzi 1) | Context manager (`with`), `gateway_state`, `invisible`, `status()`, `self_user_key()` (65 B klíč účtu; bez účtu `ap.NotFoundError`), `profile_created()` (`True` = profil založilo toto otevření) – [ap_device](ap_device.md#klíč-vlastního-účtu-a-první-spuštění), `signed_device_list()` (od 10400: bajty drženého podepsaného seznamu zařízení; bez účtu `ap.NotFoundError`; ve `status()` navíc `pairing_id` (`bytes`/`None`) a `settings["connection.user_disconnected"]`, v události `operation_failed` pole `request_ref` (`bytes`); od 10500 u `group_edges_sync` i `remove` (`bool`)) – [ap_device](ap_device.md#seznam-zařízení-účtu-id-vlastní-žádosti-id-odmítnutého-požadavku-volba-zůstat-odpojen-od-10400), `set_setting(k, v)`, `set_primary_pin(key)`, `set_secondary_relay(relay, key)`, `set_invisible(bool)`, `set_contact_peers(peers)`, `delete_hardware_keys()`, `connect()`, `wait_connected(timeout_ms=20000)`, `disconnect()`, `reconnect_now()`, `wait_events(timeout_ms=0)` (+ `_async`, výchozí `timeout_ms=1000`), `set_own_device_name(name)` (od 10500: jméno před registrací / přidáním, jen bez účtu; i za běžícího spojení; chyby `ap.InvalidArgumentError` a `ap.ApError` s `name == "Io"` jako `Device::setOwnDeviceName` v [ap_device](ap_device.md)), `register_account(email)`, `complete_registration(totp)`, `cancel_registration()`, `request_device_add(email)`, `confirm_device_add(totp)`, `confirm_pairing_code()`, `discard_device_add()`, `pending_requests()`, `approve_device_add(id)`, `reject_device_add(id)`, `devices()`, `rename(id, name)`, `revoke(id)`, `reset_account()`, `forget_service_key()`, `invite_create`, `invite_cancel`, `invite_fetch`, `invite_accept`, `invite_done(handle, box=None)` (verze 3, `protocol_versions=[1, 2, 3]`: `box` 1–256 B = box výsledku pro příjemce, v událostech `invite_result_received` / `invite_status_received` pole `box`; událost `contact_account_reset` s `user_id` – [invite-notices](../ap/invite-notices.md)), `invite_reject`, `invite_status`, `contact_remove`, `group_edges_sync(group_id, members, remove=False)`, verze 2 (`protocol_versions=[1, 2]`): `claim_device_add(id)`, `verify_pairing_qr(id, qr)`, `confirm_pairing_sas(id)`, `register_push(platform, token)`, `unregister_push()`, `mailbox_put(target_device_id, box, expires_in=604800)`, `mailbox_fetch(max_items=64)`, `mailbox_ack(item_ids)`, `seal_to_device(target_device_id, plaintext, aad)`, `open_from_device(sealed, aad)`; `connect_to(device_id, application, timeout_ms=30000, *, typed_failure=True)` (+ `_async`; výchozí `typed_failure=True`: cíl offline = `ap.PeerOfflineError`, každá chyba nese `err.failure`; `False` = dřívější chování), `accept_incoming`, `reject_incoming`, `pending_incoming()`, `sessions()`, `free()` |
| `ap.Session` | Context manager (`with`), `wait_open(ms)` (+ `_async`), `send(bytes)` (+ `_async`), `receive(ms)` → `(bytes, Record)` s `closed`, `clean`, `reason`, `failure`, `woken` (+ `_async`), `wake()`, `state()`, `close()`, `free()` |
| `ap.HardwareKeys` | `HardwareKeys(signing_public_key, agreement_public_key, sign, agree, key_store_name="python_hw", delete_keys=None)` |
| `ap.p256_der_to_raw64(der)` | Přísný převod ECDSA P-256 podpisu z ASN.1 DER na 64 B Low-S `r \|\| s` |
| `ap.last_error_info()` | Strukturovaná diagnostika poslední chyby vlákna: `Record(code, error_name, category, detail)` |
| `ithaca.ap.core` | `DeviceKeys` (`generate`, `from_serialized`, `from_callbacks`, `describe` – od 10800 bez `key_agreement_signature`, `describe_for_account(realm, user_id)` – s podpisem ap-ka/2 pro účet (od 10700), `delete_hardware`), `generate_service_key`, `service_public_key`, `fingerprint`, `fingerprint_text`, `pairing_code`, `pairing_commit`, `verify_pairing_commit`, `pairing_sas`, `pairing_qr_text`, `parse_pairing_qr`, `verify_pairing_qr`, `connect_failure_name`, `describe_device_list`, `same_device_name` (od 10600, [ap_identity](ap_identity.md#shoda-jmen-zařízení-samedevicename-od-ap_api_version-10600)), `encode_event`, `AppEventCatalog(catalog)` (`encode(event, fields)`, `free`, `with`; [ap_events](ap_events.md#vlastní-katalog-aplikace)), `relay_line`, `email_hint`, `event_catalog`, `ControlClient`, `DeviceSession`, `compat`, `Connection`, `SessionConnection` (`wait`, `wake`, `send`, `state`, `take_log`, `close`) |

---

## 9. Tabulka chyb a strukturovaná diagnostika (`last_error_info`)

Při chybě vyhodí C API výjimku **`ap.ApError`** (nebo specifickou podtřídu) s atributy `err.code`,
`err.name`, `err.message` a `err.detail`. Podrobnosti poslední chyby aktuálního vlákna vrátí také
`ap.last_error_info()`:

| Kód | `error_name` | `category` | Výjimka v Pythonu | Kdy typicky nastává |
|---|---|---|---|---|
| `1` | `InvalidArgument` | `usage` | `ap.InvalidArgumentError` | Špatný parametr, volání ve špatném stavu (např. změna `relay` za běhu spojení, chybějící pin při `require_service_key_pin=True`, shodná adresa primárního a sekundárního relay). |
| `2` | `NotFound` | `not_found` | `ap.NotFoundError` (cíl offline v `connect_to`: `ap.PeerOfflineError`, podtřída) | Neexistující profil při `create=False`, neznámé zařízení, cílové zařízení je offline, DNS jméno relay nenalezeno. Chyby `connect_to` nesou `err.failure` (`"peer_offline"`, `"timeout"`, …). |
| `3` | `Io` | `io` | `ap.ApError` | Řídicí spojení nebo datová noha právě není otevřená, selhání sítě / disku. |
| `4` | `Format` | `format` | `ap.FormatError` | Poškozený soubor profilu, neplatné CBOR nebo nekanonický DER podpis v `p256_der_to_raw64`. |
| `5` | `Unsupported` | `usage` | `ap.UnsupportedError` (od 10800; podtřída `ap.ApError`, test `err.name == "Unsupported"` platí dál) | Metoda verze 2 bez vyjednané verze 2 (`protocol_versions`); od 10800 `request_device_add` bez vyjednané verze 4; brána odmítla verzi klienta, nebo volání `delete_hardware_keys()` nad softwarovými klíči / bez `delete_keys` callbacku. |
| `6` | `Busy` | `transient` | `ap.ApError` | Složku profilu už drží otevřenou jiný proces (nebo druhá instance `ap.Device`), případně HTTP 429 z `compat`. |
| `8` | `Timeout` | `transient` | `ap.ApError` | Vypršela časová mez `wait_connected`, `connect_to` nebo `session.wait_open`. |
| `9` | `Device` | `hardware` | `ap.ApError` | Callback v `ap.HardwareKeys` vyhodil výjimku nebo vrátil chybu čipu. |
| `10` | `Internal` | `internal` | `ap.InternalError` | Vnitřní chyba kryptografického poskytovatele nebo paměti. |
| `11` | `VerificationFailed` | `security` | `ap.VerificationFailedError` | **Bezpečnostní selhání:** neshoda připnutého `service_key` brány (`pin_mismatch_mitm`), neplatný TLS certifikát nebo neplatný podpis protějšku. |

---

## 10. Na co si dát pozor (časté chyby)

1. ** Jeden profil = jeden otevřený `ap.Device` v jeden okamžik.** Složka profilu je chráněna
   souborovým zámkem `ap.lock`. Pokud zapomenete zavřít předchozí instanci a otevřete stejnou složku
   znovu, dostanete `ApError` (`name == "Busy"`). Používejte `with ap.Device(...) as dev:`.
2. **Nezapomeňte na `session.wait_open()` před `session.send()`.** `dev.connect_to(...)` i
   `dev.accept_incoming(...)` vracejí objekt `Session` ihned po přidělení datové nohy, zatímco
   koncový Noise NN handshake probíhá na pozadí. Volání `send()` před `wait_open()` skončí
   `InvalidArgumentError`.
3. **Jedno čtecí vlákno na jednu `Session`.** Metody `session.send()` a `session.state()` můžete
   volat z libovolného vlákna současně s příjmem, ale `session.wait_open()` a `session.receive()`
   nad jednou relací smí v daný okamžik volat jen jedno vlákno. `session.wake()` smí volat kdokoli.
4. **Role `"client"` nepřijímá příchozí relace automaticky.** Má-li zařízení roli `"client"`,
   nezapomeňte předat `client_role_applications=["vaseapp"]`, jinak příchozí relace tiše odmítne.
5. **Při `pin_mismatch_mitm` knihovna sama nereconnectuje.** Jde o záměrnou ochranu proti aktivnímu
   MITM útoku – stav zkontrolujte přes `dev.gateway_state` a nikdy klíč automaticky nepřepisujte
   bez vědomého rozhodnutí správce nebo uživatele.
6. **Nikdy nelogujte TOTP kódy.** Kódy z autentikátoru předávejte přímo do
   `complete_registration(kod)` / `confirm_device_add(kod)` a nikam je neukládejte.

---

## 11. Testy (`test_ap_python`)

Testovací sada v `python/tests/ap_api/` se spouští přes CTest (`ctest --test-dir build -R test_ap_python --output-on-failure`):

| Soubor | Co ověřuje |
|---|---|
| `test_api.py` | 1:1 shoda deklarací v `ap_c.h`, exportovaných symbolů sdílené knihovny a funkcí volaných balíčkem `ithaca.ap`; katalog událostí logu; `use_library`; otisky, `p256_der_to_raw64`, `last_error_info`, `HardwareKeys`. |
| `test_flows.py` | Všech 11 referenčních toků `control-flows.json` (`ControlClient` × `ControlServer` v paměti) bajt po bajtu. |
| `test_session.py` | Koncově šifrované relace `DeviceSession`, výměna seznamů, přenos 1 MiB oběma směry, detekce podvržených rámců a odvolaných zařízení. |
| `test_network.py` | Reálné TLS + WebSocket na `127.0.0.1`, ověřování X.509 certifikátů, `Connection`, `SessionConnection` (včetně `wake`) a `asyncio`. |
| `test_primitives.py` | `ithaca.ap.primitives`: vektory RFC 4648, 9285, 2202, 4231, 7693, 9106 v Pythonu, shoda s `base64`/`hashlib`/`hmac` na náhodných datech, zlaté vektory `primitives.json` a `seal-to-device.json` (tytéž co C++), soukromý soubor a skartace. |
| `test_pairing_mailbox.py` | Shoda C++ = Python: zavazek, SAS a QR (QR z C++ ověřené nezávislou implementací v Pythonu a naopak), přísné čtení QR, toky verze 2 (QR + krátký kód, schránka, push, protějšek verze 1). |
| `test_device.py` | Fasáda `ap.Device` nad reálným TLS serverem a `DeviceRelay`: `with` bloky, registrace, párování, `HardwareKeys`, `gateway_state`, `invisible`, `secondary_relay`, kontakty, `group_edges_sync`, okamžité odpojení relací při `revoke` a `Session.wake` (zapamatování, přerušení `receive(-1)` z jiného vlákna – stejné případy jako C++ `test_ap_device_session`). |

## 12. Primitiva pod protokolem (`ithaca.ap.primitives`)

Funkce pro aplikace nad protokolem (TOTP, záloha, zámek, otisk přílohy, schránka). Volají tytéž
funkce C++ přes C API ([ap_c](ap_c.md#primitiva)); výsledky jsou bajtově shodné s C++ (test
`test_primitives.py` i C++ test `test_ap_secure_primitives_vectors` čtou tytéž vektory
`tests/fixtures/ap/primitives.json`). Chyby jsou výjimky `ithaca.ap` (kap. 9), všechny podtřídy
`ap.ApError` s `.code`, `.name`, `.message`: neplatný text = `FormatError`, parametry mimo meze nebo
volání ve špatném pořadí = `InvalidArgumentError`, pozměněná data = `VerificationFailedError`, selhání
knihovny = `InternalError`, ostatní `ApError` s `.name` `"NotFound"` (`.code` 2) nebo `"Io"` (3); `"Device"` (9) jen u
`open_from_device`. Žádná primitiva nevrací `"Busy"` (ten je jen u zámku `io::FileLock` v C++).
Úplná tabulka C++ ↔ C ↔ Python je v [crypto.md](crypto.md#společné-pro-všechna-primitiva-výsledek-chyby-bajty-tajemství). Data (klíče, zprávy, hesla) berou funkce jako
`bytes`/`bytearray`/`memoryview`, text k dekódování (`*_decode`) jako `str`, cesty jako `str` nebo
`pathlib.Path`; vracejí `bytes` nebo `str`. Funkce smí volat libovolné vlákno; jen jeden objekt `Sha256Stream` nesmí
používat víc vláken najednou.

| Funkce | Výsledek | Podrobnosti |
|---|---|---|
| `base32_encode(value, padding=True)` / `base32_decode(text, padding=True)` | `str` / `bytes` | RFC 4648; `padding=False` = bez `=` (seed TOTP z `otpauth://` bývá bez výplně); malá písmena jsou chyba ([core](core.md#kódování-textu-base32-crockford-base32-base45)) |
| `crockford_encode(value)` / `crockford_decode(text, human=False)` | `str` / `bytes` | `human=True` přijme malá písmena, `I L O` a pomlčky |
| `base45_encode(value)` / `base45_decode(text)` | `str` / `bytes` | RFC 9285 (text pro QR) |
| `hmac_sha1(key, message)` / `hmac_sha512(key, message)` | `bytes` 20 / 64 B | RFC 2104 ([crypto](crypto.md#hmacsha1-hmacsha512)) |
| `blake2b(message, output_size=64, key=b"")` | `bytes` | RFC 7693; výstup 1–64 B, klíč 0–64 B |
| `Sha256Stream()` – `update(data)`, `finish()`, `reset()`, `close()`, `with` | `bytes` 32 B | po `finish()` je další `update`/`finish` `InvalidArgumentError` do `reset()`; po `close()` `ValueError`; jeden objekt v jednu chvíli jen jedno vlákno (střídání se synchronizací smí) |
| `argon2id(password, salt, *, memory_kib, iterations, parallelism, output_size=32, secret=b"", associated_data=b"")` | `bytes` | RFC 9106; meze v [crypto](crypto.md#argon2id-argon2idwithsecret); blokuje (desítky až stovky ms) – ne z GUI vlákna, v `asyncio` přes `asyncio.to_thread` |
| `SEAL_TO_DEVICE_OVERHEAD_BYTES` | `int` = 82 | |
| `seal_to_device(plaintext, associated_data, recipient_device_id, key_agreement_key)` | `bytes` | `recipient_device_id` 32 B, `key_agreement_key` 65 B; `len = len(plaintext) + 82` ([ap_secure](ap_secure.md#zapečetění-pro-zařízení-sealtodevice-openfromdevice)) |
| `verify_key_agreement_signature(signing_key, key_agreement_key, signature)` | `None` | **zastaralé**: podpis bez účtu (ap-ka/1) od 10800 neplatí – vyvolá vždy `VerificationFailedError`; použijte variantu pro účet |
| `verify_key_agreement_signature_for_account(signing_key, key_agreement_key, realm, user_id, signature)` | `None` | ověří dohodový klíč příjemce pro jeho účet (ap-ka/2, od 10700) před `seal_to_device`; neplatný podpis, ap-ka/1 nebo jiný účet `VerificationFailedError`, klíč není bod, špatná délka nebo `realm`/`user_id` mimo tvar `InvalidArgumentError` |
| `sign_add_account(user_private_key, pairing_id, nonce_a, nonce_b, signing_key, key_agreement_key, realm, user_id)` | `bytes` (64) | podpis účtu pro nové zařízení při párování (ap-add-account/1), soukromý klíč uživatele 32 B (od 10700) |
| `verify_add_account(user_public_key, pairing_id, nonce_a, nonce_b, signing_key, key_agreement_key, realm, user_id, signature)` | `None` | ověření na novém zařízení z vlastního stavu párování (od 10700); `VerificationFailedError` = odmítnout |
| `open_from_device(keys, sealed, associated_data)` | `bytes` | `keys` = `ithaca.ap.core.DeviceKeys` |
| `read_private_file(path, max_size)` / `shred_file(path)` | `bytes` / `None` | `path` = `str` nebo `pathlib.Path`; fail-closed čtení a skartace ([io](io.md#soukromý-soubor-čtení-a-skartace)) |

**Tajemství v Pythonu:** `bytes` v Pythonu nejde spolehlivě vymazat. Paměť, kterou vrátila knihovna,
se před uvolněním vynuluje (`ap_buffer_free`), ale kopie v objektu `bytes` zůstane, dokud ji neuklidí
garbage collector. Pro dlouho žijící klíče proto raději C++ (`SecretBytes`); v Pythonu držte tajemství
co nejkratší dobu a nelogujte je.

```python
import os
from ithaca import ap
from ithaca.ap import primitives
import ithaca.ap.core as core

# TOTP seed z otp-auth URI a jeden krok HOTP (RFC 4226)
seed = primitives.base32_decode("JBSWY3DPEHPK3PXP", padding=False)
mac = primitives.hmac_sha1(seed, (1).to_bytes(8, "big"))

# Klíč zálohy z hesla
salt = os.urandom(16)
key = primitives.argon2id(b"heslo", salt, memory_kib=65536, iterations=3, parallelism=4, output_size=32)

# Otisk velkého souboru po částech
with primitives.Sha256Stream() as stream, open("priloha.bin", "rb") as handle:
    for chunk in iter(lambda: handle.read(65536), b""):
        stream.update(chunk)
    digest = stream.finish()

# Zapečetění pro jiné zařízení a otevření
keys = core.DeviceKeys.generate()
info = keys.describe_for_account("ap", "u_0123456789abcdef0123456789abcdef")   # device_id, key_agreement_key,
                                                        # key_agreement_signature (ap-ka/2 pro tento účet)
primitives.verify_key_agreement_signature_for_account(info.signing_key, info.key_agreement_key, "ap",
                                                      "u_0123456789abcdef0123456789abcdef", info.key_agreement_signature)
box = primitives.seal_to_device(b"zprava", b"aad", info.device_id, info.key_agreement_key)
assert primitives.open_from_device(keys, box, b"aad") == b"zprava"

try:
    primitives.base45_decode("GGW")                     # 65536 > 65535
except ap.FormatError as error:
    print(error)
```
