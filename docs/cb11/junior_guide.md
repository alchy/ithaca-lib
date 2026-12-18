# Průvodce pro junior vývojáře: Vlastní standalone systém nad CB11 & `ithaca.cb11`

> [!NOTE]
> Tento průvodce tě krok za krokem provede stavbou **vlastního neuro-symbolického systému na vlastních datech** pomocí knihoven `ithaca.cb11` (nativní C++20/C11 jádro v `ithaca-lib`) a `cb11` (vysokoúrovňové Python fasády).
> Současně otevřeně uvádí, **co už funguje ihned out-of-the-box** a **kde dnes stále existují mezery nebo skrytá vazba na výchozí datasety CB11** (viz sekce [Gap Matrix](#chybějící-komponenty-a-metody-pro-100-nezávislost-na-výchozích-datech-gap-matrix)).

**Celkové skóre připravenosti pro 100% standalone systém na vlastních datech (dnes): `8.5 / 10`**

---

## 0. Architektura v kostce a celkový workflow

Systém tvoří dvě čistě oddělené vrstvy:

1. **Nativní jádro `ithaca.cb11`** (`ithaca-lib/python/` + `libithaca_cb11.{dylib,so,dll}`):
   - Závisí **pouze na `stdlib` + `numpy`** (nulová závislost na PyTorch za běhu!).
   - Poskytuje `load_reader()`, `load_searchview()`, `extract_span()`, `Executor` a `info()`.
2. **Vysokoúrovňové Python fasády `cb11`** (`cb11/`):
   - Líné top-level moduly (`cb11/__init__.py`): `cb11.blocks`, `cb11.dna`, `cb11.datasets`, `cb11.engine` (`cb11.Engine`, `cb11.open_engine`, `cb11.ask`), `cb11.train`, `cb11.native`, `cb11.telemetry`.

```mermaid
flowchart TD
    RAW["1. Vlastní syrový text (.txt / .conllu)"] --> INGEST["2. Offline ingest & bloky<br/>cb11.blocks.import_conllu() / put()"]
    INGEST --> IDX["Synchronizace DiskIndex<br/>cb11.blocks.sync_index()"]
    DNA["4-5. Jazyková DNA & Relace<br/>cb11.dna.init_language() / validate()"] --> INGEST
    DNA --> TRAIN["3. Trénink & Fine-Tuning (.pt + .cb11bin)<br/>cb11.train.train_reader() / train_searchview()"]
    INGEST --> TRAIN
    TRAIN --> ENGINE["6. Vysokoúrovňové dotazy & Nativní C++<br/>cb11.open_engine() / ithaca.cb11.load_reader()"]
    IDX --> ENGINE
    ENGINE --> TEL["7. Live Telemetrie<br/>cb11.telemetry.snapshot() / ithaca.cb11.metrics()"]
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

# Instalace Python balíčků ithaca-cb11 (pouze numpy, bez PyTorch) a cb11 (editable):
pip install --no-deps -e /Users/j/Projects/ithaca-lib/python
pip install --no-deps -e /Users/j/Projects/cb11
```

Ověření v Pythonu:

```python
from ithaca import cb11 as native_cb11

print(native_cb11.info())
# {'abi_version': 1, 'blas': 'accelerate', 'library': '.../libithaca_cb11.dylib',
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
    # Volitelně vlastní DNA adresář (např. pro nový jazyk `de` z Kroku 5):
    # dna: /abs/path/to/my_data/dna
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
# text = Apollo 11 přistálo na Měsíci v roce 1969.
1\tApollo\tApollo\tPROPN\t_\tCase=Nom|Gender=Neut|Number=Sing\t3\tnsubj\t_\t_
2\t11\t11\tNUM\t_\tNumForm=Digit\t1\tnummod\t_\t_
3\tpřistálo\tpřistát\tVERB\t_\tGender=Neut|Number=Sing|Tense=Past\t0\troot\t_\t_
4\tna\tna\tADP\t_\tCase=Loc\t5\tcase\t_\t_
5\tMěsíci\tMěsíc\tPROPN\t_\tCase=Loc|Gender=Masc|Number=Sing\t3\tobl\t_\t_
6\tv\tv\tADP\t_\tCase=Loc\t7\tcase\t_\t_
7\troce\trok\tNOUN\t_\tCase=Loc|Gender=Masc|Number=Sing\t3\tobl\t_\t_
8\t1969\t1969\tNUM\t_\tNumForm=Digit\t7\tnummod\t_\tSpaceAfter=No
9\t.\t.\tPUNCT\t_\t_\t3\tpunct\t_\t_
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

## 3. Krok 2: Vlastní znalostní bloky, CoNLL-U ingest, `DiskIndex` a `cb11.open_engine`

**Stav:** Funguje 100% standalone nad vlastním `data_dir` (offline CoNLL-U ingest, CRUD bloků, synchronizace `DiskIndex` i vysokoúrovňové dotazování přes `cb11.open_engine` / `cb11.ask`).

### 3.1 Jednořádkový offline CoNLL-U ingest a synchronizace indexu (`cb11.blocks`)

```python
from pathlib import Path
import cb11

MY_KG = Path("my_data/kg")

# 1. Přímý 100% offline ingest z CoNLL-U řetězce nebo .conllu souboru (bez UDPipe):
rec = cb11.blocks.import_conllu(
    conllu_text,                 # nebo Path("my_data/apollo.conllu")
    title="Apollo 11",
    lang="cs",
    world="reality",             # povolený formát: reality | work:<slug> | fiction:<slug>
    source="user:conllu",
    data_dir=MY_KG,
)
print("Uloženo:", rec.stem, rec.path, rec.n_sentences, rec.n_statements)

# 2. Alternativně ruční vložení předparsovaných vět (cb11.blocks.put automaticky zapíše i parses.json):
# rec = cb11.blocks.put(title="Apollo 11", text="...", lang="cs", parse=list(parses), data_dir=MY_KG)

# 3. Výpis, čtení, validace a synchronizace DiskIndex nad vlastním data_dir:
print(cb11.blocks.list("cs", world="reality", data_dir=MY_KG))
detail = cb11.blocks.get(rec.stem, lang="cs", data_dir=MY_KG)
report = cb11.blocks.validate("cs", data_dir=MY_KG)
assert report.ok, report.issues

sync = cb11.blocks.sync_index("cs", data_dir=MY_KG)
print("DiskIndex připraven:", sync["index_dir"], "vět:", sync["sentences"])
```

### 3.2 Vysokoúrovňový standalone engine (`cb11.open_engine` / `cb11.Engine` / `cb11.ask`)

Fasáda `cb11.Engine` má ergonomii po vzoru `requests.Session` a při předání `data_dir` pracuje **100% izolovaně bez načítání výchozích datasetů CB11**:

```python
from pathlib import Path
import cb11

MY_KG = Path("my_data/kg")

with cb11.open_engine(lang="cs", data_dir=MY_KG, world="reality") as eng:
    eng.import_conllu(conllu_text, title="Apollo 11")
    res = eng.ask("Kdy přistálo Apollo 11 na Měsíci?")
    print("Odpověď:", res.answer)
    print("Jistota:", res.confidence, "Zdroj:", res.source, "Trace:", res.trace_id)

# Dotaz nad izolovaným světem (např. `world="work:orion"`):
# res_w = eng.ask("Kde leží Kvantová stanice?", world="work:orion")

# Nebo jednorázové volání bez ručního kontextu:
one = cb11.ask("Kdy přistálo Apollo 11 na Měsíci?", lang="cs", data_dir=MY_KG, world="reality")
print(one.text)
```

> [!TIP]
> Když předáš `model="my_data/models/my_reader.pt"` do `cb11.open_engine(..., data_dir=MY_KG, model=...)`, použije se tvůj natrénovaný `Kg2Net`. Bez `model` běží engine v symbolickém režimu bez vah (`baseline`). Parametr `world=` (výchozí `"reality"`) izoluje dotaz na konkrétní svět (`open_engine(..., world="work:orion")` nebo per-dotaz `eng.ask(..., world="work:orion")`). Pokud neběží lokální UDPipe, můžeš předat předparsovaný dotaz přes `eng.ask(..., parse=q_parse)` nebo se spolehnout na vestavěný offline fallback parser.

### 3.3 Vlastní úložiště v C++ (`ithaca::cb11::IndexStoragePort` & `WeightStorePort`)

V C++ jádru `ithaca-lib` můžeš bez zásahu do L1–L3 vyměnit úložiště indexu nebo vah (např. za SQLite, LMDB nebo šifrovaný VFS) zděděním portů v `include/ithaca/cb11/ports/`:
- `IndexStoragePort` (`index_storage_port.h`) — stačí implementovat `backendName`, `get`, `put`, `remove`, `count`, `sync`.
- `WeightStorePort` (`weight_store_port.h`) — vlastní načítání `.cb11bin` bufferů místo `MmapWeightStore`.

V Python vrstvě `cb11/kg/store.py` zatím ekvivalentní abstraktní `StoragePort` chybí — vše je vázáno na JSON soubory na disku.

---

## 4. Krok 3: Trénink & Fine-Tuning `Kg2Net` a `SearchViewNet` na vlastních datech (`cb11.train`)

**Stav:**
- Standalone trénink & fine-tuning `Kg2Net`: **Funguje ihned (`cb11.train.train_reader`)**.
- Standalone trénink & fine-tuning `SearchViewNet` (InfoNCE): **Funguje ihned (`cb11.train.train_searchview`)**.
- Export `.pt -> .cb11bin` + SHA-256 verifikace: **Automaticky součástí `train_reader` / `train_searchview` i samostatně přes `cb11.datasets.export_weights`**.

### 4.1 Trénink od nuly i fine-tuning `Kg2Net` + přímý export `.cb11bin`

```python
from pathlib import Path
import cb11

MY_KG = Path("my_data/kg")

# 1. Trénink Kg2Net od nuly čistě nad vlastním data_dir (bez UDPipe, bez výchozího korpusu):
rep = cb11.train.train_reader(
    corpus_dirs=[MY_KG],                         # přijme <dir> i <dir>/<lang>
    out_pt="my_data/models/my_reader.pt",
    lang="cs",
    out_cb11bin="my_data/cb11bin/my_reader.cb11bin",
    epochs=4,
    lr=1e-3,
    seed=42,
)
print(rep)  # TrainReport(model_kind='kg2', examples=..., final_loss=..., ...)

# 2. Fine-tuning existujícího checkpointu na nová doménová data:
rep_ft = cb11.train.train_reader(
    corpus_dirs=[MY_KG],
    out_pt="my_data/models/my_reader_ft.pt",
    lang="cs",
    out_cb11bin="my_data/cb11bin/my_reader_ft.cb11bin",
    epochs=2,
    lr=5e-4,
    init_from="my_data/models/my_reader.pt",
)
```

### 4.2 Trénink & fine-tuning `SearchViewNet` (InfoNCE) + export `.cb11bin`

```python
import cb11

sv_rep = cb11.train.train_searchview(
    corpus_dirs=["my_data/kg"],
    out_pt="my_data/models/my_searchview.pt",
    lang="cs",
    out_cb11bin="my_data/cb11bin/my_searchview.cb11bin",
    epochs=4,
    lr=1e-3,
    seed=42,
    init_from=None,  # nebo cesta k předchozímu .pt pro fine-tuning
)
print("SearchView loss:", sv_rep.final_loss, "bin:", sv_rep.out_cb11bin)
```

### 4.3 Registrace datasetu a samostatný export `.pt -> .cb11bin`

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

### Rychlé vygenerování kostry nového jazyka (`cb11.dna.init_language`)

```python
from pathlib import Path
import cb11

# Vygeneruje validní kostru pro 'de' (včetně ud/roles.json a ud/genes.json v prázdném rootu):
dna_root = Path("my_data/dna")
lang_dir = cb11.dna.init_language("de", root=dna_root, base_lang="en")
print("Vytvořeno:", lang_dir)

# Okamžitá validace schématu (vrací ok=True):
rep = cb11.dna.validate("de", root=dna_root)
assert rep.ok, rep.issues
```

Po vygenerování kostry aktivuj vlastní DNA adresář v `my_project.yaml` přes `paths.dirs.dna: /abs/path/to/my_data/dna` (nastav `CB11_CONFIG` před prvním `import cb11`), uprav tázací slova v `grammar.json`, jednotky/mosty v `lexicon.json`, hlášky v `utterances.json` a zaregistruj UDPipe model v `cb11.yaml` pod `services.udpipe.<lang>`.

> [!CAUTION]
> **Zbývající úskalí pro 3. jazyk (např. `de` / `sk`):**
> - V `cb11/dialog/handlers/` (`infobox.py`, `multi_entity.py`, `relations.py`, `fallbacks.py`, `synthesis.py`), `cb11/tui/app.py` a `cb11/solvers/ast_nn.py:451` zůstávají binární větve `if lang == "cs" ... else ...` (pro `de`/`sk` tiše spadnou do anglických řetězců).
> - `cb11/sdk/ud.py:157` (`router_shape(langs=("en", "cs"))`) má výchozí jazyky nastavené na `("en", "cs")`.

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

## 8. Krok 7: Živé sledování telemetrie pipeline (`cb11.telemetry` & `ithaca.cb11.metrics`)

**Stav:** Plné strukturované telemetrické API funguje v obou vrstvách — Python Layer 0 (`cb11.telemetry.{snapshot,trace,stage,subscribe,stream_events}`) i nativní lock-free C11 čítače (`ithaca.cb11.metrics()`).

### 8.1 Strukturovaný tracing dotazu a snapshot metrik (`cb11.telemetry`)

```python
import cb11
from ithaca import cb11 as native_cb11

# 1. Tracing vlastních fází pipeline (funguje jak `cb11.telemetry.stage(...)`, tak `tr.stage(...)`):
with cb11.telemetry.trace() as tr:
    with tr.stage("kg2_forward", backend="cpp", active_component="ithaca::cb11_net_kg2", n_candidates=12):
        pass
print("Trace ID:", tr.request_id, "Trvání (ms):", tr.duration_ms)

# 2. Kompletní snapshot telemetrie (Python pipeline + C++ backend + posledních N dotazů):
snap = cb11.telemetry.snapshot()
print("Recent requests:", len(snap.get("requests", [])))

# 3. Lock-free nativní C11 čítače z libithaca_cb11:
c_metrics = native_cb11.metrics()
print("C++ metrics:", c_metrics)

# 4. In-memory odběr událostí z TelemetryHub (funguje i při CB11_LIVE_BUS=0):
with cb11.telemetry.subscribe(lambda eid, ev_type, payload: print(eid, ev_type, payload)):
    with cb11.telemetry.trace() as tr2:
        with tr2.stage("udpipe_parse", active_component="udpipe.cs"):
            pass

# 5. Volitelný diskový live-bus do `cb11/web/live/*.json` (vypínatelný přes CB11_LIVE_BUS=0):
cb11.telemetry.emit_event("queries", {"q": "Kdy přistálo Apollo 11 na Měsíci?", "top_prob": 0.97})
cb11.telemetry.flush_live_bus()
```

> [!TIP]
> V unit testech nebo CI můžeš **diskový** zápis live-busu (`emit_event` / `emit_state` do `LIVE_DIR`) vypnout proměnnou prostředí `CB11_LIVE_BUS=0` — in-memory `cb11.telemetry.subscribe()`, `trace()`, `stage()` a `snapshot()` fungují nezávisle i při `CB11_LIVE_BUS=0`. Pro čistý stav mezi testy zavolej `cb11.telemetry.reset()` a `native_cb11.reset_metrics()`.

---

## Chybějící komponenty a metody pro 100% nezávislost na výchozích datech (Gap Matrix)

Následující tabulka poctivě shrnuje aktuální stav původních blokátorů i zbývajících mezer:

| Priorita | Oblast | Stav / komponenta | Poznámka / důkaz v kódu |
| :-: | :--- | :--- | :--- |
| ~~**P0**~~ | Trénink `SearchViewNet` | **VYŘEŠENO** (`cb11.train.train_searchview`) | Plný InfoNCE trénink (od nuly i fine-tuning přes `init_from`) + SHA-256 export `.cb11bin` v `cb11/train.py`. |
| ~~**P0**~~ | Trénink `Kg2Net` na vlastních datech | **VYŘEŠENO** (`cb11.train.train_reader`) | Standalone i fine-tuning trenér čistě nad `corpus_dirs` + export `.cb11bin` v `cb11/train.py`. |
| ~~**P1**~~ | Živá telemetrie (v1.0) | **VYŘEŠENO** (`cb11.telemetry` + `ithaca.cb11.metrics`) | `snapshot()`, `trace()`, `stage()`, `subscribe()`, `stream_events()` v `cb11/telemetry/metrics.py` + C11 `metrics()`. |
| ~~**P1**~~ | Synchronizace `blocks -> DiskIndex` | **VYŘEŠENO** (`cb11.blocks.sync_index`) | Standalone synchronizace `DiskIndex` nad libovolným `data_dir` v `cb11/blocks.py`. |
| ~~**P2**~~ | Vysokoúrovňový CoNLL-U ingest & Engine | **VYŘEŠENO** (`cb11.blocks.import_conllu`, `cb11.open_engine`, `cb11.ask`) | Offline CoNLL-U ingest + `requests.Session`-like `cb11.Engine` nad vlastním `data_dir`. |
| ~~**P1**~~ | Generátor kostry nového jazyka | **VYŘEŠENO** (`cb11.dna.init_language`) | Layer 0 generátor validní DNA kostry pro libovolný nový jazyk (`de`, `sk`, ...) v `cb11/dna/__init__.py`. |
| **P1** | Zero-PyTorch inference v `cb11.kg2` | **OTEVŘENO:** `.cb11bin`-only konstruktor pro `Answerer` a `SearchView` | `cb11/kg2/infer.py` a `cb11/kg2/searchview.py` při načítání `.pt` stále volají `import torch` (čistě bez PyTorch běží přímé `ithaca.cb11`). |
| **P1** | Nový jazyk v dialogu & `paths` | **OTEVŘENO:** Odstranění `if lang == "cs"` v dialogu a import-time `DNA_ROOT` | `cb11/dialog/handlers/*.py`, `cb11/tui/app.py`, `cb11/sdk/ud.py:18`, `cb11/knowledge/graph.py:25`. |
| **P2** | Programová editace DNA/relací | **OTEVŘENO:** `cb11.dna.add_relation()`, `add_word_bridge()`, `add_rule()` | Úprava relací a mostů zatím vyžaduje editaci JSON + `cb11.dna.reload()` + `validate()`. |
| **P2** | Pluggable Python Storage | **OTEVŘENO:** Python abstrakce `BlockStoragePort` (SQLite / InMemory) | `cb11/kg/store.py` a `cb11/blocks.py` pracují se soubory na disku (na rozdíl od C++ `IndexStoragePort`). |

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
