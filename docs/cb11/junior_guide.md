# Průvodce pro junior vývojáře: Vlastní standalone systém nad CB11 & `ithaca.cb11`

> [!NOTE]
> Tento průvodce tě krok za krokem provede stavbou **vlastního neuro-symbolického systému na vlastních datech** pomocí knihoven `ithaca.cb11` (nativní C++20/C11 jádro v `ithaca-lib`) a `cb11` (vysokoúrovňové Python fasády).
> Současně otevřeně uvádí, **co už funguje ihned out-of-the-box** a **kde dnes stále existují mezery nebo skrytá vazba na výchozí datasety CB11** (viz sekce [Gap Matrix](#chybějící-komponenty-a-metody-pro-100-nezávislost-na-výchozích-datech-gap-matrix)).

**Celkové skóre připravenosti pro 100% standalone systém na vlastních datech (dnes): `6 / 10`**

---

## 0. Architektura v kostce a celkový workflow

Systém tvoří dvě čistě oddělené vrstvy:

1. **Nativní jádro `ithaca.cb11`** (`ithaca-lib/python/` + `libithaca_cb11.{dylib,so,dll}`):
   - Závisí **pouze na `stdlib` + `numpy`** (nulová závislost na PyTorch za běhu!).
   - Poskytuje `load_reader()`, `load_searchview()`, `extract_span()`, `Executor` a `info()`.
2. **Vysokoúrovňové Python fasády `cb11`** (`cb11/`):
   - Líné top-level moduly (`cb11/__init__.py`): `cb11.blocks`, `cb11.dna`, `cb11.datasets`, `cb11.native` + pomocné moduly `cb11.sdk.udpipe`, `cb11.sdk.textindex`, `cb11.telemetry`.

```mermaid
flowchart TD
    RAW["1. Vlastní syrový text (.txt / .conllu)"] --> PARSE["cb11.sdk.udpipe<br/>parse_conllu() / UDPipeOracle"]
    PARSE --> BLOCKS["2. Znalostní bloky<br/>cb11.blocks.put(..., data_dir=...)"]
    BLOCKS --> IDX["DiskIndex / WordLayer<br/>cb11.sdk.textindex"]
    DNA["4-5. Jazyková DNA & Relace<br/>cb11/dna/&lt;lang&gt;/*.json + relations.json"] --> BLOCKS
    DNA --> TRAIN["3. Trénink vah (.pt)<br/>Kg2Net (train.py) / SearchViewNet [GAP]"]
    BLOCKS --> TRAIN
    TRAIN --> EXP["Export .pt -> .cb11bin<br/>cb11.datasets.export_weights()"]
    EXP --> NATIVE["6. Nativní C++ inference (0 PyTorch)<br/>ithaca.cb11.load_reader() / load_searchview()"]
    IDX --> NATIVE
    NATIVE --> TEL["7. Live Telemetrie<br/>cb11.telemetry.bus (Layer 0) / v1.0 [GAP]"]
```

---

## 1. Instalace a izolace vlastního projektu (5 minut)

### 1.1 Sestavení nativní knihovny `libithaca_cb11`

```bash
# V repozitáři ithaca-lib:
cmake -S /Users/j/Projects/ithaca-lib -B /Users/j/Projects/ithaca-lib/build \
  -DITHACA_LIB_WITH_CB11=ON \
  -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF \
  -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
cmake --build /Users/j/Projects/ithaca-lib/build --target ithaca_cb11

# Instalace Python balíčku ithaca-cb11 (pouze numpy, bez PyTorch):
pip install --no-deps -e /Users/j/Projects/ithaca-lib/python
```

Ověření v Pythonu:

```python
from ithaca import cb11 as native_cb11

print(native_cb11.info())
# {'abi_version': 1, 'blas': 'Accelerate', 'library': '.../libithaca_cb11.dylib',
#  'fragments': ['exec', 'graph', 'net_kg2', 'net_sv']}
```

### 1.2 Izolace cest přes vlastní `my_project.yaml`

CB11 podporuje překrytí cest přes `CB11_CONFIG` nebo `cb11.paths.use_config(...)` (`cb11/paths.py:37-134`):

```yaml
# my_project.yaml
format: 1
default_lang: cs
paths:
  dirs:
    data: /abs/path/to/my_data
    kg: /abs/path/to/my_data/kg
    kg2: /abs/path/to/my_data/kg2
    var: /abs/path/to/my_data/var
core:
  backend: cpp
  strict_native: true
  threads: 4
```

```python
import os
os.environ["CB11_CONFIG"] = "/abs/path/to/my_project.yaml"

import cb11
print(cb11.native.status())
```

> [!WARNING]
> **Časté úskalí (Import-time caching cest):**
> Nastav `CB11_CONFIG` **před** prvním `import cb11`! Moduly `cb11/sdk/ud.py:18` (`DNA_ROOT = paths.dir("dna")`), `cb11/kg2/run.py:17` (`DATA = paths.dir("kg2")`) a `cb11/kg2/train.py:155` (`TUTOR = paths.kg2("tutor")`) vyhodnocují cesty jednou při importu. Pokud zavoláš `cb11.paths.use_config(...)` až po importu, tyto konstanty zůstanou ukazovat na staré cesty.

---

## 2. Krok 1: Příprava a parsování vlastních textů (CoNLL-U / UDPipe)

**Stav:** Funguje výborně out-of-the-box (online přes UDPipe 2 i 100% offline z CoNLL-U).

Všechny parserové primitiva žijí v `cb11/sdk/udpipe.py` (bez závislosti na PyTorch či výchozích datech):

### Varianta A: 100% offline z vlastního CoNLL-U (např. ze Stanza, spaCy-UD nebo lokálního UDPipe)

```python
from pathlib import Path
from cb11.sdk.udpipe import parse_conllu, CachedOracle

conllu_text = """
# text = Apollo 11 přistálo na Měsíci.
1\tApollo\tApollo\tPROPN\t_\tCase=Nom|Gender=Neut|Number=Sing\t3\tnsubj\t_\t_
2\t11\t11\tNUM\t_\tNumForm=Digit\t1\tnummod\t_\t_
3\tpřistálo\tpřistát\tVERB\t_\tGender=Neut|Number=Sing|Tense=Past\t0\troot\t_\t_
4\tna\tna\tADP\t_\tCase=Loc\t5\tcase\t_\t_
5\tMěsíci\tMěsíc\tPROPN\t_\tCase=Loc|Gender=Masc|Number=Sing\t3\tobl\t_\tSpaceAfter=No
6\t.\t.\tPUNCT\t_\t_\t3\tpunct\t_\t_
"""

parses = parse_conllu(conllu_text, provenance="custom:conllu")
print(len(parses), parses[0].text, [t.lemma for t in parses[0].tokens])

# Volitelně: uložení do vlastní cache parses.json (bez volání UDPipe)
cache = CachedOracle(inner=None, path=Path("my_data/kg/cs/parses.json"))
cache.seed_parses(parses)
cache.flush()
```

### Varianta B: Online přes lokální UDPipe 2 server s diskovou cache

```python
from pathlib import Path
from cb11.sdk.udpipe import UDPipeOracle, CachedOracle

live = UDPipeOracle(
    base_url="http://127.0.0.1:42201",
    model="czech",
    lang="cs",
)
oracle = CachedOracle(live, Path("my_data/kg/cs/parses.json"))

parses = oracle.segment("Projekt Apollo byl americký vesmírný program. Probíhal v letech 1961–1972.")
oracle.flush()
```

> [!TIP]
> `UDPipeOracle` nikdy nemá výchozí `base_url` (`cb11/sdk/udpipe.py:216`), takže uživatelský text nikdy neodejde ze stroje bez tvého vědomí. Pro dávkové parsování použij `oracle.parse_lines(texts)` nebo `oracle.segment_many(paragraphs, max_workers=4)`.

---

## 3. Krok 2: Vlastní znalostní bloky a vlastní úložiště

**Stav:** CRUD bloků (`cb11.blocks`) a segmentovaný diskový index (`cb11.sdk.textindex`) fungují nad vlastním `data_dir`. Chybí automatická synchronizace `blocks -> DiskIndex` a vlastní Python storage port pro `cb11.kg.store`.

### 3.1 Správa vlastních bloků přes `cb11.blocks` (`cb11/blocks.py`)

```python
from pathlib import Path
import cb11

MY_KG = Path("my_data/kg")

# 1. Vložení bloku 100% offline s předparsovanými větami (bez UDPipe):
rec = cb11.blocks.put(
    title="Apollo 11",
    text="Apollo 11 přistálo na Měsíci.",
    lang="cs",
    world="work:space",          # povolený formát: reality | work:<slug> | fiction:<slug>
    source="user:junior",
    parse=list(parses),          # z Kroku 1 (cb11.sdk.parse.Parse)
    data_dir=MY_KG,
)
print("Uloženo:", rec.stem, rec.path, rec.n_sentences, rec.n_statements)

# 2. Výpis, čtení a validace vlastního úložiště:
print(cb11.blocks.list("cs", world="work:space", data_dir=MY_KG))
detail = cb11.blocks.get(rec.stem, lang="cs", data_dir=MY_KG)
report = cb11.blocks.validate("cs", data_dir=MY_KG)
assert report.ok, report.issues

# 3. Smazání:
# cb11.blocks.delete(rec.stem, lang="cs", data_dir=MY_KG)
```

> [!WARNING]
> **Časté úskalí (`blocks` vs. `DiskIndex`):**
> `cb11.blocks.put()` zapíše `<data_dir>/<lang>/blocks/<stem>.json` a `index.json` (`cb11/blocks.py:250-270`), ale **neaktualizuje** `DiskIndex` (`cb11/sdk/textindex.py`) ani matici vektorů `svecs.npy` pro `SearchView`. Pokud stavíš vyhledávání nad `DiskIndex`, musíš segment připojit nebo index přestavět přes `cb11.sdk.textindex`.

### 3.2 Vlastní úložiště v C++ (`ithaca::cb11::IndexStoragePort` & `WeightStorePort`)

V C++ jádru `ithaca-lib` můžeš bez zásahu do L1–L3 vyměnit úložiště indexu nebo vah (např. za SQLite, LMDB nebo šifrovaný VFS) zděděním portů v `include/ithaca/cb11/ports/`:
- `IndexStoragePort` (`index_storage_port.h`) — stačí implementovat `backendName`, `get`, `put`, `remove`, `count`, `sync`.
- `WeightStorePort` (`weight_store_port.h`) — vlastní načítání `.cb11bin` bufferů místo `MmapWeightStore`.

V Python vrstvě `cb11/kg/store.py` zatím ekvivalentní abstraktní `StoragePort` chybí — vše je vázáno na JSON soubory na disku.

---

## 4. Krok 3: Trénink `Kg2Net` & `SearchViewNet` na vlastních datech a export `.cb11bin`

**Stav:**
- Export `.pt -> .cb11bin` (`cb11.datasets.export_weights`): **Funguje ihned (10/10)**.
- Trénink vlastních slovních vektorů (`cb11.kg2.vectors.train`): **Funguje**.
- Trénink `Kg2Net` (`cb11/kg2/train.py`): **Částečně — blokováno hardcoded `CORPUS` v `train()`**.
- Trénink `SearchViewNet`: **Chybí úplně (P0 gap)**.

### 4.1 Co dnes funguje: Registrace datasetu a export `.pt -> .cb11bin`

```python
from pathlib import Path
import cb11

# Registrace vlastního korpusu v lokálním registru (bez zásahu do výchozího var/datasets.json):
reg = Path("my_data/var/datasets.json")
cb11.datasets.register("muj_korpus", "my_data/kg/cs", lang="cs", kind="corpus", registry_path=reg)
check = cb11.datasets.validate("muj_korpus", registry_path=reg)
assert check.ok, check.issues

# Programový export libovolného PyTorch .pt checkpointu do 64B-zarovnaného .cb11bin se SHA-256:
rep = cb11.datasets.export_weights(
    "my_data/models/my_reader.pt",
    "my_data/cb11bin/my_reader.cb11bin",
    model_kind="kg2",   # "kg2" | "searchview" | "ast" (nebo None = autodetekce)
    verify=True,        # okamžitý SHA-256 round-trip test
)
print(f"Exportováno {rep.n_tensors} tenzorů, SHA-256: {rep.data_sha256[:12]}...")
```

### 4.2 Úskalí při tréninku `Kg2Net` na vlastních datech (`cb11/kg2/train.py`)

Funkce `cb11.kg2.train.train(...)` má na řádku `812` **natvrdo přepsaný korpus**:

```python
# cb11/kg2/train.py:812
ACTIVE["corpus"] = CORPUS_R6 if corpus_name == "r6" else CORPUS
```

Navíc:
- `TUTOR = paths.kg2("tutor")` (`train.py:155`) a `qparses` (`train.py:249`) ukazují na globální `data/kg2/`.
- `train_context()` (`train.py:733`) má natvrdo `for lang in ("en", "cs"):`.

**Dnešní workaround pro vlastní trénink `Kg2Net`:**
1. Ulož vlastní bloky do struktury `<my_kg2>/corpus/<lang>/blocks/*.json` + `parses.json` a nastav `CB11_CONFIG` s `paths.dirs.kg2: /abs/path/to/my_kg2`.
2. Nebo volej `cb11.kg2.graph.load_memories([Path("my_data/kg/cs")])` a sestav vlastní trénovací smyčku nad `cb11.kg2.model.Kg2Net` + `cb11.kg2.train.loss_of()`.

### 4.3 Úskalí u `SearchViewNet`

V celém `cb11/` ani `scripts/` **neexistuje funkce ani skript pro trénink `SearchViewNet`** — `cb11/kg2/searchview.py` obsahuje pouze definici sítě `SearchViewNet` a inferenční wrapper `SearchView`. Pro vlastní data si dnes junior musí napsat vlastní kontrastivní (InfoNCE / cosine) trénovací smyčku nad `SearchViewNet(out_dim=...)` a uložit checkpoint ve tvaru `{"config": net.config, "state": net.state_dict()}` před exportem přes `cb11.datasets.export_weights(..., model_kind="searchview")`.

---

## 5. Krok 4: Úprava relací, lingvistických vazeb a slovníkových mostů

**Stav:** Deklarativní JSON soubory + inspekce, validace a reload přes `cb11.dna` fungují čistě. Chybí programové editační/CRUD metody.

Kde žijí pravidla:
- `cb11/dna/relations.json` — kanonické mapování predikátů (`predicate_map`), aliasové nápovědy (`alias_cues`), kauzální nápovědy (`causal_cues`) a Datalog/Horn pravidla (`rules`, např. tranzitivita `located_in`, `is_a`, `part_of`).
- `cb11/dna/<lang>/lexicon.json` — slovníkové mosty (`word_bridges`), jednotky (`units`, `unit_abbrev`), třídy (`class_roots`), pádové předložky (`case_kinds`), externí slovníky (`lexicon_files`).
- `cb11/dna/<lang>/grammar.json` — tázací slova (`interrogatives`), modifikátory, `udpipe` metadata.
- `cb11/dna/<lang>/genes.json` a `cb11/dna/ud/genes.json` — dekompoziční pravidla (geny).

### Jak bezpečně upravit a ověřit DNA v Pythonu

```python
import cb11

# 1. Inspekce (vrací hlubokou kopii, nemůže rozbít cache):
overview = cb11.dna.inspect("cs")
print("Dostupné sekce:", list(overview["sections"].keys()))

lex = cb11.dna.inspect("cs", "lexicon")
rels = cb11.dna.inspect("cs", "relations")
print("Počet Horn pravidel:", len(rels["rules"]))

# 2. Po ruční úpravě JSON souboru VŽDY vyčisti @lru_cache a zvaliduj:
cleared = cb11.dna.reload()
print("Vyčištěné cache:", cleared)

rep = cb11.dna.validate("cs")
if not rep.ok:
    for issue in rep.issues:
        print(f"[{issue.severity}] {issue.file}: {issue.message}")
```

> [!WARNING]
> **Časté úskalí (`relations.json` a vlastní `dna` adresář):**
> `cb11/knowledge/graph.py:25` a `cb11/solvers/ast_nn.py:891` čtou natvrdo `paths.ROOT / "cb11" / "dna" / "relations.json"` místo `paths.dir("dna") / "relations.json"`. Při použití vlastního `dna` adresáře mimo repozitář tedy `cb11.knowledge` stále načte výchozí `relations.json` z repozitáře!

---

## 6. Krok 5: Přidání zcela nového jazyka od nuly (např. `de` nebo `sk`)

**Stav:** Částečně funguje (jádro UD + `cb11.dna.validate` jsou jazykově nezávislé), ale vyšší dialogové vrstvy a část tréninku mají natvrdo předpoklad `cs`/`en`.

### Co musíš vytvořit pro nový jazyk `<lang>` (např. `sk` nebo `de`)

1. **Vytvoř adresář `cb11/dna/<lang>/`** se 4 povinnými JSON soubory (schéma hlídá `cb11/dna/schema.py:41-78`):
   - `grammar.json` (`question_marks`, `content`, `nameable`, `pro_drop`, `subject_roles`, `class_pred`, `class_roles`, `kinds`, `interrogatives`, `interrogative_modifiers`, `modified_kinds`, `modified_default`, `topic_link`, `udpipe`)
   - `lexicon.json` (`units`, `unit_abbrev`, `word_bridges`, `lexicon_files`, `class_roots`, `case_kinds`)
   - `surface.json` (`markers`, `seed_forms`, `surface_rules`)
   - `utterances.json` (`say`, `reply`, `greetings`, `commands`, `speech_acts`)
2. **Přidej sekci `<lang>` do `cb11/dna/relations.json`** (`predicate_map`, `alias_cues`, `causal_cues`, `locative_preps`, ...).
3. **Zaregistruj UDPipe model v `cb11.yaml`** pod `services.udpipe.<lang>` a `languages.<lang>`.
4. **Ověř schéma přes `cb11.dna.validate("<lang>")`:**

```python
import cb11

cb11.dna.reload()
rep = cb11.dna.validate("de")
assert rep.ok, rep.issues
```

> [!CAUTION]
> **Skrytá úskalí pro 3. jazyk (např. `de` / `sk`):**
> - V `cb11/dialog/handlers/` (`infobox.py`, `multi_entity.py`, `relations.py`, `fallbacks.py`, `synthesis.py`), `cb11/tui/app.py` a `cb11/solvers/ast_nn.py:451` jsou desítky binárních větví `if lang == "cs" ... else ...` (které pro `de`/`sk` tiše spadnou do anglických řetězců nebo na anglický UDPipe port `42301`).
> - `cb11/sdk/ud.py:157` (`router_shape(langs=("en", "cs"))`) a `cb11/kg2/train.py:733` (`train_context`) mají jazyky natvrdo omezené na `("en", "cs")`.
> - Neexistuje generátor kostry (`cb11.dna.init_language("de")`), musíš zkopírovat `cb11/dna/cs/` nebo `en/` a ručně upravit.

---

## 7. Krok 6: Nativní C++ inference (`ithaca.cb11`) s nulovou závislostí na PyTorch

**Stav:**
- Přímé volání **`ithaca.cb11`** (`load_reader`, `load_searchview`, `extract_span`, `Executor`): **100% bez PyTorch za běhu!**
- Vysokoúrovňový `cb11.kg2.infer.Answerer` a `cb11.kg2.searchview.SearchView`: **Stále natvrdo importují `torch` a načítají `.pt`!** (P0 gap).

### 7.1 Čistě nativní běh (0 PyTorch, pouze `numpy` + `libithaca_cb11`)

```python
import numpy as np
from ithaca import cb11 as native_cb11

# Ověření, že PyTorch není potřeba:
# import sys; assert "torch" not in sys.modules

# 1. SearchViewNet: automatické čtení out_dim a config z C11 ABI (bez hardcoded 192!)
with native_cb11.load_searchview("my_data/cb11bin/my_searchview.cb11bin", threads=4) as sv:
    print("out_dim:", sv.out_dim, "config:", sv.config)
    q_batch = {
        "vec": np.zeros((1, 4, 128), dtype=np.float32),
        "upos": np.ones((1, 4), dtype=np.int64),
        "drel": np.ones((1, 4), dtype=np.int64),
        "hole": np.zeros((1, 4), dtype=np.int64),
        "seg": np.zeros((1, 4), dtype=np.int64),
        "idf": np.ones((1, 4), dtype=np.float32),
        "mask": np.ones((1, 4), dtype=np.uint8),
    }
    q_emb = sv.encode_query(q_batch)  # shape: [1, sv.out_dim]

# 2. Kg2Net: zero-copy mmap + ověření SHA-256 + deterministický Executor
with native_cb11.Executor(threads=4) as ex:
    with native_cb11.load_reader("my_data/cb11bin/my_reader.cb11bin", executor=ex) as reader:
        # `kg2_batch` sestavíš např. přes `cb11.kg2.features.encode()` + `collate()` (čistý NumPy!)
        node_logits, none_logits = reader.predict(kg2_batch)

# 3. Extrakce odpovědního spanu v C++:
span_indices = native_cb11.extract_span(
    sent={"upos": upos, "dep": dep, "sub": sub, "head": head, "space_after": sp},
    hole=3,
    anchor_mask=anchor_mask,
)
```

### 7.2 Otevření v kontextu `cb11.yaml` přes `cb11.native`

```python
import cb11

with cb11.native.open_reader("my_data/cb11bin/my_reader.cb11bin", threads=4) as reader:
    print("Načteno přes cb11.native:", reader.config)
```

> [!WARNING]
> **Časté úskalí (Skrytý `import torch` v `Answerer` a `SearchView`):**
> Pokud použiješ `cb11.kg2.infer.Answerer` (`cb11/kg2/infer.py:102-104`) nebo `cb11.kg2.searchview.SearchView` (`cb11/kg2/searchview.py:263-276`), obě třídy při `__init__` **vždy** provedou `import torch` a `torch.load(.pt)` — dokonce i když máš v `cb11.yaml` nastaveno `core.backend: cpp`! Pro 100% zero-PyTorch produkci dnes musíš volat přímo `ithaca.cb11` + NumPy featurizaci (`cb11.kg2.features.encode` / `cb11.kg2.searchview.encode_question_tokens`).

---

## 8. Krok 7: Živé sledování telemetrie pipeline

**Stav:** Funguje základní Layer 0 sběrnice (`cb11.telemetry.bus`). Plné pipeline tracing API (`snapshot()`, `trace()`, `subscribe()`, SSE `/v1/metrics/stream` a C11 `cb11_metrics_snapshot()`) je zatím pouze ve specifikaci (`docs/CB11_TELEMETRY_SPEC.md`).

### Co funguje dnes (`cb11/telemetry/bus.py`)

```python
from cb11.telemetry import (
    emit_state,
    emit_event,
    get_recent_events,
    emit_system_load,
    flush_live_bus,
)

# Publikace stavu a události (O(1) v paměti, asynchronní zápis do cb11/web/live/*.json):
emit_state("my_pipeline", {"stage": "kg2_forward", "backend": "cpp", "latency_ms": 2.1})
emit_event("queries", {"q": "Kde přistálo Apollo 11?", "top_prob": 0.97})
emit_system_load({"active_requests": 1})

# Čtení posledních událostí z in-memory ring-bufferu:
for ev in get_recent_events(since_seq=0, limit=10):
    print(ev["seq"], ev["channel"], ev["payload"])

# Před ukončením skriptu/testu:
flush_live_bus()
```

> [!TIP]
> V unit testech nebo CI můžeš diskový zápis vypnout proměnnou prostředí `CB11_LIVE_BUS=0`.

---

## Chybějící komponenty a metody pro 100% nezávislost na výchozích datech (Gap Matrix)

Následující tabulka shrnuje všechny reálné blokátory zjištěné auditem kódu, které dnes brání juniorovi postavit 100% standalone systém bez ručních workaroundů nebo bez PyTorch:

| Priorita | Oblast | Chybějící komponenta / metoda | Přesný důkaz v kódu | Dopad na juniora |
| :-: | :--- | :--- | :--- | :--- |
| **P0** | Trénink `SearchViewNet` | Veřejná funkce a CLI `cb11.kg2.searchview.train_searchview(corpus_dirs, out_pt, ...)` | Chybí v celém `cb11/` i `scripts/` (existuje jen architektura `SearchViewNet` v `cb11/kg2/searchview.py:202`) | Junior nemůže natrénovat `SearchViewNet` na vlastních datech bez psaní vlastní kontrastivní trénovací smyčky. |
| **P0** | Trénink `Kg2Net` | Parametry `corpus_dirs`, `tutor_dir`, `qparses_dir` v `cb11.kg2.train.train()` | `cb11/kg2/train.py:812` natvrdo přepisuje `ACTIVE["corpus"] = CORPUS_R6 if corpus_name == "r6" else CORPUS`; ř. 155 a 249 napevno používají `paths.kg2(...)` | Nelze zavolat `train()` nad libovolným vlastním korpusem bez přepisování globálního `CB11_CONFIG` nebo monkey-patchingu. |
| **P0** | Zero-PyTorch inference v `cb11` | `.cb11bin`-only konstruktor pro `Answerer` a `SearchView` (bez `import torch`) | `cb11/kg2/infer.py:102-104` a `cb11/kg2/searchview.py:263-276` bezpodmínečně volají `import torch; torch.load(.pt)` | Plná `cb11` pipeline nejde nasadit bez nainstalovaného PyTorch ani při `core.backend: cpp` (čistě bez PyTorch běží jen nízkoúrovňové `ithaca.cb11`). |
| **P1** | Živá telemetrie (v1.0) | `cb11.telemetry.snapshot()`, `trace()`, `subscribe()`, `stream_events()`, `/v1/metrics/{snapshot,stream}` + C11 `cb11_metrics_snapshot()` | V `cb11/telemetry/` existuje jen `bus.py`; specifikace `CB11_TELEMETRY_SPEC.md` (Fáze T1–T3) není implementována | Nelze měřit 10-fázový pipeline graf dotazu ani číst kumulativní C++ čítače a `verify_parity` v živém GUI/CLI. |
| **P1** | Nový jazyk (3.+ jazyk) | Odstranění hardcoded `if lang == "cs" ... else ...` + generátor `cb11.dna.init_language(lang)` | `cb11/kg2/train.py:733`, `cb11/sdk/ud.py:157`, `cb11/solvers/ast_nn.py:451`, `cb11/dialog/handlers/*.py`, `cb11/tui/app.py` | Přidání `de` nebo `sk` funguje v jádru UD/DNA, ale dialogové handlery a TUI tiše padají do anglických řetězců/portů. |
| **P1** | Vlastní `dna` root & `paths` | Dynamické čtení `paths.dir("dna")` místo import-time konstant a `ROOT / "cb11" / "dna"` | `cb11/sdk/ud.py:18` (`DNA_ROOT`), `cb11/knowledge/graph.py:25`, `cb11/solvers/ast_nn.py:891`, `cb11/telemetry/bus.py:223` | `cb11.paths.use_config()` po importu nefunguje spolehlivě a `relations.json` se bere vždy z repozitáře `cb11`. |
| **P1** | Synchronizace `blocks -> DiskIndex` | `cb11.blocks.put(..., sync_index=True)` nebo fasáda `cb11.index.sync(data_dir)` | `cb11/blocks.py:153-283` zapisuje jen `blocks/*.json` + `index.json`, nevolá `cb11.sdk.textindex` | Nově vložené bloky přes `cb11.blocks.put()` nejsou automaticky viditelné v `DiskIndex` pro `kg2` vyhledávání. |
| **P2** | Programová editace DNA/relací | `cb11.dna.add_relation()`, `add_word_bridge()`, `add_rule()` + hlubší validace schématu `relations.json` | `cb11/dna/__init__.py` nabízí jen read/validate/reload (`relations.json` kontroluje pouze `isinstance(data, dict)`) | Úprava relací a mostů vyžaduje ruční editaci JSON bez typové ochrany. |
| **P2** | Pluggable Python Storage | Python abstrakce `BlockStoragePort` (např. SQLite / InMemory) v `cb11/kg/store.py` | `cb11/kg/store.py` a `cb11/blocks.py` pracují výhradně se soubory na disku (na rozdíl od C++ `IndexStoragePort`) | Vlastní databázové úložiště v Pythonu vyžaduje vlastní obal mimo `cb11.blocks`. |
| **P2** | Vysokoúrovňový ingest z CoNLL-U | `cb11.blocks.import_conllu(path, data_dir=...)` | Existuje jen nízkoúrovňové `parse_conllu()` v `cb11/sdk/udpipe.py:63` | Junior musí ručně lepit čtení CoNLL-U souborů s `cb11.blocks.put()`. |

---

## Troubleshooting (Řešení nejčastějších chyb)

| Chyba | Příčina | Řešení |
| :--- | :--- | :--- |
| `RuntimeError: Native library libithaca_cb11 is not available` | Knihovna nebyla zkompilována s `-DITHACA_LIB_WITH_CB11=ON` nebo není v cestě | Sestav přes `cmake --build ../ithaca-lib/build --target ithaca_cb11` nebo nastav `CB11_LIBRARY=/cesta/k/libithaca_cb11.dylib`. |
| `RuntimeError: Native .cb11bin for ... is missing or older than .pt` | `strict_native=True` (nebo `backend="cpp"`) odmítá tichý fallback na PyTorch | Exportuj čerstvé váhy: `python -c "import cb11; cb11.datasets.export_weights('model.pt', 'model.cb11bin')"` |
| `ValueError: SearchViewNet out_dim mismatch` | Předal jsi explicitní `out_dim`, který neodpovídá hlavičce `.cb11bin` | Vynech `out_dim` (nebo předej `out_dim=None`) — `ithaca.cb11` si jej přečte automaticky přes `cb11_svnet_out_dim()`. |
| `RuntimeError: Cannot parse block ... UDPipe/oracle is unavailable` | Voláš `cb11.blocks.put()` bez `parse=...` a lokální UDPipe neběží | Předej předparsovaný seznam `parse=list(parse_conllu(...))` (100% offline) nebo spusť `./udpipe2-run.sh start`. |
| `ValueError: Invalid world identifier` | Název světa neodpovídá `security.world_pattern` | Použij znaky `[A-Za-z0-9_.:-]`, např. `reality`, `work:projekt1`, `fiction:duna`. |
| Změny v `cb11/dna/<lang>/*.json` se neprojevily | Stará data zůstala v `@lru_cache` v `cb11.sdk.ud` | Zavolej `cb11.dna.reload()` a poté `cb11.dna.validate("<lang>")`. |
| `ValueError: Kg2Net handle is closed` | Volání modelu mimo `with ... as ...:` blok nebo po `.close()` | Drž všechna volání `predict()` / `encode_query()` uvnitř kontextového manažeru `with`. |
