# Hlavička normalizovaného souboru (artefaktu) – verze 1

Formát na disku, kterým se potkávají moduly (rozhodnutí D4, D5, D8). **Tato stránka je závazná
specifikace**: podle ní jde napsat další implementace. Dvě už existují a musejí dávat stejné bajty:

| Implementace | Kde | Rozhraní |
|---|---|---|
| C++ | vrstva [`ithaca::artifact`](../api/artifact.md) (`include/ithaca/artifact/`, `src/artifact/`) | `artifact::write`, `artifact::open`, … |
| Python | modul `ithaca_artifact` (`python/ithaca_artifact/`) | `write`, `open_artifact`, … |

Shodu hlídají společné testovací soubory [`tests/fixtures/artifact/`](../../tests/fixtures/artifact/README.md)
(sada zapsaná C++ a sada zapsaná Pythonem jsou bajt po bajtu stejné) a křížové testy souběhu.
Číslo verze této stránky odpovídá poli `"artifact"` hlavičky (`ithaca::artifact::kHeaderSchemaVersion`,
`ithaca_artifact.HEADER_SCHEMA_VERSION`).

Slova **musí**, **nesmí** a **smí** jsou míněna závazně.

## 1. Soubory

| Soubor | Obsah |
|---|---|
| `<základ>.artifact.json` | hlavička: text JSON v UTF-8 bez BOM, nejvýš 1 MiB (1 048 576 bajtů) |
| `<základ>.r<revize>.<jméno><přípona>` | příloha ve složce hlavičky; `<revize>` je revize, při které byl soubor zapsán |

- Hlavička se smí jmenovat i `<základ>.json`. `<základ>` je jméno souboru hlavičky bez koncovky
  `.artifact.json`, jinak bez `.json`, jinak celé jméno.
- `<jméno>` přílohy: 1 až 64 znaků z `a-z A-Z 0-9 _ -`, v artefaktu jedinečné.
- `<přípona>`: prázdná, nebo tečka a 1 až 15 znaků z `a-z A-Z 0-9 .` (`.msgpack`, `.png`, `.tar.gz`).
- `<revize>`: desítkové číslo bez úvodních nul (nejvýš 19 číslic).
- Přílohy leží **vždy ve složce hlavičky**; hlavička na ně odkazuje jen jménem souboru (žádné složky, žádné `..`).

## 2. Pole hlavičky

| Pole | Typ | Povinné | Význam |
|---|---|---|---|
| `artifact` | celé číslo | ano | verze tohoto tvaru hlavičky; nyní `1`. Jiná hodnota nebo chybějící pole = čtenář soubor odmítne |
| `format` | neprázdný řetězec | ano | jméno formátu dat, anglicky (`ithaca-eye-fit`) |
| `version` | celé číslo 1 až 10⁹ | ano | verze formátu dat; změna významu pole = nová verze |
| `revision` | celé číslo ≥ 1 | ano | pořadové číslo zápisu, roste |
| `status` | `"draft"` / `"final"` | ano | rozpracováno / hotovo |
| `fingerprint` | řetězec | ano | otisk obsahu `r<revize>-<8 hex>` (kap. 4); počítá zapisovatel |
| `updated` | řetězec | ne | čas zápisu, ISO 8601 UTC na sekundy: `2026-12-06T10:21:44Z`. Není součástí otisku |
| `producer` | objekt | ne | `module`, `module_version`, `app`, `lib` (řetězce; `lib` = verze `ithaca-lib`) |
| `inputs` | pole objektů | ne | `role`, `format`, `version`, `path`, `revision`, `fingerprint` každého vstupu; `path` je informativní (smí být relativní se složkami) |
| `files` | pole objektů | ne | přílohy: `name`, `path` (jen jméno souboru), `bytes`, `fingerprint` (kap. 4), nepovinně `key` (klíč obsahu od zapisovatele) |
| `data` | objekt | ne | malá metadata modulu (doporučeně do 64 kB; tvrdý strop: kanonický text nejvýš 512 KiB) |

Pravidla čtení:

- Neznámá pole čtenář ignoruje (přidání nepovinného pole není nová verze).
- Chybějící nepovinné pole = prázdný řetězec, `0`, prázdné pole, prázdný objekt.
- Špatný typ pole, opakované jméno přílohy, cesta přílohy se složkou, neplatný JSON (včetně `NaN`,
  `Infinity` a čísla mimo rozsah `double`) = chyba `Format`. Zkrácená hlavička je vždy chyba.
