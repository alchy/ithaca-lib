# Python knihovna `ithaca` – vývojářská příručka a reference (`ithaca.ap`, `ithaca.crypto`)

Složka `python/`. Balíček `ithaca` zpřístupňuje kompilované jádro `ithaca-lib` v čistém typovaném
Pythonu (`py.typed`, PEP 561) přes `cffi` v režimu ABI – **bez závislosti na `numpy`** a bez
duplikace kryptografie či protokolové logiky v Pythonu:

- **`ithaca.ap`** (`ap.Device`, `ap.Session`, `ap.HardwareKeys`, `ap.p256_der_to_raw64`,
  `ap.last_error_info`) – **vysokoúrovňová fasáda pro aplikace**. Spravuje profil na disku,
  šifrované řídicí spojení s bránou (relay) ve výchozím **protokolu v4**, registraci, párování
  zařízení (QR / SAS s účetní vazbou `ap-ka/2`), pozvánky kontaktů s `peer_user_id` a `result_box`,
  push / offline schránku i koncově šifrované relace (včetně přímé cesty P2P).
- **`ithaca.crypto`** – **samostatná fasáda kryptografických, kódovacích, AEAD, textových a
  platformních primitiv** (`argon2id`, `pbkdf2_hmac_sha256/512`, `sha256`, `Sha256Stream`,
  `hmac_sha1/256/512`, `blake2b`, stránkové a chunkované AEAD `aead_*`, Base32 / Crockford včetně
  bitového proudu / Base45, `utf8_is_valid`, `utf8_normalize_nfc`, `sanitize_filename`,
  `seal_to_device` / `open_from_device`, `SecretStore`, `PlatformDeviceKeys`).
- **`ithaca.ap.server`** – **bezstavové jádro protokolu pro stavbu vlastního relay serveru**
  (`RelayCore`, `create_relay_core`, `ControlServer`, `Command`, `result`). Veškerou kryptografii,
  ověřování podpisů, stavový automat spojení a auditní log řeší C++ jádro; server v Pythonu
  obsluhuje jen síť a své úložiště (např. PostgreSQL / Redis / SQLite).
- **`ithaca.ap.core`** – nízkoúrovňové automaty bez sítě a hodin (`ControlClient`, `DeviceSession`),
  síťové třídy bez profilu (`compat`, `Connection`, `SessionConnection`), otisky klíčů, QR/SAS
  pomocníci a kodér katalogu událostí (`encode_event`, `AppEventCatalog`).
- **`ithaca.ap.primitives`** – úplná sada nízkoúrovňových primitiv nad C ABI (`ap_c.h`), ze které
  čerpá i samostatný modul `ithaca.crypto`.
- **`ithaca.ap.platform`** – úložiště OS (`SecretStore`, `PlatformDeviceKeys`: Keychain / Secure
  Enclave, DPAPI / TPM / CNG, Linux Secret Service / `linux_file`), soukromé složky a Zero-TOFU
  DNS TXT pin `_ap.<doména>`.
- **`ithaca._cffi_loader`** – sdílený načítač sdílených knihoven a hlaviček C ABI pro `ithaca.ap`,
  `ithaca.gui` i nadstavbové aplikace.

Samotný `import ithaca` ani `from ithaca import ap` ještě **nenačítá žádnou sdílenou knihovnu**
(líné načítání sub-balíčků), takže před prvním voláním lze zvolit vlastní knihovnu přes
`ap.use_library(path)`.

---

## 1. Instalace a nalezení sdílené knihovny

Potřebujete **Python 3.10+**, balíček **`cffi>=1.15`** a přeloženou sdílenou knihovnu `ap`
(CMake volba `-DITHACA_LIB_WITH_AP=ON`):

```sh
# 1. Překlad sdílené knihovny ap (vznikne build/ap/libap.dylib, libap.so nebo ap.dll)
cmake -S . -B build -DITHACA_LIB_WITH_AP=ON
cmake --build build --target ithaca_ap_shared

# 2. Instalace Python balíčku ithaca (bez numpy – pouze cffi>=1.15)
python3 -m pip install -e python
```

Volitelné balíčky (`pyproject.toml` extras):

| Extra | Závislosti | Kdy použít |
|---|---|---|
| *(výchozí)* `pip install -e python` | `cffi>=1.15` | `ithaca.ap`, `ithaca.crypto`, `ithaca.gui`, `ithaca._cffi_loader` (**bez `numpy`**) |
| `pip install -e "python[cb11]"` | `numpy>=1.24` | nativní výpočetní jádro `ithaca.cb11` |
| `pip install -e "python[artifact]"` | `numpy>=1.24`, `msgpack>=1.0` | formát artefaktů `ithaca_artifact` |
| `pip install -e "python[test]"` | `pytest>=7.0` | běh testovací sady pod `pytest` |

Balíček `ithaca.ap` hledá sdílenou knihovnu (`libap.dylib` na macOS, `libap.so` na Linuxu, `ap.dll`
na Windows) přes `ithaca._cffi_loader` v tomto pořadí:

1. **Explicitní volba v kódu:** `ap.use_library("/cesta/k/libap.so")` zavolaná **před** prvním
   použitím tříd balíčku.
2. **Proměnná prostředí `AP_LIBRARY`** (a volitelně `AP_HEADER` s cestou k `ap_c.h`).
3. **Složka balíčku** `python/ithaca/ap/` (pro přibalený wheel).
4. **Složky sestavení** `build*/ap/` v kořeni `ithaca-lib`.

