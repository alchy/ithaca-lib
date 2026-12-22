# Hlavička zdrojového souboru a mapa kódu

Každý zdrojový soubor ve všech třech repozitářích (C, C++, Python, JavaScript, shell, PowerShell)
začíná standardizovanou hlavičkou v úvodním komentáři. Z hlaviček a ze skutečných vazeb
(`#include`, `import`, volání skriptů) se automaticky generuje mapa kódu a kontroluje se,
že závislosti jsou vedené.

## Hlavička

```cpp
// @component gui
// @purpose   Okno aplikace a hlavni smycka.
// @depends   core, log
// @thread    gui
```

```python
"""Datova vrstva orchestratoru.

@component orchestrator
@purpose Datova vrstva: schema SQLite a obecne operace nad zdroji.
@depends -
"""
```

| Značka | Povinná | Význam |
|---|---|---|
| `@component` | ano | Komponenta, do které soubor patří. V mapě kódu má každá komponenta svou barvu. |
| `@purpose` | ano | Jedna věta, co soubor dělá. |
| `@depends` | ano | Komponenty, které soubor smí používat, oddělené čárkou; `-` znamená žádné. |
| `@thread` | ne | Z jakého vlákna se kód volá: `gui`, `audio`, `worker`, `any`. |

Značka stojí na začátku řádku, nejvýš za znakem komentáře (`//`, `#`, `*`), v prvních 40 řádcích
souboru. U skriptů následuje hlavička hned po řádku `#!`.

## Kontrola (lint)

```
python3 orchestrator/codemap.py --root . --lint
python3 orchestrator/codemap.py --root . --lint --layers docs/layers.json
```

Chyba (návratový kód 1):
- soubor nemá hlavičku nebo v ní chybí povinná značka,
- soubor používá komponentu, kterou nemá v `@depends`,
- komponenta závisí na komponentě, kterou jí pravidla vrstev nedovolují
  (`--layers`: JSON `{"komponenta": ["povolená závislost", …]}`).

Varování: v `@depends` je komponenta, kterou soubor nepoužívá.

## Mapa kódu

```
python3 orchestrator/codemap.py --root . --title ithaca-lib      # zapíše docs/code-map/
python3 orchestrator/codemap.py --root . --title ithaca-lib --check   # ověří, že uložená mapa odpovídá kódu
```

Vznikne přehled komponent (`overview.md`) a jedna mapa na komponentu: uzel je soubor s výčtem
funkcí a typů, šipka vede od souboru, který používá, k souboru, který je používán. Pod diagramem
je tabulka souborů (účel, závislosti, vlákno, funkce). Diagramy jsou v Mermaidu, takže se
zobrazí i na GitHubu; velké posuvné plátno s přiblížením nabízí orchestrátor na záložce
**Mapa kódu**.

Lint běží jako součást testů knihovny (`test_layers` v CTestu), takže změna kódu bez vedené závislosti
neprojde. Kontrolu `--check` pouští ten, kdo mapu vede, příkazem výše; v repozitáři s projektovým portálem
dělá lint `project-web/run.sh lint`.

Rozbor je záměrně jednoduchý (regulární výrazy, ne překladač): výčet funkcí je orientační.
