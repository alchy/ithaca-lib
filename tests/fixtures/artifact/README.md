# Společné testovací soubory artefaktů

Malá sada normalizovaných souborů, kterou čte a píše **C++ i Python**. Hlídá, že obě implementace
formátu ([`docs/protocols/artifact-header.md`](../../../docs/protocols/artifact-header.md)) dávají
stejné bajty.

| Složka | Kdo ji zapsal | Čím |
|---|---|---|
| `cpp/` | C++ (`ithaca::artifact::write`) | `tests/artifact/fixture_set.h`, program `ithaca_make_artifact_fixtures` |
| `python/` | Python (`ithaca_artifact.write`) | `python/tests/fixture_set.py`, skript `python/tests/make_fixtures.py` |

Obě složky jsou **bajt po bajtu stejné** – hlavičky i přílohy. Čas zápisu je v hlavičkách přepsaný na
pevný (`2026-12-06T12:00:00Z`; do otisku nevstupuje) a `producer.lib` je `fixture`, aby se soubory
neměnily s verzí knihovny.

## Obsah sady

| Artefakt | Stav | Co pokrývá |
|---|---|---|
| `scalars.artifact.json` | final | jen hlavička: řetězce s diakritikou, řídicími znaky a emoji, celá čísla na hranicích 64 bitů, desetinná čísla všech tvarů kanonického zápisu (`1e+15`, `1e-05`, `5e-324`, `-0.0` …), řazení klíčů podle bajtů UTF-8 |
| `arrays.artifact.json` + `all` | draft | pole všech deseti typů prvků (včetně NaN, nekonečna a krajních hodnot), prázdné pole `0 × 3`, skalár, čísla mimo pole na hranicích šířek MessagePacku, `float 32` × `float 64`, řetězce 0 / 31 / 32 / 255 / 256 bajtů, binární blok mimo pole, seznam a mapa se 16 prvky |
| `multi.artifact.json` + 4 přílohy | final, revize 3 | více příloh (binární JSON i holý soubor); `mesh` se stejným klíčem obsahu a `preview` se stejným obsahem zůstávají z revize 1, `notes` z revize 2, `weights` z revize 3; ve složce leží i příloha předchozí revize (`multi.r2.weights.msgpack`), kterou úklid nechává |
| `derived.artifact.json` + `result` | draft | vstupy s revizí a otiskem (`arrays`, `multi`) – aktuálnost `Fresh` |

## Kdo sadu používá

- `test_artifact_fixtures` (C++): přečte a zkontroluje obě sady, porovná je bajt po bajtu a ověří, že
  sada `cpp/` odpovídá tomu, co knihovna zapíše dnes (zapisuje do dočasné složky).
- `test_artifact_python` (`python/tests/test_fixtures.py`): totéž z druhé strany – Python čte sadu
  `cpp/`, ověří, že `python/` odpovídá dnešnímu modulu, a porovná výstup `python -m ithaca_artifact`
  s nástrojem `ithaca-artifact`.

Testy do této složky **nikdy nepíší**.

## Jak sadu vygenerovat znovu

Po změně formátu nebo obsahu sady (obsah se mění **na obou místech stejně**: `fixture_set.h` a
`fixture_set.py`):

```
./ithaca-lib-run.sh build
build/tests/artifact/ithaca_make_artifact_fixtures tests/fixtures/artifact/cpp
PYTHONPATH=python <python s msgpack a numpy> python/tests/make_fixtures.py tests/fixtures/artifact/python
diff -r tests/fixtures/artifact/cpp tests/fixtures/artifact/python      # nesmí vypsat nic
```

Kontrola bez zápisu: `python/tests/make_fixtures.py tests/fixtures/artifact/python --check`.