- Celé číslo v textu, které se nevejde do 64 bitů (`−2⁶³` až `2⁶⁴−1`), se čte jako desetinné.

Zapisovatel píše pole v pořadí tabulky příkladu v [`api/artifact.md`](../api/artifact.md)
(`artifact`, `format`, `version`, `revision`, `status`, `updated`, `fingerprint`, `producer`, `inputs`,
`files`, `data`), hodnoty jako kanonický JSON (kap. 5) s odsazením 2 mezery, soubor končí znakem `\n`.
**Čtenář na pořadí ani odsazení spoléhat nesmí**; je předepsané jen proto, aby obě implementace
vydaly stejný soubor.

## 3. Pořadí zápisu a čtení

Zápis nové revize (jeden artefakt smí zapisovat **jen jeden** zapisovatel):

1. **Číslo revize** = 1 + největší z: revize v dosavadní hlavičce (pokud jde přečíst) a čísel `<revize>`
   ve jménech `<základ>.r<revize>.…` ve složce.
2. **Přílohy.** Každá do dočasného souboru `<cílové jméno>.tmp` a přejmenováním (atomická záměna) na
   `<základ>.r<nová revize>.<jméno><přípona>`. Výjimky – příloha se **nezapisuje** a hlavička odkáže na
   soubor z předchozí hlavičky, když ten soubor na disku leží s velikostí z hlavičky a zároveň
   - má stejný neprázdný klíč obsahu `key` (obsah se vůbec nepřipravuje), nebo
   - nově zapsaný dočasný soubor má stejný otisk a velikost (dočasný soubor se smaže; `key` se
     v hlavičce nahradí novým).
3. **Hlavička**: dočasný soubor `<hlavička>.tmp` a přejmenování. Teprve tímto krokem nová revize platí.
4. **Úklid**: smažou se soubory složky, jejichž jméno má tvar `<základ>.r<číslo>.…` a na které
   neodkazuje **nová ani předchozí** hlavička. Chyba mazání se ignoruje.

Selže-li krok 2 nebo 3, platí dál celá předchozí revize.

Čtení: čtenář přečte hlavičku a otevře **všechny** přílohy v ní uvedené. Když některá chybí, přečte
hlavičku znovu a zkusí novou revizi (nejvýš 8 pokusů, pak chyba `Busy`); když se revize mezi dvěma
pokusy nezměnila, příloha opravdu chybí (`NotFound`). Velikost otevřené přílohy musí odpovídat poli
`bytes`. Čtenář nikdy neotvírá přílohy „podle jména“ mimo tento postup.

## 4. Otisky

Otisk není kryptografický – hlídá poškození a změnu obsahu, ne úmysl. Čtenář otisky jen porovnává
jako řetězce; přepočítává je úplná kontrola (`validate`, `verify`).

**CRC-32** je všude CRC-32/ISO-HDLC (IEEE 802.3, stejné jako zlib, PNG a `zlib.crc32` v Pythonu):
polynom `0xEDB88320` (odražený), počáteční hodnota `0xFFFFFFFF`, výsledek se neguje. Kontrolní hodnota:
CRC-32 textu `123456789` je `cbf43926`. Zapisuje se jako **8 malých hexadecimálních znaků** s úvodními nulami.

**Otisk přílohy** (`files[].fingerprint`) = CRC-32 všech bajtů souboru přílohy.

**Otisk hlavičky** (`fingerprint`) = `"r" + <revize desítkově> + "-" + <CRC-32>`, kde CRC-32 se počítá
z těchto bajtů (UTF-8), spojených za sebou:

1. pro každou přílohu **v pořadí pole `files`** (neřadí se) tři řádky, každý ukončený `\n` (bajt `0x0A`):
   `name`, `fingerprint`, `bytes` desítkově;
2. kanonický JSON (kap. 5) pole `data` na jednom řádku; chybí-li `data`, text `{}`.

Do otisku tedy **nevstupuje** `format`, `version`, `status`, `updated`, `producer`, `inputs`, `key` ani
`path`. Protože číslo revize je součástí otisku, každý zápis dá jiný otisk.

