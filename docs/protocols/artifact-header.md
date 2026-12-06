# Hlavička normalizovaného souboru (artefaktu) – verze 1

Formát na disku, kterým se potkávají moduly (rozhodnutí D4, D5, D8). Čte a píše ho vrstva
[`ithaca::artifact`](../api/artifact.md); číslo verze odpovídá konstantě
`ithaca::artifact::kHeaderSchemaVersion` (pole `"artifact"`).

## Soubory

| Soubor | Obsah |
|---|---|
| `<základ>.artifact.json` | hlavička: text JSON v UTF-8, nejvýš 1 MiB |
| `<základ>.r<revize>.<jméno><přípona>` | příloha ve složce hlavičky; `<revize>` je revize, při které byl soubor zapsán |

Hlavička se smí jmenovat i `<základ>.json`. Přílohy jiné než binární JSON (například `.png`) mají
formát daný příponou.

## Pole hlavičky

| Pole | Typ | Povinné | Význam |
|---|---|---|---|
| `artifact` | celé číslo | ano | verze tohoto tvaru hlavičky; nyní `1`. Jiná hodnota = čtenář soubor odmítne |
| `format` | řetězec | ano | jméno formátu dat, anglicky (`ithaca-eye-fit`) |
| `version` | celé číslo ≥ 1 | ano | verze formátu dat; změna významu pole = nová verze |
| `revision` | celé číslo ≥ 1 | ano | pořadové číslo zápisu, roste o jedna |
| `status` | `"draft"` / `"final"` | ano | rozpracováno / hotovo |
| `fingerprint` | řetězec | ano | otisk obsahu `r<revize>-<8 hex>`; počítá zapisovatel |
| `updated` | řetězec | ne | čas zápisu, ISO 8601 UTC |
| `producer` | objekt | ne | `module`, `module_version`, `app`, `lib` (řetězce) |
| `inputs` | pole objektů | ne | `role`, `format`, `version`, `path`, `revision`, `fingerprint` každého vstupu |
| `files` | pole objektů | ne | přílohy: `name`, `path` (jen jméno souboru), `bytes`, `fingerprint` (CRC-32, 8 hex), nepovinně `key` |
| `data` | objekt | ne | malá metadata modulu (doporučeně do 64 kB) |

Neznámá pole čtenář ignoruje (přidání nepovinného pole není nová verze).

## Otisky

- Otisk přílohy: CRC-32 (IEEE, jako zlib) bajtů souboru, 8 malých hexadecimálních znaků.
- Otisk hlavičky: `r<revize>-<crc>`, kde `crc` je CRC-32 textu složeného pro každou přílohu z řádků
  `name`, `fingerprint`, `bytes` (každý ukončený `\n`) a za nimi z pole `data` vypsaného jako JSON na
  jednom řádku s klíči seřazenými abecedně.

## Přílohy s binárním JSON

Přípona určuje kodek: `.msgpack` (MessagePack, výchozí), `.cbor`, `.bjdata`. Číselné pole je objekt

```
{ "dtype": "float32", "shape": [10000, 68, 2], "data": <binární blok> }
```

`dtype` je jedno z `uint8`, `int8`, `uint16`, `int16`, `uint32`, `int32`, `uint64`, `int64`, `float32`,
`float64`; blok `data` je souvislý, po řádcích (poslední rozměr se mění nejrychleji), little-endian a
má `součin(shape) × velikost(dtype)` bajtů.

## Pořadí zápisu

Přílohy (dočasný soubor + přejmenování na jméno s novou revizí) → hlavička (dočasný soubor +
přejmenování) → úklid příloh, na které neodkazuje nová ani předchozí hlavička. Čtenář čte hlavičku a
potom přílohy v ní uvedené; chybí-li příloha, přečte hlavičku znovu.
