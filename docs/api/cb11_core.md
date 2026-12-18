# `ithaca::cb11_*` – modulární neuro-symbolické jádro CB11

Cíle CMake `ithaca::cb11_ports`, `ithaca::cb11_blas`, `ithaca::cb11_weights`, `ithaca::cb11_conllu`, `ithaca::cb11_graph`, `ithaca::cb11_net_kg2`, `ithaca::cb11_net_sv`, `ithaca::cb11_runtime` a sdílená knihovna `ithaca::cb11_shared` (`libithaca_cb11.{dylib,so,dll}`). Staví se pouze s `ITHACA_LIB_WITH_CB11=ON` (výchozí `OFF`).

Architektonický přehled a návod k portům a adaptérům je v [cb11/design.md](../cb11/design.md).

## Přehled fragmentů

| Cíl CMake | Vrstva | Hlavička | Účel | I/O / vlákna |
|---|---|---|---|---|
| `ithaca::cb11_ports` | L0 | `ithaca/cb11/ports/*.h` | Rozhraní `BlasPort`, `WeightStorePort`, `IndexStoragePort`, `ExecutorPort` | ne / ne |
| `ithaca::cb11_blas` | L1 | `ithaca/cb11/blas.h` | `AccelerateBlas`, `RefC11Blas`, `linear`, `layerNorm`, přesné `geluInplace`, `softmaxRowsInplace`, `l2NormalizeRowsInplace`, `crc32` | ne / ne |
| `ithaca::cb11_weights` | L1 | `ithaca/cb11/weights.h` | Zero-copy parser 64B-zarovnaného `.cb11bin` + vestavěné ověření `sha256` | ne / ne |
| `ithaca::cb11_conllu` | L1 | `ithaca/cb11/conllu.h` | Zero-copy parser CoNLL-U (`parseConllu`) | ne / ne |
| `ithaca::cb11_graph` | L2 | `ithaca/cb11/graph.h` | `SentGraph` (CSR děti, `depth`, `computeRel()`), `extractSpan()`, `renderSpan()` | ne / ne |
| `ithaca::cb11_net_kg2` | L3 | `ithaca/cb11/net_kg2.h` | Čistá C++20 inference `Kg2Net` (`TreeLayer`, `CrossLayer`, hlavy `score`/`none`) | ne / jen přes `ExecutorPort` |
| `ithaca::cb11_net_sv` | L3 | `ithaca/cb11/net_sv.h` | Čistá C++20 inference `SearchViewNet` (`encodeQ`, `encodeS`, `AspectPool`) | ne / jen přes `ExecutorPort` |
| `ithaca::cb11_runtime` | L4/L5 | `ithaca/cb11/runtime.h` | `MmapWeightStore`, `MemoryWeightStore`, `MemoryIndexStorage`, `InlineExecutor`, `ThreadPoolExecutor` | ano / ano |
| `ithaca::cb11_shared` | L6 | `ithaca/cb11/cb11_c.h` | Ploché C11 ABI (`cb11_*`, `CB11_ABI_VERSION = 1`) pro Python `ctypes`/`cffi` | přes `cb11_runtime` |

## Chyby a vlákna

- Všechny C++ fragmenty používají `ithaca::Result<T>` a `ithaca::Status` (žádné výjimky).
- Ploché C11 API vrací `cb11_status_t` a detail chyby ukládá do thread-local bufferu (`cb11_last_error()`).
- Modely `Kg2Net` a `SearchViewNet` jsou po vytvoření nemodifikovatelné (`const`) a bezpečné pro souběžné čtení z více vláken.

## Připojení z C++ aplikace

```cmake
set(ITHACA_LIB_WITH_CB11 ON)
add_subdirectory(path/to/ithaca-lib ithaca-lib-build EXCLUDE_FROM_ALL)
target_link_libraries(moje-app PRIVATE ithaca::cb11_runtime)
```

## Použití z Pythonu (`ithaca.cb11` / `ctypes`)

Python balíček `ithaca-cb11` je definován v `python/pyproject.toml` a lze jej nainstalovat v editable režimu:

```bash
pip install --no-deps -e python/
```

Sdílená knihovna `build/cb11/libithaca_cb11.{dylib,so}` exportuje výhradně symboly `cb11_*`, včetně introspekčních funkcí `cb11_svnet_out_dim`, `cb11_kg2net_config_json`, `cb11_svnet_config_json` a lock-free telemetrie:

- `cb11_metrics_snapshot(cb11_metrics_snapshot_t* out)` — RT-safe snímek kumulativních atomických čítačů pro fragmenty `kg2net`, `svnet_q`, `svnet_s` a `span` (`calls`, `errors`, `total_ns`, `max_ns`, `active_now`, `active_threads`, `uptime_ns`, `last_fragment_id`).
- `cb11_metrics_reset(void)` — vynulování kumulativních čítačů pro testy a benchmarky.
- `cb11_set_trace_callback(cb11_trace_fn fn, void* user_data)` — volitelný callback pro `begin`/`end` události (`fn == NULL` → nulová režie, jediný relaxed atomic load).
- V Pythonu vystaveno přes `Cb11Library.metrics()` / `Cb11Library.reset_metrics()` i top-level `ithaca.cb11.metrics()` / `ithaca.cb11.reset_metrics()`.

Priorita vyhledávání knihovny v `ithaca.cb11.discover_library`:
1. `explicit_path` (bez tichého fallbacku, pokud neexistuje),
2. `CB11_LIBRARY`,
3. `CB11_CORE_LIB_PATH`,
4. `build/cb11`, `build/lib`, `build`.

V repozitáři `cb11` na `ithaca.cb11` deleguje tenký shim `cb11/_native/c_api.py` a vysokoúrovňová fasáda `cb11.native` (přepínač `CB11_CORE_BACKEND=cpp` nebo `core.backend: cpp` v `cb11.yaml`).