Rychlé ověření z příkazové řádky:

```sh
python3 -c "from ithaca import ap, crypto; import ithaca.ap.core as c; print(c.API_VERSION, crypto.sha256(b'abc').hex()[:16])"
```

---

## 2. Rychlý start s `ithaca.crypto` (kryptografie, AEAD, kódování, text)

Potřebujete-li jen lokální kryptografii, kódování, normalizaci hesel nebo bezpečnou sanitizaci
názvů souborů bez jakékoliv sítě, importujte přímo **`ithaca.crypto`**:

```python
import os
from ithaca import crypto

# 1. Normalizace hesla (deterministické NFC bez ICU) a odvození klíče Argon2id / PBKDF2
password = crypto.utf8_normalize_nfc("he\u0301slo").encode("utf-8")
salt = os.urandom(16)
master_key = crypto.argon2id(password, salt, memory_kib=65536, iterations=3, parallelism=4, output_size=32)

# 2. Stránkové AEAD (AES-256-GCM nebo ChaCha20-Poly1305) s doménovým podklíčem HKDF-SHA256
page_key = crypto.aead_derive_subkey(master_key, "vault.pages")
sealed_page = crypto.aead_seal_page(page_key, "vault.pages", role=1, page_index=0, plaintext=b"tajny zaznam")
plain_page = crypto.aead_open_page(page_key, "vault.pages", role=1, page_index=0, record=sealed_page)
assert plain_page == b"tajny zaznam"

# 3. Chunkované AEAD (vložený náhodný nonce i deterministický nonce pro proudy záloh)
base_nonce = os.urandom(crypto.AEAD_NONCE_BYTES)
chunk_nonce = crypto.aead_derive_chunk_nonce(base_nonce, chunk_index=0)
ct = crypto.aead_seal_chunk(page_key, "vault.backup", b"blob-42", 0, True, b"obsah", nonce=chunk_nonce)
assert crypto.aead_open_chunk(page_key, "vault.backup", b"blob-42", 0, True, ct, nonce=chunk_nonce) == b"obsah"

# 4. Bitový Crockford Base32 (seskupený kód) a sanitizace názvu souboru
code = crypto.crockford_encode_bits(os.urandom(15), symbol_count=24, group_size=4)
safe_name = crypto.sanitize_filename("../tajny\u202egpj.exe", max_bytes=64)
```

---

## 3. Rychlý start s `ap.Device` (protokol v4 ihned po otevření)

Pro 95 % klientských i serverových aplikací nad protokolem **ap** potřebujete jedinou třídu:
**`ap.Device`**. Od `AP_API_VERSION` **11500** používá `ap.Device` (stejně jako `ControlClient`,
`ControlServer` a `RelayCore`) ve výchozím nastavení **řídicí protokol v4** (`protocol_versions=[4]`,
`require_pairing_commitment=True`) – bez další konfigurace tedy ihned fungují:

- registrace účtu (R1),
- párování dalšího zařízení (R2) s QR / SAS závazkem a účetní vazbou `ap-ka/2`,
- pozvánky kontaktů s ověřeným `peer_user_id` a neprůhledným `result_box`,
- push notifikace a offline schránka (`mailbox_*`).

Objekty `ap.Device` i `ap.Session` podporují `with` blok, který po skončení automaticky řádně
uzavře spojení a odemkne profil na disku.

```python
from ithaca import ap

with ap.Device(profile="/tmp/moje-zarizeni") as dev:
    dev.set_setting("name", "Pracovni-notebook")
    dev.set_setting("relay", "relay.example.org")

    # Ověří compat, připne veřejný klíč brány a naváže řídicí spojení (protokol v4).
    dev.connect()
    dev.wait_connected(timeout_ms=20_000)

    stav = dev.status()
    print("ID zařízení:", stav.device_id.hex())
    print("Stav brány:", dev.gateway_state)       # "connected_primary"
    print("Protokol:", stav.protocol_version)     # 4
    print("Registrace:", stav.registration)       # "unregistered" nebo "registered"
```

Co vrací `dev.status()` a jaké datové typy čekat:

- Každý strukturovaný výsledek i událost je `Record` (podtřída `dict`), takže k polím můžete
  přistupovat jak přes klíč (`stav["device_id"]`), tak přes tečku (`stav.device_id`).
- Všechna binární pole (`device_id`, `pairing_id`, `session_id`, `service_key`, `safety_code`,
  `pairing_code`, `signing_key`, `key_agreement_key`, `key_agreement_signature`, `handle`, `box`,
  …) balíček **automaticky převádí na `bytes`** (a při odesílání zpět z `bytes` na hex).
- Kódy určené k porovnání člověkem mají vedle bajtů i čitelnou skupinovou podobu `<jméno>_display`.

---

## 4. Zero-TOFU připnutí klíče brány, `GatewayState` a Active-Passive failover

V produkčním nasazení nespoléhejte na TOFU: připněte veřejný X25519 klíč brány (32 B) předem (nebo
přes DNS TXT pin `verify_dns_pin=True`) a případně přidejte záložní bránu pro automatický failover.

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
| `"pin_mismatch_mitm"` | **Trvalý (sticky) bezpečnostní stav:** klíč služby v `compat` nebo v Noise NK handshaku nesouhlasil s připnutým klíčem. Automatické opakování se **okamžitě zastaví**, dokud aplikace explicitně nezasáhne (`set_primary_pin`, `set_secondary_relay`, `forget_service_key` nebo `disconnect`). |