Příklad (ověřuje ho test v C++ i v Pythonu): revize 57, jedna příloha `lid_curves` s otiskem `c01a55e0`
a velikostí 48213, `data = {"frames_used": 42, "error_px": 1.8}`. CRC-32 se počítá z 59 bajtů

```
lid_curves\nc01a55e0\n48213\n{"error_px":1.8,"frames_used":42}
```

a otisk je `r57-e685b503`.

## 5. Kanonický JSON

Text, ze kterého se počítá otisk pole `data` (C++ `io::canonicalJson`, Python
`ithaca_artifact.canonical_json`). Stejná hodnota musí dát stejné bajty v každé implementaci.

- **Kódování** UTF-8, žádné mezery ani konce řádků mezi prvky.
- **Objekt**: `{` + dvojice `"klíč":hodnota` oddělené `,` + `}`; **klíče seřazené vzestupně podle bajtů
  UTF-8** (bajt jako číslo bez znaménka; velká písmena ASCII jsou před malými, znaky s diakritikou za
  ASCII). Prázdný objekt `{}`.
- **Pole**: `[` + hodnoty oddělené `,` + `]`, pořadí zachováno. Prázdné pole `[]`.
- **`null`, `true`, `false`** doslova.
- **Řetězec** v uvozovkách. Escapuje se jen: `"` → `\"`, `\` → `\\`, a řídicí znaky U+0000 až U+001F:
  `\b` (U+0008), `\t` (U+0009), `\n` (U+000A), `\f` (U+000C), `\r` (U+000D), ostatní jako `\u00XX`
  s **malými** hexadecimálními číslicemi. Vše ostatní (včetně `/`, U+007F a znaků mimo ASCII) se píše
  beze změny v UTF-8.
- **Celé číslo** (hodnota, která byla v textu zapsána bez desetinné tečky a exponentu a vejde se do
  `−2⁶³` až `2⁶⁴−1`; v paměti celočíselný typ): desítkově, bez úvodních nul, záporné se znakem `-`.
- **Desetinné číslo** (vše ostatní, i když má celou hodnotu – `1.0` zůstává `1.0`):
  1. Nekonečno a NaN se píší `null`. Zapisovatel je do `data` dávat **nemá** (Python modul je odmítne
     chybou; po přečtení z textu by z nich byl `null`).
  2. Nula: `0.0`, záporná nula `-0.0`.
  3. Jinak se vezme absolutní hodnota a najde se **nejmenší počet platných číslic `p` od 1 do 17**, pro
     který se správně zaokrouhlený desítkový zápis na `p` platných číslic (C `printf("%.{p-1}e")`,
     Python `'%.*e' % (p-1, x)`) přečte zpět na **přesně stejnou** hodnotu `double`. Tím jsou dány
     číslice `d₁d₂…dₖ` (k = p) a desítkový exponent `e` první číslice (hodnota = `d₁.d₂…dₖ × 10ᵉ`).
  4. Rozložení, kde `n = e + 1`:
     - `k ≤ n ≤ 15`: číslice, pak `n − k` nul, pak `.0` → `1500.0`, `100.0`;
     - `0 < n ≤ 15` (a `n < k`): prvních `n` číslic, tečka, zbytek → `12.5`, `123456.789`;
     - `−4 < n ≤ 0`: `0.`, pak `−n` nul, pak číslice → `0.5`, `0.0001`;
     - jinak: `d₁`, (když `k > 1`) tečka a zbylé číslice, `e`, znaménko `+` nebo `-` (vždy), exponent
       desítkově **nejméně dvěma číslicemi** → `1e+15`, `1.5e+20`, `1e-05`, `5e-324`.
  5. Před výsledek se dá `-` pro záporné číslo. Zápis **nesmí** záviset na jazyku systému (desetinná
     tečka, ne čárka).

Kontrolní tabulka (stejnou mají testy `tests/io/test_hash.cpp` a `python/tests/test_canonical.py`):

| Hodnota | Kanonický zápis | | Hodnota | Kanonický zápis |
|---|---|---|---|---|
| 0.1 | `0.1` | | 1e15 | `1e+15` |
| 100 (desetinné) | `100.0` | | 999999999999999 (desetinné) | `999999999999999.0` |
| 123456.789 | `123456.789` | | 2⁵³ (desetinné) | `9.007199254740992e+15` |
| 0.0001 | `0.0001` | | 1.5·10³⁰⁰ | `1.5e+300` |
| 0.00001 | `1e-05` | | nejmenší kladné | `5e-324` |
| 1/3 | `0.3333333333333333` | | největší | `1.7976931348623157e+308` |
| 0.1 + 0.2 | `0.30000000000000004` | | −0 | `-0.0` |

Kanonický JSON pole `data` ze společné sady `scalars.artifact.json` má CRC-32 `98aa9914`.

Poznámka k implementaci: postup v bodě 3 dává pro naprostou většinu hodnot stejné číslice jako
„nejkratší zápis“ jazyků (Python `repr`, JavaScript, `std::to_chars`), ale **není jím definován** –
u hodnot na hranici mocniny dvou se může lišit. Závazný je postup výše. Výpis knihovny nlohmann/json
(`dump`) se nepoužívá: jeho algoritmus nezaručuje nejkratší zápis.

## 6. Přílohy s binárním JSON

Přípona určuje kodek: `.msgpack` (MessagePack, výchozí a jediný, který čte a píše i Python modul),
`.cbor`, `.bjdata` (jen C++). Přílohy jiné než binární JSON (například `.png`) mají formát daný příponou.

Číselné pole je objekt

```
{ "dtype": "float32", "shape": [10000, 68, 2], "data": <binární blok> }
```

- `dtype` je jedno z `uint8`, `int8`, `uint16`, `int16`, `uint32`, `int32`, `uint64`, `int64`, `float32`,
  `float64` (ne zápis numpy `<f4`);
- `shape` je pole nezáporných celých čísel; prázdné `[]` je skalár (1 prvek), rozměr `0` je prázdné pole;
- `data` je hodnota typu `bin`: souvislý blok po řádcích (poslední rozměr se mění nejrychleji),
  little-endian, právě `součin(shape) × velikost(dtype)` bajtů. Jiná délka = chyba `Format`.

Aby stejný obsah dal **stejné bajty** (a tedy stejný otisk přílohy, takže se nezměněná příloha
nepřepisuje, ať ji zapsal kdokoli), zapisovatel MessagePacku **musí**:

| Hodnota | Zápis |
|---|---|
| mapa | klíče jsou řetězce, **seřazené podle bajtů UTF-8**; záhlaví `fixmap` (do 15), `map 16`, `map 32` – vždy nejkratší |
| seznam | `fixarray` (do 15), `array 16`, `array 32` – nejkratší |
| řetězec | `fixstr` (do 31 bajtů), `str 8`, `str 16`, `str 32` – nejkratší |
| bajty | `bin 8`, `bin 16`, `bin 32` – nejkratší (nikdy `str`, nikdy seznam čísel) |
| celé číslo ≥ 0 | `positive fixint` (do 127), `uint 8`, `uint 16`, `uint 32`, `uint 64` – nejkratší |
| celé číslo < 0 | `negative fixint` (od −32), `int 8`, `int 16`, `int 32`, `int 64` – nejkratší |
| desetinné číslo | `float 32`, když hodnota leží v rozsahu konečných čísel `float` **a** převod na `float` a zpět dá přesně stejnou hodnotu; jinak `float 64`. Důsledek: NaN a ±nekonečno vždy `float 64`, `−0.0` a `0.5` `float 32`, `0.1` `float 64` |
| `null`, `true`, `false` | `nil`, `true`, `false` |

Čtenář přijme jakýkoli platný MessagePack (i jiné šířky čísel); opakovaný klíč mapy – platí poslední.
Za hodnotou nesmí v souboru nic zbýt. Typ `ext` se v přílohách nepoužívá.

## 7. Verze formátu a jasná chyba

- Neznámá verze tvaru hlavičky: `artifact header: header schema version 2 is not supported (this library reads version 1)`.
- Čtenář deklaruje formát a rozsah verzí, které umí (`checkType` / `check_type`); jiná verze je chyba
  `Format`: `artifact 'ithaca-eye-fit' has format version 3, this program reads versions 1 to 2`.
- Nikdy „nějak načíst“: neznámá verze se odmítne.

## 8. Rozdíly proti návrhu v kontraktech editoru

Kontrakty editoru (`ithaca-avatar-editor-wlib/docs/protocols/README.md`, kap. 3 a 4, a
`fixtures/make_fixtures.py`) vznikly dřív než tato specifikace. **Závazná je knihovna.** Nástroj
`ithaca-artifact verify` dnes odmítne všech 18 hlaviček `fixtures/mini_project` (první chyba:
`missing field 'artifact'`). Co má editor změnit:

| # | V kontraktech editoru | Závazně podle knihovny | Co udělat |
|---|---|---|---|
| 1 | hlavička nemá pole `artifact` | povinné `"artifact": 1` jako první pole | doplnit do tabulky obálky i do fixtures |
| 2 | otisk přílohy = prvních 8 znaků SHA-1 | CRC-32, 8 hexadecimálních znaků (kap. 4) | přepočítat; funkce `sha8` ve skriptu zaniká |
| 3 | otisk hlavičky = SHA-1 kanonického JSON `{format, version, data, files[[name, fp]], inputs[[role, fp]]}` | `r<revize>-<CRC-32>` z řádků `name / fingerprint / bytes` příloh a z kanonického JSON pole `data` (kap. 4); `format`, `version` ani `inputs` do otisku nevstupují | přepočítat; `header_fingerprint` zaniká |
| 4 | `dtype` ve stylu numpy: `<f4`, `<f8`, `<i4`, `<i2`, `<u1`, `<u2` | jména `float32`, `float64`, `int32`, `int16`, `uint8`, `uint16` (kap. 6) | přejmenovat ve všech stránkách formátů a ve fixtures (163 polí) |
| 5 | `files[].path` „relativně“, export odkazuje na `package/avatar.glb` a další soubory s pevným jménem | jen jméno souboru vedle hlavičky ve tvaru `<základ>.r<revize>.<jméno><přípona>`; cesta se složkou je chyba `Format` | soubory exportního balíku nevést jako přílohy: zapsat je do `data` (`package: [{path, bytes, fingerprint}]`) a ověřovat `hash_file` / `io::hashFile` |
| 6 | klíče map v přílohách v pořadí zápisu (`format`, `version`, `arrays`) | klíče seřazené podle bajtů UTF-8 (kap. 6) – jinak nevyjde bajtová shoda C++ × Python | fixtures vygenerovat modulem `ithaca_artifact`; všech 25 příloh `.msgpack` se bajtově změní. Požadavek 4 v `fixtures/README.md` („pořadí klíčů = pořadí zápisu“) nahradit „klíče seřazené“ |
| 7 | otevřená otázka 2: desetinná čísla mimo pole nepoužívat | smějí se používat; šířka je daná pravidlem `float 32`, když přesně sedí (kap. 6) | otázku uzavřít, omezení zrušit |
| 8 | kanonický JSON přes `json.dumps(sort_keys, separators)` | kap. 5 – liší se zápisem desetinných čísel (`1e+15`, `1e-05`, `100.0`) | používat `ithaca_artifact.canonical_json` / `io::canonicalJson` |
| 9 | `producer.lib` = `"0.1"` | verze knihovny `MAJOR.MINOR.PATCH`, dnes `"0.1.0"` (doplní `write`) | nevyplňovat ručně |
| 10 | `data` „strop 64 kB“ | 64 kB je doporučení; tvrdý strop je 512 KiB kanonického textu a 1 MiB hlavičky | upravit formulaci |
| 11 | text hlavičky `json.dumps(indent=1)` | pořadí polí a odsazení 2 mezery (kap. 2); čtenáři je to jedno | nic kromě přegenerování fixtures |
| 12 | příkazy `ithaca-editor --cli dump / validate` | nástroj knihovny `ithaca-artifact dump / header / verify`, v Pythonu `python -m ithaca_artifact …` (stejný výstup) | editor může příkazy jen přeposílat |
| 13 | fixtures píše vlastní kód skriptu (jen `msgpack`) | zápis přes `ithaca_artifact.write` (závislosti `msgpack`, `numpy`) | `make_fixtures.py` přepsat nad modulem; tím zmizí body 1–4, 6, 8, 9, 11 |

Beze změny zůstává: jména a význam ostatních polí obálky, `status`, pravidlo „rozpracovaný vstup →
rozpracovaný výstup“, MessagePack jako kodek, tvar `{dtype, shape, data}` s blokem `bin`, relativní
`inputs[].path` (je informativní) a úmluva editoru o těle přílohy `{format, version, arrays, …}` –
ta je věcí formátů editoru, knihovna ji nepředepisuje ani nekontroluje.
