# Modulární neuro-symbolické jádro CB11 (`ITHACA_LIB_WITH_CB11=ON`)

Návrh nativního C++20/C11 jádra CB11 v `ithaca-lib`, rozděleného na malé nezávislé fragmenty podle pravidla **Ports & Adapters** (Hexagonal Architecture). Vychází ze stejného vzoru jako protokol [`ap`](../ap/design.md): volitelná CMake volba (výchozí `OFF`), čisté vrstvy bez I/O, striktní vrstvení v `docs/layers.json` a plochá sdílená knihovna `libithaca_cb11.{dylib,so,dll}` pro Python (`ctypes`/`cffi`) i C++ aplikace.

## 1. Proč fragmenty místo monolitu

- **Srozumitelnost pro junior vývojáře**: každý fragment má jeden jasný účel (100–350 řádků) a hlavičku s `@component` / `@purpose` / `@depends` / `@thread`.
- **Nulová závislost na PyTorch / LibTorch**: inference sítí `Kg2Net` a `SearchViewNet` běží čistě nad `BlasPort` (na macOS Apple Accelerate, jinak přenositelná C11 reference) a 64B-zarovnanými váhami `.cb11bin`.
- **Vyměnitelné úložiště a exekuce**: jádro L1–L3 nikdy nevolá `open()`, `mmap()` ani nevytváří vlákna. Vše jde přes porty v `include/ithaca/cb11/ports/`.

## 2. Vrstvy a závislosti

```mermaid
flowchart TD
    L6["L6: cb11_c (libithaca_cb11.{dylib,so})"] --> L5["L4/L5: cb11_runtime (MmapWeightStore, MemoryIndexStorage, ThreadPoolExecutor)"]
    L5 --> KG2["L3: cb11_net_kg2 (Kg2Net)"]
    L5 --> SV["L3: cb11_net_sv (SearchViewNet)"]
    L5 --> GR["L2: cb11_graph (SentGraph, rel, span)"]
    KG2 --> BLAS["L1: cb11_blas (Accelerate / RefC11)"]
    KG2 --> W["L1: cb11_weights (.cb11bin + SHA-256)"]
    SV --> BLAS
    SV --> W
    GR --> CON["L1: cb11_conllu (CoNLL-U parser)"]
    BLAS --> PORTS["L0: cb11_ports (BlasPort, WeightStorePort, IndexStoragePort, ExecutorPort)"]
    W --> PORTS
    PORTS --> CORE["ithaca::core (Result, Status, ErrorCode)"]
```

## 3. Porty a jak napsat vlastní adaptér (např. SQLite nebo VFS)

| Port (`include/ithaca/cb11/ports/`) | Dodané adaptéry v `cb11_runtime` / `cb11_blas` | Co lze vyměnit bez zásahu do jádra |
|---|---|---|
| `BlasPort` (`blas_port.h`) | `AccelerateBlas` (macOS), `RefC11Blas` | OpenBLAS, BLIS, MKL nebo testovací mock |
| `WeightStorePort` (`weight_store_port.h`) | `MmapWeightStore`, `MemoryWeightStore` | SQLite BLOB, šifrovaný VFS, síťová cache |
| `IndexStoragePort` (`index_storage_port.h`) | `MemoryIndexStorage` | SQLite, LMDB, plochý mmap soubor |
| `ExecutorPort` (`executor_port.h`) | `InlineExecutor`, `ThreadPoolExecutor` | vlastní thread-pool aplikace nebo GPU fronta |

### Příklad pro juniora: výměna úložiště indexu

Stačí zdědit `ithaca::cb11::IndexStoragePort` a implementovat 5 metod (`backendName`, `get`, `put`, `remove`, `count`, `sync`). Žádný fragment v L1–L3 se nemusí měnit ani překompilovávat.

## 4. Sestavení a testy

```bash
./ithaca-lib-run.sh test \
  -DITHACA_LIB_WITH_CB11=ON \
  -DITHACA_LIB_WITH_GUI=OFF -DITHACA_LIB_WITH_AUDIO=OFF \
  -DITHACA_LIB_WITH_MIDI=OFF -DITHACA_LIB_WITH_VIEW3D=OFF
```

Výsledná sdílená knihovna pro Python (`ithaca.cb11`) leží v `build/cb11/libithaca_cb11.{dylib,so}`.

### Instalace Python balíčku `ithaca-cb11`

```bash
pip install --no-deps -e python/
```

Vyhledávání sdílené knihovny (`ithaca.cb11.discover_library`) dodržuje prioritu:
1. `explicit_path` (pokud je předána — bez tichého fallbacku),
2. proměnná prostředí `CB11_LIBRARY`,
3. proměnná prostředí `CB11_CORE_LIB_PATH`,
4. standardní build adresáře `build/cb11`, `build/lib`, `build`.

### Introspekce C11 ABI (`cb11_c.h`)

Kromě životního cyklu `cb11_exec_*`, `cb11_kg2net_*`, `cb11_svnet_*` a `cb11_extract_span` poskytuje ABI také aditivní introspekční funkce (null-safe):
- `cb11_svnet_out_dim(net)` — vrací `outDim` načteného modelu `SearchViewNet` (`0` pro `nullptr`),
- `cb11_kg2net_config_json(net)` — vrací NUL-terminovaný JSON konfigurace z hlavičky `.cb11bin` (`""` pro `nullptr`),
- `cb11_svnet_config_json(net)` — vrací NUL-terminovaný JSON konfigurace z hlavičky `.cb11bin` (`""` pro `nullptr`).

## 5. Kontrakt kvality (0 % ztráta kvality)

- Zlaté vektory leží v `tests/fixtures/cb11/` (`span_golden.json`, `kg2net_golden.npz`, `svnet_golden.npz`).
- Diskrétní výstupy (`depth`, `rel()`, `span()`) musí být **bit-exact**.
- Výstupy FP32 sítí `Kg2Net` a `SearchViewNet` musí splnit **`max |Δ| < 1e-6`** vůči referenčnímu PyTorch modelu.