Pravidla: primární a sekundární relay nesmějí mít stejný kanonický endpoint (`host:port`) ani stejný
`service_key` (`InvalidArgumentError`). Sekundární relay lze mimo aktivní spojení změnit či zrušit
přes `dev.set_secondary_relay(relay, key)` / `dev.set_secondary_relay(None)`.

---

## 5. Registrace účtu (R1) a párování dalšího zařízení v4 (R2)

### 5.1 Registrace prvního zařízení (R1)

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

Po registraci (nebo přidání zařízení) vrací `dev.self_user_key()` veřejný klíč účtu (65 B P-256
nekomprimovaný) a `dev.signed_device_list()` bajty podepsaného seznamu (obě bez spojení; bez účtu
vyhodí `ap.NotFoundError`). `dev.profile_created()` řekne, zda profil založilo toto otevření.

### 5.2 Přidání druhého zařízení v protokolu v4 (QR, SAS a `ap-ka/2`)

Protokol **v4** je výchozí – `ap.Device(profile)` nepotřebuje předávat `protocol_versions` ani
`require_pairing_commitment`. Nové zařízení (**B**) vytvoří závazek (`commit`), ukáže **QR kód**
(`event.pairing_qr`, hlavní cesta) a po otevření žádosti schvalujícím počítačem (**A**) oba dostanou
6místný **SAS kód** (`pairing_sas_ready`, záložní cesta bez kamery). Po schválení odešle A účet
podepsaný uživatelským klíčem (`ap-add-account/1`), B ověří účet a podepíše svůj dohodový klíč
přímo pro tento účet (`ap-ka/2`), načež A dokončí schválení a zapíše nový seznam zařízení.

**Nové zařízení (B):**

```python
with ap.Device(profile="/tmp/novy-notebook") as novy:
    novy.set_setting("name", "Novy-notebook")
    novy.set_setting("relay", "relay.example.org")
    novy.connect()
    novy.wait_connected(20_000)

    novy.request_device_add("jana@example.org")
    for event in novy.wait_events(timeout_ms=5_000):
        if event.event == "device_add_started":
            novy.confirm_device_add(input("6místný TOTP kód účtu: ").strip())
        elif event.event == "pairing_code_ready":
            print("Ukažte QR schvalujícímu počítači:", event.pairing_qr)
        elif event.event == "pairing_sas_ready" and not event.approver:
            if input(f"Souhlasí kód {event.pairing_sas[:3]} {event.pairing_sas[3:]}? [a/n]: ") == "a":
                novy.confirm_pairing_code()     # bez potvrzení B účet nikdy nepřijme
            else:
                novy.discard_device_add()
        elif event.event == "device_add_completed":
            print("Přidáno do účtu:", event.user_id)
            break
        elif event.event == "device_add_ended":
            # reason == "discarded" & detail == "not_confirmed" -> zrušil uživatel;
            # ostatní detail (account_invalid, account_mismatch, ...) -> chyba ověření.
            print("Párování skončilo:", event.reason, event.detail)
            break
```

**Schvalující počítač (A):**

```python
import threading
from ithaca import ap

with ap.Device("/cesta/k/profilu") as pocitac:
    pocitac.set_setting("relay", "relay.example.org")
    pocitac.connect()
    pocitac.wait_connected(timeout_ms=20_000)
    cekajici, qr_ok = set(), set()
    zamek = threading.Lock()

    def zkus(co, volani, *args):
        try:
            volani(*args)
            return True
        except ap.ApError as err:
            print(co, "selhalo:", err.name, err.message)
            return False

    def na_sken(qr_text: str):
        with zamek:
            for pid in list(cekajici):
                try:
                    pocitac.verify_pairing_qr(pid, qr_text.strip())
                except ap.InvalidArgumentError:
                    continue                                # QR jiné žádosti
                except ap.VerificationFailedError:
                    cekajici.discard(pid)
                    zkus("reject", pocitac.reject_device_add, pid)   # podvrh!
                    return
                except ap.ApError as err:
                    print("QR nejde ověřit:", err.name)
                    return
                cekajici.discard(pid)
                qr_ok.add(pid)
                zkus("claim", pocitac.claim_device_add, pid)
                return

    while True:
        for event in pocitac.wait_events(timeout_ms=1000):
            if event.event == "device_add_requested" and event.commitment:
                with zamek:
                    cekajici.add(event.pairing_id)          # bez kamery: tlačítko -> claim_device_add(pid)
            elif event.event == "pairing_sas_ready" and event.approver:
                pid = event.pairing_id
                with zamek:
                    overeno = pid in qr_ok
                    qr_ok.discard(pid)
                if overeno:
                    zkus("approve", pocitac.approve_device_add, pid)
                elif input(f"Kód {event.pairing_sas[:3]} {event.pairing_sas[3:]} souhlasí? [a/n] ") == "a":
                    if zkus("confirm", pocitac.confirm_pairing_sas, pid):
                        zkus("approve", pocitac.approve_device_add, pid)
                else:
                    zkus("reject", pocitac.reject_device_add, pid)
            elif event.event == "pairing_signature_invalid":
                print("BEZPEČNOSTNÍ VAROVÁNÍ: neplatný podpis ap-ka/2 pro žádost", event.pairing_id.hex())
            elif event.event in ("pairing_commit_mismatch", "device_add_claimed_elsewhere", "device_add_resolved"):
                with zamek:
                    cekajici.discard(event.pairing_id)
                    qr_ok.discard(event.pairing_id)
            elif event.event == "operation_failed":
                print("relay odmítl", event.operation, event.error)
```

Podrobnosti o stavech, opakování a rozboru hrozeb: [`../ap/pairing.md`](../ap/pairing.md).
Bez sítě jsou v `ithaca.ap.core` k dispozici `pairing_code`, `pairing_commit`,
`verify_pairing_commit`, `pairing_sas`, `pairing_qr_text`, `parse_pairing_qr` a `verify_pairing_qr`.

### 5.3 Seznam zařízení, přejmenování a okamžité odvolání (`revoke`)

- `dev.devices()` vrátí seznam zařízení z kryptograficky ověřeného podepsaného seznamu (včetně
  `device_id`, `name`, `this_device`, `online` a ověřených klíčů `signing_key`,
  `key_agreement_key`, `key_agreement_signature` jako `bytes`).
- `dev.rename(peer_device_id, "Novy-nazev")` vydá novou verzi seznamu s novým jménem.
- `dev.revoke(peer_device_id)` vydá novou verzi seznamu bez daného zařízení a **okamžitě uzavře
  všechny aktivní relace `Session`** (včetně přímých P2P UDP/KCP spojení) s odvolaným zařízením.
- Změna platí po potvrzení událostí `devices_changed`; případné odmítnutí přijde jako
  `operation_failed` (`operation == "hello"`). Podrobně: [ap_device](ap_device.md#přejmenování-a-odvolání).

---

## 6. Koncově šifrované relace (`Session`), pozvánky, push a offline schránka

Každá relace je obousměrný koncově šifrovaný proud bajtů (Noise NN + oboustranný podpis P-256
svázaný s oběma `device_id` i jménem `application` v prologu). Relay nikdy nevidí otevřená data.

### 6.1 Relace mezi vlastními zařízeními

```python
peers = [d for d in dev.devices() if not d.this_device and d.online]
target_id = peers[0].device_id

with dev.connect_to(target_id, "notes", timeout_ms=15_000) as session:
    session.wait_open(timeout_ms=15_000)   # dokončení E2E handshaku a ověření podpisu
    session.send(b"Ahoj z Pythonu!")

    while True:
        chunk, info = session.receive(timeout_ms=5_000)
        if chunk:
            print("Přijato:", chunk)
        if info.closed:
            print("Relace uzavřena:", info.clean, info.reason)
            break
```

Přijímající strana (`role == "both"` výchozí; u `role == "client"` je nutné uvést povolené aplikace
v `client_role_applications=["notes"]`):

```python
for event in dev.wait_events(timeout_ms=5_000):
    if event.event == "incoming_session" and event.application == "notes":
        with dev.accept_incoming(event.session_id) as session:
            session.wait_open(timeout_ms=15_000)
            payload, info = session.receive(timeout_ms=5_000)
            session.send(b"Potvrzuji prijeti: " + payload)
```

Pro `asyncio` mají `Device` i `Session` metody `wait_events_async()`, `connect_to_async()`,
`wait_open_async()`, `send_async()` a `receive_async()`.

### 6.2 Probuzení relace z jiného vlákna (`wake`)

`session.wake()` probudí jiné vlákno blokující v `session.receive(-1)` (vrátí `info.woken == True`
včetně případných dat, která právě dorazila). Je thread-safe i souběžně s `receive()` a po `close()`
nic nedělá.

```python
import queue
import threading
from ithaca import ap

outgoing: queue.Queue[bytes] = queue.Queue()

def session_loop(session: ap.Session) -> None:
    session.wait_open(30_000)
    while True:
        payload, info = session.receive(-1)
        handle(payload)
        if info.closed:
            break
        while True:
            try:
                item = outgoing.get_nowait()
            except queue.Empty:
                break
            session.send(item)

def send_from_other_thread(session: ap.Session, payload: bytes) -> None:
    outgoing.put(payload)
    session.wake()
```

### 6.3 Kontakty, pozvánky (`peer_user_id` a `result_box`) a skupiny

Ve výchozím stavu zařízení cizí účty odmítá. Pro meziúčtové relace (např. `"chat"`):

1. Otevřete `ap.Device(..., contact_applications=["chat"])`.
2. Vyměňte klíče přes pozvánky (`invite_create(handle8, box)` → `invite_fetch(handle8)` →
   `invite_accept(handle8, reply_box)` → `invite_done(handle8, box=result_box)`). Ve výchozím
   protokolu v4 nesou `invite_fetched` i `invite_request_received` pole `peer_user_id` a
   `invite_result_received` / `invite_status_received` volitelný neprůhledný `box` (1–256 B, čtěte
   `event.get("box")`).
3. Zaregistrujte ověřená zařízení kontaktu (pro `seal_to_device()` je povinný podpis `ap-ka/2`
   vázaný na `realm` a `user_id` kontaktu):

```python
dev.set_contact_peers([
    {
        "device_id": peer_device_id,               # 32 B
        "signing_key": peer_signing_pub,           # 65 B SEC1 P-256
        "key_agreement_key": peer_agreement_pub,   # 65 B SEC1 P-256
        "key_agreement_signature": peer_ka_sig,    # 64 B podpis ap-ka/2 pro (realm, user_id)
        "realm": peer_realm,                       # str z ověřeného záznamu kontaktu
        "user_id": peer_user_id,                   # str "u_" + 32 hex
        "user_fp": peer_user_fingerprint,          # 32 B otisk uživatelského klíče kontaktu
    }
])
```

Skupinové hrany synchronizujete `dev.group_edges_sync(group_id, member_user_ids, remove=False)` a
jednotlivý kontakt odeberete `dev.contact_remove(peer_user_id)`.

### 6.4 Push a offline schránka (`PeerOfflineError`, `mailbox_*`)

```python
try:
    session = dev.connect_to(peer_device_id, "notes")
except ap.PeerOfflineError:                       # err.failure == "peer_offline"
    box = dev.seal_to_device(peer_device_id, obsah, aad)
    dev.mailbox_put(peer_device_id, box, expires_in=3600)   # -> "mailbox_stored"

dev.register_push("fcm", token)   # token je tajemství, nikdy nelogovat -> "push_registered"

# Na cílovém zařízení po události "mailbox_available":
dev.mailbox_fetch(64)             # -> "mailbox_fetched": event["items"], event.more
# Pozor: čtěte event["items"] (event.items je metoda slovníku).
# Po zpracování: dev.open_from_device(item.box, aad) -> dev.mailbox_ack([item.item_id ...])
```

Podrobnosti o ochraně proti přehrání a podpisu odesílatele uvnitř boxu:
[`../ap/mailbox.md`](../ap/mailbox.md).

---

## 7. Hardwarové klíče (`ap.HardwareKeys`) a úložiště OS (`ithaca.ap.platform`)

### 7.1 Vlastní hardwarové / KMS klíče přes `ap.HardwareKeys`

`ap.HardwareKeys` automaticky spravuje životnost CFFI callbacků (`ap_device_keys_callbacks`) a lze
jej předat do `ap.Device(..., hardware_keys=hw)` i `core.DeviceKeys.from_callbacks(hw)`. Pro DER
podpisy z PKCS#11 / KMS / `cryptography` použijte přísný převod `ap.p256_der_to_raw64(der)`.

```python
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from ithaca import ap

signing_priv = ec.generate_private_key(ec.SECP256R1())
agreement_priv = ec.generate_private_key(ec.SECP256R1())

def pub65(priv) -> bytes:
    return priv.public_key().public_bytes(
        serialization.Encoding.X962,
        serialization.PublicFormat.UncompressedPoint,
    )

def hw_sign(message: bytes) -> bytes:
    return ap.p256_der_to_raw64(signing_priv.sign(message, ec.ECDSA(hashes.SHA256())))

def hw_agree(peer_public_key: bytes) -> bytes:
    peer_pub = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), peer_public_key)
    return agreement_priv.exchange(ec.ECDH(), peer_pub)

hw = ap.HardwareKeys(
    signing_public_key=pub65(signing_priv),
    agreement_public_key=pub65(agreement_priv),
    sign=hw_sign,
    agree=hw_agree,
    key_store_name="tpm2",
)

with ap.Device(profile="/tmp/profil-hw", hardware_keys=hw) as dev:
    assert dev.status().key_store == "tpm2"
```

### 7.2 Úložiště OS, soukromá složka a DNS TXT pin (`ithaca.ap.platform`)

Na macOS (Secure Enclave / Keychain), Windows (TPM / CNG / DPAPI) i Linuxu (Secret Service /
`linux_file`) umí knihovna úložiště OS přímo:

```python
from ithaca import ap
from ithaca.ap import platform

platform.ensure_private_directory(profile)            # POSIX 0700 / Windows chráněná DACL
with ap.Device(profile, key_store="platform", verify_dns_pin=True) as dev:
    print(dev.status().key_store)                     # "macos_secure_enclave", "windows_tpm", ...
    dev.set_setting("relay", "relay.example.org")
    dev.connect()                                     # pin z TXT _ap.relay.example.org (Zero-TOFU)
    print(dev.status().pin_source)                    # "dns_txt" | "dns_txt_dnssec" | "stored"

store = platform.SecretStore("moje.aplikace", profile)
db_key = store.load_or_create("db-key", size=32)      # 32 B v klíčence / DPAPI / Secret Service
```

| Funkce / třída | Popis |
|---|---|
| `ensure_private_directory(path)`, `is_private_directory(path)` | soukromá složka jen pro uživatele (re-export i v `ithaca.crypto`) |
| `secret_backend()`, `load_or_create_secret`, `store_secret`, `load_secret`, `delete_secret`, `SecretStore` | krátká tajemství (1..4096 B) v úložišti OS (re-export i v `ithaca.crypto`) |
| `PlatformDeviceKeys.open(service, metadata_dir, *, account=None, create=True, use_hardware=True, allow_software_file=True)`, `.delete(...)` | klíče zařízení P-256 v úložišti OS (`store_kind`, `storage`, `fallback_reason`, `created`; re-export i v `ithaca.crypto`) |
| `parse_dns_txt_pin(txt)`, `is_public_dns_hostname(host)`, `parse_doh_pin_response(body, fqdn, source)`, `lookup_dns_pin(host, transport=None)` | Zero-TOFU pin klíče relay z DNS TXT `_ap.<doména>` přes DoH |

---

## 8. Stavba vlastního relay serveru (`ithaca.ap.server`)

Modul `ithaca.ap.server` poskytuje bez-I/O automat **`ControlServer`** a továrnu **`RelayCore`**
(výchozí `protocol_versions=(4,)`). Server předává bajty metodě `receive(data, now_ms)`, vyřizuje
příkazy z `take_commands()` přes `complete(cmd.id, server.result(...), now_ms)` a odesílá
`take_output()`.

```python
import ithaca.ap.core as core
import ithaca.ap.server as server

service_priv = core.generate_service_key()
relay_core = server.create_relay_core(service_priv, node="1")
# relay_core.service_public_key() -> 32 B veřejný klíč pro GET /ap/v1/compat

conn = relay_core.create_connection(
    client_address="203.0.113.10",
    now_ms=1_700_000_000_000,
    max_devices=64,
    allow_phone_user_key=False,
    cross_account_applications=["chat"],
)

def on_ws_frame(frame_bytes: bytes, now_ms: int) -> bytes:
    conn.receive(frame_bytes, now_ms)
    for cmd in conn.take_commands():
        if not cmd.awaits_result:
            continue
        if cmd.command == "lookup_device":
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
    for entry in conn.take_log():
        zapis_audit(core.relay_line(entry.timestamp_us, entry.level, entry.channel, entry.message))
    return conn.take_output()
```

- **`server.COMMANDS`:** `lookup_device`, `store_device_list`, `session_ready`, `start_registration`,
  `verify_registration_code`, `create_account`, `cancel_registration`, `start_device_add`,
  `verify_device_add_code`, `device_add_challenge`, `device_add_reveal`, `device_add_account`,
  `device_add_signed`, `approve_device_add`, `reject_device_add`, `open_session`,
  `refresh_presence`, `close_transport`, `invite_create`, `invite_cancel`, `invite_fetch`,
  `invite_accept`, `invite_done`, `invite_reject`, `invite_status`, `contact_remove`,
  `group_edges_sync`, `push_register`, `push_unregister`, `mailbox_put`, `mailbox_fetch`,
  `mailbox_ack`.
- **`server.STATUSES`:** `ok`, `invalid`, `not_allowed`, `expired`, `bad_code`, `throttled`,
  `realm_unknown`, `realm_full`, `realm_locked`, `peer_offline`, `already_resolved`, `stale_list`,
  `email_failed`, `unavailable`, `invite_invalid`, `invite_expired`, `contact_limit`,
  `mailbox_full`, `group_limit`, `group_member_limit`.
- **`server.RESULT_FIELDS`:** `retry_after`, `limit`, `user_id`, `email`, `id`,
  `registration_code`, `expires_at`, `account`, `realm_policy`, `pending`, `user_public_key`,
  `account_reset`, `session_token`, `leg_node`, `handle`, `box`, `expires_in`, `outcome`,
  `peer_user_id`, `item_id`, `items`, `more`.

---

## 9. Přehled primitiv (`ithaca.crypto` a `ithaca.ap.primitives`)

Všechny funkce volají přímo přeložené C++ jádro přes `libap` ([ap_c](ap_c.md#primitiva)); jsou
bajtově shodné s C++ a bezpečné pro volání z více vláken (jeden objekt `Sha256Stream` smí v jednu
chvíli používat jen jedno vlákno). Kódovací a kryptografické funkce jsou dostupné jak přes
`from ithaca import crypto`, tak přes `from ithaca.ap import primitives` (a re-exportované na
`ithaca.ap`).

| Skupina | Funkce / konstanty | Popis |
|---|---|---|
| **Kódování** | `base32_encode(data, padding=True)`, `base32_decode(text, padding=True)` | Striktní Base32 RFC 4648 (`A-Z`, `2-7`) |
| | `crockford_encode(data)`, `crockford_decode(text, human=False, *, mode=None)` | Crockford Base32 (`"canonical"`, `"human"`, `"strict_case_insensitive"`) |
| | `crockford_encode_bits(msb_bits, symbol_count, group_size=0)`, `crockford_decode_bits(text, expected_symbols, *, mode="canonical", skip_whitespace=False)` | Bitový Crockford Base32 (MSB-first, seskupování pomlčkou, přesný počet 5bitových znaků) |
| | `base45_encode(data)`, `base45_decode(text)` | Striktní Base45 RFC 9285 (alfanumerický režim QR) |
| **Hashe a KDF** | `sha256(data)`, `Sha256Stream()` | Jednorázový i proudový SHA-256 (32 B; `with`, `update`, `finish`, `reset`) |
| | `hmac_sha1(key, data)`, `hmac_sha256(key, data)`, `hmac_sha512(key, data)` | HMAC (20 / 32 / 64 B; SHA-1 jen pro TOTP RFC 6238) |
| | `blake2b(data, output_size=64, key=b"")` | BLAKE2b RFC 7693 (`output_size` 1..64 B, `key` 0..64 B) |
| | `argon2id(password, salt, *, memory_kib, iterations, parallelism, output_size=32, secret=b"", associated_data=b"")` | Argon2id RFC 9106 (CPU/RAM náročné – mimo GUI vlákno, v `asyncio` přes `to_thread`) |
| | `pbkdf2_hmac_sha256(password, salt, iterations, output_size=32)`, `pbkdf2_hmac_sha512(..., output_size=64)` | PBKDF2-HMAC (RFC 8018; 1..10 000 000 iterací, 1..1024 B, bez PSA zámku) |
| **Stránkové a chunkované AEAD** | `AEAD_NONCE_BYTES` (12), `AEAD_TAG_BYTES` (16), `AEAD_RECORD_OVERHEAD_BYTES` (28) | Konstanty režie AEAD |
| | `aead_derive_subkey(master_key, domain)` | 32B doménový podklíč přes HKDF-SHA256 |
| | `aead_seal_page(key, domain, role, page_index, plaintext, *, algorithm="aes-256-gcm")`, `aead_open_page(...)` | Stránkové AEAD (`aes-256-gcm` / `chacha20-poly1305`), výstup `[12 B nonce][ct][16 B tag]` |
| | `aead_derive_chunk_nonce(base_nonce, chunk_index)` | Deterministický 12B nonce `base_nonce XOR (4x 0x00 \|\| be64(chunk_index))` |
| | `aead_seal_chunk(key, domain, context_id, chunk_index, is_final, plaintext, *, nonce=None, algorithm="aes-256-gcm")`, `aead_open_chunk(...)` | Chunkované AEAD s vloženým náhodným nonce (`nonce=None`) nebo externím 12B nonce |
| **Text a soukromé soubory** | `utf8_is_valid(data)`, `utf8_normalize_nfc(text_or_bytes)` | Přísná validace UTF-8 (RFC 3629) a deterministické NFC bez ICU |
| | `sanitize_filename(raw, *, max_bytes=128, fallback="file")` | Ochrana před traversalem, BiDi RLO (`U+202E`) a rezervovanými jmény Windows |
| | `read_private_file(path, max_size)`, `shred_file(path)` | Fail-closed čtení soukromého souboru (`0600`, ne odkaz) a skartace nulami |
| **Kryptografie zařízení** | `SEAL_TO_DEVICE_OVERHEAD_BYTES` (82), `seal_to_device(...)`, `open_from_device(keys, sealed, aad)` | Zapečetění pro dohodový klíč zařízení a otevření klíči `DeviceKeys` |
| | `verify_key_agreement_signature_for_account(...)`, `sign_add_account(...)`, `verify_add_account(...)` | Ověření účetně vázaného podpisu `ap-ka/2` a podpisu účtu `ap-add-account/1` |

> **Poznámka k tajemstvím v Pythonu:** Nativní knihovna nuluje všechny své dočasné buffery i
> výstupní `ap_buffer` při `ap_buffer_free()`, ale objekt `bytes` v Pythonu po vytvoření přepsat
> nejde a zůstává v paměti procesu do úklidu garbage collectorem. Dlouho žijící tajemství držte
> raději v C++ (`SecretBytes`) nebo v úložišti OS (`SecretStore`).

---

## 10. Stručný přehled API (`ap.Device`, `ap.Session`, `ap.core`, `_cffi_loader`)

| Modul / třída | Hlavní metody a vlastnosti |
|---|---|
| `ap.Device(profile=None, *, create=True, log=True, transport=None, reconnect=None, client_role_applications=None, contact_applications=None, default_realm=None, primary_service_key_pin=None, secondary_relay=None, require_service_key_pin=False, invisible=False, allow_phone_user_key=False, hardware_keys=None, callbacks=None, protocol_versions=None, require_pairing_commitment=True, verify_dns_pin=False, key_store="software")` | Context manager (`with`), výchozí `protocol_versions=[4]` a `require_pairing_commitment=True`; `gateway_state`, `invisible`, `status()`, `self_user_key()`, `signed_device_list()`, `profile_created()`, `set_setting(k, v)`, `set_primary_pin`, `set_secondary_relay`, `set_invisible`, `set_contact_peers`, `delete_hardware_keys`, `connect()`, `wait_connected()`, `disconnect()`, `reconnect_now()`, `wait_events()` (+ `_async`), `set_own_device_name`, `register_account`, `complete_registration`, `cancel_registration`, `request_device_add`, `confirm_device_add`, `confirm_pairing_code`, `discard_device_add`, `pending_requests`, `claim_device_add`, `verify_pairing_qr`, `confirm_pairing_sas`, `approve_device_add`, `reject_device_add`, `devices()`, `rename`, `revoke`, `reset_account`, `forget_service_key`, `invite_create/cancel/fetch/accept/done(handle, box=None)/reject/status`, `contact_remove`, `group_edges_sync`, `register_push`, `unregister_push`, `mailbox_put/fetch/ack`, `seal_to_device`, `open_from_device`, `connect_to(..., typed_failure=True, with_retry_after=True)` (+ `_async`), `accept_incoming`, `reject_incoming`, `pending_incoming`, `sessions()`, `free()` |
| `ap.Session` | Context manager (`with`), `wait_open()` (+ `_async`), `send()` (+ `_async`), `receive()` → `(bytes, Record)` (+ `_async`), `wake()`, `state()`, `close()`, `free()` |
| `ithaca.ap.core` | `HardwareKeys`, `DeviceKeys` (`generate`, `from_serialized`, `from_callbacks`, `describe`, `describe_for_account`, `delete_hardware`), `p256_der_to_raw64`, `last_error_info`, `generate_service_key`, `service_public_key`, `fingerprint`, `fingerprint_text`, `pairing_code`, `pairing_commit`, `verify_pairing_commit`, `pairing_sas`, `pairing_qr_text`, `parse_pairing_qr`, `verify_pairing_qr`, `connect_failure_name`, `describe_device_list`, `same_device_name`, `encode_event`, `AppEventCatalog`, `relay_line`, `email_hint`, `event_catalog`, `ControlClient`, `DeviceSession`, `compat`, `Connection`, `SessionConnection` |
| `ithaca._cffi_loader` | `platform_library_name`, `extract_cdef_between_markers`, `find_header`, `find_shared_library`, `take_c_buffer_bytes` |

---

## 11. Tabulka chyb a strukturovaná diagnostika (`last_error_info`)

Při chybě vyhodí C API výjimku **`ap.ApError`** (nebo specifickou podtřídu) s atributy `err.code`,
`err.name`, `err.message`, `err.detail` (a u `connect_to()` také `err.failure` a `err.retry_after`).
Strukturovanou diagnostiku poslední chyby vlákna vrací `ap.last_error_info()`:

| Kód | `error_name` | `category` | Výjimka v Pythonu | Kdy typicky nastává |
|---|---|---|---|---|
| `1` | `InvalidArgument` | `usage` | `ap.InvalidArgumentError` | Špatný parametr, volání ve špatném stavu, chybějící pin při `require_service_key_pin=True`, délka klíče / nonce mimo meze. |
| `2` | `NotFound` | `not_found` | `ap.NotFoundError` (`connect_to` offline cíl: `ap.PeerOfflineError`) | Neexistující profil (`create=False`), neznámé zařízení, cílové zařízení je offline, chybějící klíč / záznam. |
| `3` | `Io` | `io` | `ap.ApError` | Řídicí spojení nebo datová noha není otevřená, selhání sítě nebo disku, cizí práva / odkaz u `read_private_file` / `shred_file`. |
| `4` | `Format` | `format` | `ap.FormatError` | Poškozený profil, neplatné CBOR / Base32 / Crockford / Base45 / UTF-8 nebo nekanonický DER podpis. |
| `5` | `Unsupported` | `usage` | `ap.UnsupportedError` | Operace nepodporovaná v dané konfiguraci, verzi protokolu nebo na dané platformě (např. `delete_hardware_keys` u softwarových klíčů). |
| `6` | `Busy` | `transient` | `ap.ApError` | Složku profilu drží jiný proces / jiná instance `ap.Device`, nebo HTTP 429 z `compat`. |
| `8` | `Timeout` | `transient` | `ap.ApError` | Vypršel časový limit `wait_connected`, `connect_to` nebo `session.wait_open`. |
| `9` | `Device` | `hardware` | `ap.ApError` | Callback `ap.HardwareKeys` selhal nebo hardwarový čip vrátil chybu. |
| `10` | `Internal` | `internal` | `ap.InternalError` | Vnitřní chyba kryptografického poskytovatele nebo paměti. |
| `11` | `VerificationFailed` | `security` | `ap.VerificationFailedError` | **Bezpečnostní selhání:** neshoda připnutého `service_key` (`pin_mismatch_mitm`), neplatný TLS certifikát, porušená značka AEAD nebo neplatný podpis (`ap-ka/2`, `ap-add-account/1`). |

---

## 12. Testy (`test_ap_python`, `test_cffi_loader`, `test_gui_python`)

```sh
ctest --test-dir build -R "test_ap_python|test_python_cffi_loader|test_gui_python" --output-on-failure
```

| Soubor | Co ověřuje |
|---|---|
| `python/tests/test_cffi_loader.py` | `ithaca._cffi_loader` bez nutnosti sestavené sdílené knihovny. |
| `python/tests/ap_api/test_api.py` | 1:1 shoda deklarací v `ap_c.h`, exportovaných symbolů `libap` a funkcí balíčku `ithaca.ap`; katalog logu, `use_library`, `HardwareKeys`, `p256_der_to_raw64`, `last_error_info`. |
| `python/tests/ap_api/test_primitives.py` | Všechna primitiva v `ithaca.ap.primitives` a `ithaca.crypto` (RFC vektory, porovnání s `hashlib`/`hmac`/`base64`, zlaté vektory, stránkové/chunkované AEAD, PBKDF2, bitový Crockford, UTF-8/NFC, `sanitize_filename`, soukromý soubor a čistý import bez `numpy`). |
| `python/tests/ap_api/test_flows.py` | Referenční toky `control-flows.json` (`ControlClient` × `ControlServer`) bajt po bajtu. |
| `python/tests/ap_api/test_device_add_v4.py` | Párování v4 s účetní vazbou `ap-ka/2`, podvržený účet/podpis i odmítnutí nižších verzí. |
| `python/tests/ap_api/test_pairing_mailbox.py` | Závazek, SAS, QR, offline schránka a push (shoda C++ = Python). |
| `python/tests/ap_api/test_session.py` | E2E relace `DeviceSession`, přenos 1 MiB, detekce podvržených rámců a odvolaných zařízení. |
| `python/tests/ap_api/test_network.py` | Reálné TLS + WebSocket na `127.0.0.1`, `Connection`, `SessionConnection` a `asyncio`. |
| `python/tests/ap_api/test_platform.py` | `ithaca.ap.platform` (`SecretStore`, `PlatformDeviceKeys`, soukromé složky, DNS TXT pin). |
| `python/tests/ap_api/test_device.py` | Kompletní fasáda `ap.Device` s výchozím protokolem v4 nad reálným TLS relayem. |
