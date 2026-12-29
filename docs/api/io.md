# `ithaca::io` – soubory a formáty (komponenta `io`)

Cíl CMake `ithaca::io` (STATIC). Staví na [`core`](core.md) a [`util`](util.md); nad ním stojí
[`artifact`](artifact.md).

## Účel

Jediná cesta aplikací a modulů k disku: port souborového systému `Vfs` se dvěma adaptéry (skutečný
disk, paměť pro testy), poziční čtení velkých souborů, zápis s atomickou záměnou, JSON v textu i
v binárním kódování, číselná pole a obrázky PNG/JPG; otisk obsahu a kanonický JSON, předvolby
aplikace, vrstvená konfigurace a pracovní složka nástroje.

Vychází z `ithaca-legacy` (`sdk/ports/io/vfs.*`, `sdk/io/file_handle.*`, `sdk/io/file_writer.*`,
`lib/adapters/io_native/`, `sdk/testkit/mem_vfs.h`, `lib/app/flat_json.*`, `lib/app/prefs.*`,
`lib/util/app_config.*`, `lib/tooling/work_dir.h`). **Nepřenáší se** šifrování (`DecryptingFileHandle`)
a čtení a zápis WAV a převzorkování – ty podle návrhu (kap. 2.2) zůstávají v `ithaca-legacy-wlib`.

## Závislosti

- `core` (`Result`, `Status`), `util` (`u8path` – cesty UTF-8, i na Windows; `crc32`; `AppDirs` a `configFile` pro předvolby).
- `ithaca::json` (nlohmann/json 3.11.3) je **veřejná** závislost: `io/json_file.h` vkládá
  `<nlohmann/json.hpp>` a typ `io::Json` se objevuje v rozhraní.
- `stb_image`, `stb_image_write` jsou **vnitřní**: implementaci vkládá právě jeden soubor
  `src/io/image_stb.cpp` (funkce jsou přeložené jako statické, takže se nesrazí s kopií stb v aplikaci).
- Žádné stahování, žádný zlib.

## Vlákna a real-time

**Nic z `io` není RT-bezpečné** – audio vlákno soubory nečte ani nepíše. Funkce, které sahají na disk,
se nevolají ani z GUI vlákna (pravidlo „GUI nikdy nečeká“); volá je pracovní vlákno nebo služba.

| Část | Vlákno |
|---|---|
| `IFileHandle::readAt` | libovolné mimo audio a GUI; **více vláken smí číst tentýž handle současně** (bez sdíleného kurzoru, bez zámku) |
| `IFileWriter`, `SequentialReader` | jedno vlákno na objekt |
| `nativeVfs()`, `MemVfs` | metody smí volat více vláken současně (`MemVfs` má zámek) |
| `readAll`, `writeAll`, `readJson`, `writeJson`, `readBinaryJson`, `writeBinaryJson`, `readMsgpack`, `loadImage`, `savePng`, `hashFile` | libovolné mimo audio a GUI |
| `loadPrefsFile`, `savePrefsFile`, `LayeredConfig` (`load…`, `setUser`), `prepareWorkDir`, `clearWorkDir` | libovolné mimo audio a GUI; `LayeredConfig` a `RecentList` jedno vlákno na objekt (typicky start aplikace) |
| `parseJson`, `dumpJson`, `encodeBinaryJson`, `decodeBinaryJson`, `arrayToJson`, `arrayFromJson`, `decodeImage`, `encodePng`, `hashBytes`, `canonicalJson`, `readPrefs`, `workDirPath` | libovolné mimo RT (alokují; velká data trvají desítky ms) |
| `dtypeSize`, `dtypeName`, `binaryJsonCodecName`, `bytesPerPixel` | libovolné, `RT-SAFE` |

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/io/vfs.h` | port `Vfs`, `Stat`, `DirEntry`; `readAll`, `readText`, `writeAll`, `writeText`, `stem`, `lowerExt` |
| `ithaca/io/native_vfs.h` | `nativeVfs()` – adaptér skutečného disku |
| `ithaca/io/mem_vfs.h` | `MemVfs` – souborový systém v paměti pro testy (s řízeným selháním zápisu) |
| `ithaca/io/file_handle.h` | `IFileHandle` (poziční čtení), `openFileHandle`, `SequentialReader`, `replaceFile` |
| `ithaca/io/file_writer.h` | `IFileWriter` (dočasný soubor + přejmenování), `openFileWriter` |
| `ithaca/io/json_file.h` | `Json`, `parseJson`, `dumpJson`, `readJson`, `writeJson`; binární JSON: `BinaryJsonCodec`, `kDefaultBinaryJsonCodec`, `encodeBinaryJson`, `decodeBinaryJson`, `readBinaryJson`, `writeBinaryJson`, `readMsgpack` |
| `ithaca/io/flat_json.h` | `FlatJson`, `FlatJsonWriter`, `jsonQuote` – plochý JSON nastavení s tolerantním čtením |
| `ithaca/io/ndarray.h` | `NdArray`, `DType`, `makeArray`, `arrayValues`, `arrayToJson`, `arrayFromJson` |
| `ithaca/io/image.h` | `Image`, `PixelFormat`, `loadImage`, `decodeImage`, `savePng`, `encodePng`, `makeImage` |
| `ithaca/io/hash.h` | `hashBytes`, `hashText`, `hashFile`, `hashHex`, `crcOfHandle`, `canonicalJson`, `canonicalNumber`, `hashJson` – otisk obsahu a kanonický JSON |
| `ithaca/io/prefs.h` | `AppPrefs`, `readPrefs`, `writePrefs`, `RecentList`, `prefsFile`, `loadPrefsFile`, `savePrefsFile` – předvolby v `<app>.prefs.json` |
| `ithaca/io/layered_config.h` | `LayeredConfig`, `ConfigLayer`, `configEnvName` – výchozí hodnoty → uživatelský soubor → prostředí a příkazová řádka |
| `ithaca/io/private_file.h` | `writePrivateFile` (atomický zápis souboru jen pro uživatele: POSIX `0600`, Windows chráněný ACL), `isPrivateFile` (`true` = jen pro uživatele, `false` = volná práva nebo cizí vlastník; chybí → `NotFound`, práva nejdou přečíst → `Io`), `readPrivateFile` / `readPrivateFileInto` (fail-closed čtení, viz [níže](#soukromý-soubor-čtení-a-skartace)), `shredFile` (přepis nulami a smazání), `FileLock` (výhradní zámek souborem proti druhému procesu; druhý pokus dostane hned `Busy`, zámek zaniká s objektem i s procesem) |
| `ithaca/io/work_dir.h` | `workDirPath`, `prepareWorkDir`, `isWorkDir`, `clearWorkDir`, `isValidWorkName` – smazatelná pracovní složka nástroje |

**Soukromá složka (`ithaca/io/private_file.h`; doplněk ithaca-lib č. 19 ze seznamu S19).** Složka,
do které smí jen přihlášený uživatel (klíče, profil zařízení). Funkce pracují přímo s diskem, ne
přes port `Vfs`: práva a vlastník souboru `Vfs` nepopisuje (stejně jako `writePrivateFile`).

<!-- doc-check: skip - vypis podpisu -->
```cpp
namespace ithaca::io {
Status       ensurePrivateDirectory(const std::string& path);   // cesta v UTF-8
Result<bool> isPrivateDirectory(const std::string& path);
}
```

- `ensurePrivateDirectory` složku (i chybějící rodiče) založí a nastaví jí práva jen pro uživatele.
  POSIX: práva `0700` (s bity setgid/sticky se odeberou); složka se otevře bez sledování odkazu a práva
  se mění přes otevřený popisovač, vlastník musí být uživatel procesu (efektivní UID). Windows: chráněný
  seznam přístupu (DACL – seznam, kdo smí ke složce) s jediným záznamem pro uživatele; složka se otevře
  bez sledování odkazu (junction, symlink) a vlastník musí být uživatel nebo skupina Administrators.
  Opakované volání nevadí. Rodiče, kteří už existují, se nemění; nově založení rodiče dostanou výchozí práva.
  Ochrana proti odkazu platí jen pro **poslední** článek cesty: odkazy v rodičovských složkách se
  následují (stejně jako u `readPrivateFile`), cestu tedy skládejte z důvěryhodného kořene (složka aplikace).
- Chyby `ensurePrivateDirectory`: prázdná cesta = `InvalidArgument`; symbolický odkaz, soubor, cizí
  vlastník nebo selhání systému = `Io` (text říká proč).
- `isPrivateDirectory` → `true` jen pro složku uživatele, ke které nikdo další nemá přístup; každý
  odkaz (i na soubor nebo visící, na Windows i junction) = `false`; cesta neexistuje, je prázdná nebo je
  to soubor = `NotFound`; jiná chyba systému = `Io`. Je to jen kontrola: na Windows se seznam přístupu
  čte podle cesty (ne přes popisovač), takže výsledek platí v okamžiku volání; zakládá a opravuje
  `ensurePrivateDirectory`.
- Vlákna: obě funkce sahají na disk – volat z pracovního vlákna, ne z GUI ani audio vlákna.
- `false` z `isPrivateDirectory` znamená „existuje, ale není soukromá“: profil s klíči pak **neotevírat**
  (vrátit `Io`) nebo zavolat `ensurePrivateDirectory`, která opraví jen práva (POSIX přepne na `0700`); odkaz
  ani složku cizího vlastníka neopraví (vrátí `Io`).
- Python (`ithaca.ap.platform`, nad C API): `ensure_private_directory(cesta)` (nic nevrací) a
  `is_private_directory(cesta) -> bool`. Chyby jsou výjimky třídy `ap.ApError` (atributy `name` – jméno
  kódu, `code`, `message`); prázdná cesta je její podtřída `ap.InvalidArgumentError` (`name ==
  "InvalidArgument"`), ostatní `ap.ApError` s `name == "Io"` (u `ensure_private_directory`) nebo
  `"Io"` / `"NotFound"` (u `is_private_directory`).
- Ověřeno testy na macOS a Linuxu; na Windows jen přeložitelnost (testy poběží v CI).

Používá ji [crypto_platform](crypto_platform.md) a profil zařízení.

```cpp
#include <ithaca/io/private_file.h>

ithaca::Status prepareProfile(const std::string& profile_dir) {
    if (const ithaca::Status dir = ithaca::io::ensurePrivateDirectory(profile_dir); !dir.ok()) return dir;
    return ithaca::okStatus();
}
```

```python
from ithaca import ap
from ithaca.ap import platform            # Python: nad C API ap (ap_ensure_private_directory)
try:
    platform.ensure_private_directory(profile_dir)
except ap.ApError as error:               # error.name: "InvalidArgument" | "Io"
    raise SystemExit("profil: %s" % error.message)
assert platform.is_private_directory(profile_dir)
```

## Klíčové typy

**`io::Vfs`** – port souborového systému. Tvar je převzatý z `ithaca-legacy` (`bool` + text chyby),
aby se moduly přenášely bez přepisu; nové pomocné funkce pod ním vracejí `Result`. Proti starému
portu přibylo `Stat::mtime_ns` (hodnota jen k porovnání „změnilo se“) a nepovinný text chyby u
`openRead`. Cesty jsou řetězce UTF-8. Kód, který zná jen `Vfs&`, jde testovat bez disku.

**`io::MemVfs`** – adaptér v paměti. Soubor zapsaný přes `openWrite` se objeví až při `commit()`,
otevřený handle přežije přepsání i smazání souboru (jako na disku). Navíc umí, co disk neumí:
`setCommitHook` nechá vybraný zápis selhat a `commitLog` vrátí pořadí zápisů – tím se testuje
pořadí atomického zápisu artefaktu. Vrstva `testkit` ho později jen zpřístupní pod svým jménem.

**`io::IFileHandle`** – poziční čtení (`pread` / `ReadFile` s pozicí). Žádný sdílený kurzor, takže
loader a streamovací vlákno čtou tentýž handle bez zámku; pozice jsou 64bitové (banky o několika GB).
`SequentialReader` nad ním čte dlouhý soubor po částech.

**`io::IFileWriter`** – zápis do `<cíl>.tmp` ve stejné složce; `commit()` soubor atomicky přejmenuje
na cíl, `abandon()` nebo zánik bez `commit()` dočasný soubor smaže. Čtenář tedy vidí buď celý starý,
nebo celý nový soubor a rozbitý zápis starý soubor nepoškodí. Jeden cíl smí v jednu chvíli zapisovat
jen jeden zapisovatel. Zápis se nevynucuje na disk (`fsync`) – chrání před pádem programu, ne před
výpadkem proudu.

**`io::Json`** = `nlohmann::json`. Text je pro malé čitelné soubory (nastavení, hlavičky artefaktů).

**`io::FlatJson`, `io::FlatJsonWriter`** – plochý JSON (klíč → skalár, hierarchie tečkou v klíči) pro
soubory, které uživatel upravuje ručně (`state.json` přehrávače, nastavení editoru). Čtení je záměrně
tolerantní: jedna poškozená hodnota nezahodí zbytek souboru a čtecí metody vracejí výchozí hodnotu
místo chyby. Zápis drží pořadí přidání a jde atomicky přes `Vfs`.

**Binární JSON (rozhodnutí D8).** Velká data se ukládají binárně kódovaným JSON, kde hodnota typu
„binary“ je blok bajtů bez převodu na text. Kodek je schovaný za úzkým rozhraním a **výchozí kodek
určuje jediné místo: `io::kDefaultBinaryJsonCodec` (MessagePack)**. Každý kodek má vlastní příponu
(`.msgpack`, `.cbor`, `.bjdata`) a čtenář volí kodek podle přípony (`binaryJsonCodecFromPath`), takže
změna výchozího kodeku nerozbije čtení starších souborů. `encodeBinaryJson(json, writer)` píše
rovnou do souboru bez mezikopie.

`binaryJsonKeepsBinary(codec)` říká, zda se blok po přečtení vrátí zase jako binární hodnota.
MessagePack a CBOR ano. **BJData ne**: nlohmann/json 3.11.3 z bloku při čtení udělá pole čísel
(16 B na prvek v paměti) – pro velká pole je nepoužitelný a výchozím kodekem být nesmí (hlídá
`static_assert` a test). Měření všech tří kodeků je na stránce [`artifact`](artifact.md#měření-kodeků-binárního-json).

**`io::NdArray`** – číselné pole `{dtype, shape, data}`: typ prvku (`uint8` … `float64`), rozměry a
souvislý blok bajtů po řádcích, little-endian. `arrayToJson(std::move(array))` blok do JSON
**přesouvá** (žádná kopie), `arrayFromJson(std::move(json))` ho přesouvá zpět. Knihovna cílí jen na
little-endian stroje; hlídá to `static_assert`.

**`io/hash.h` – otisk a kanonický JSON.** To, co vrstva `artifact` používá pro otisky, jako veřejné
funkce: `hashBytes` / `hashText` (CRC-32 jako 8 malých hexadecimálních znaků), `hashFile` (soubor čtený
po 1 MiB – paměť nezávisí na velikosti), `canonicalJson` (klíče seřazené podle bajtů UTF-8, žádné
mezery, čísla přesně daným zápisem; s `indent >= 0` čitelný výpis se stejnými hodnotami),
`canonicalNumber` a `hashJson`. Zápis čísel **nezávisí na jazyku systému** (`LC_NUMERIC`) a dává stejné
bajty jako Python modul `ithaca_artifact`; závazný popis je v
[`protocols/artifact-header.md`](../protocols/artifact-header.md), kap. 4 a 5. Otisk není
kryptografický (návrh počítal se SHA-1 z avatara; artefakty používají CRC-32, proto je veřejná
funkce právě tato – SHA-1 knihovna nemá).

**`io::readMsgpack`** – vlastní čtečka MessagePacku nad `IFileHandle`. Binární blok čte jedním čtením
rovnou do vektoru přesné velikosti, takže příloha 64 MiB zabere 64 MiB (dekodér nlohmann až 4×) a
čtení trvá 6 ms místo 141 ms. Vstup je nedůvěryhodný: každá délka se před alokací porovná se zbytkem
souboru, vnoření je omezeno na 200 úrovní a za hodnotou nesmí nic zbýt. Výsledek je stejný jako
u `decodeBinaryJson` (test porovnává všechny tvary hodnot a každé zkrácení). Používá ji
`readBinaryJson` a `artifact::readJsonAttachment`; CBOR a BJData čte dál dekodér nlohmann.

**`io/prefs.h` – předvolby aplikace.** To, co si aplikace pamatuje mezi běhy a co uživatel mění v GUI.
Soubor je plochý JSON `<config_dir>/<app>.prefs.json` ve **společné** složce konfigurace
([`util`](util.md), `appDirs`); jméno začíná identifikátorem aplikace (rozhodnutí D6), takže si dvě
aplikace soubory nepřepíší. `AppPrefs` nese společné předvolby (`language`, `theme`), `RecentList`
seznam nedávných položek (`recent.0`, `recent.1`, …; nejnovější první, bez opakování). Vlastní klíče si
aplikace přidá do téhož `FlatJsonWriter`. Chybějící soubor není chyba (`loadPrefsFile` vrátí prázdný
`FlatJson`), zápis je atomický. Převzato z `ithaca-legacy` `lib/app/prefs`; MIDI port a maska kanálů
zůstávají v hudebních aplikacích.

**`io::LayeredConfig` – vrstvená konfigurace.** Hodnoty, které nemají být zadrátované v kódu a nemění
se prací v aplikaci (kde je knihovna bank). Klíč se hledá od nejsilnější vrstvy:

| Vrstva | Odkud | Jak se plní |
|---|---|---|
| přepsání | příkazová řádka `--klic=hodnota`, proměnná prostředí `<PREFIX>_<KLIC>`, kód | `applyArguments`, `applyEnvironment`, `setOverride` |
| uživatel | plochý JSON ve složce konfigurace, např. `<config_dir>/ithaca-editor.json` | `loadUser`; zapisuje `setUser` (atomicky, jen tuto vrstvu) |
| výchozí | soubor dodaný s aplikací a / nebo kód | `loadDefaults`, `setDefault` |

`load(vfs, default_file, user_file, env_prefix)` udělá první tři kroky najednou. Z prostředí a
z příkazové řádky se berou jen **známé** klíče (ty, které má některá vrstva); pomlčka v argumentu
odpovídá podtržítku v klíči (`--bank-dir=…` nastaví `bank_dir`). Jméno proměnné: `ITHACA_EDITOR` +
`bank_dir` → `ITHACA_EDITOR_BANK_DIR`. `layerOf(key)` řekne, odkud hodnota je. Vychází z `ithaca-legacy`
`lib/util/app_config` (tam jediná hodnota `bank_dir` v `config.json`). **Odchylka od starého chování:**
uživatelský soubor se při prvním spuštění sám nezakládá – vznikne až prvním `setUser`.

**`io/work_dir.h` – pracovní složka nástroje.** Smazatelná mezipaměť kroku nebo nástroje (náhledy
snímků, výřezy, mezivýsledky) – ne výsledky (ty jsou artefakty) a ne nastavení. Jméno podle
`ithaca-legacy` `lib/tooling/work_dir.h`: `<kořen>/<program>-work[/<položka>]`. `prepareWorkDir` složku
založí a zapíše do ní značku `.ithaca-work`; `clearWorkDir` smaže obsah (soubory i podsložky, značka
zůstane) a **bez značky odmítne cokoli smazat** – překlep v cestě tak nesmaže cizí složku.

**`io::Image`** – obrázek v paměti (`Gray8`, `Rgb8`, `Rgba8`; řádky shora dolů, `stride` bajtů na
řádek). `loadImage` čte PNG a JPG a převádí do požadovaného formátu (výchozí RGBA). `savePng` zapisuje
8 bitů na kanál; **16bitové PNG knihovna nezapisuje** (stb to neumí, export jde přes Python).

## Soukromý soubor: čtení a skartace

Doplněk hlavičky `ithaca/io/private_file.h` – protějšek `writePrivateFile` pro klíče a stav, které
nesmí číst jiný účet. Z Pythonu: `ithaca.crypto` / `ithaca.ap.primitives` (`read_private_file`,
`shred_file`, [ap_python](ap_python.md#9-přehled-primitiv-ithacacrypto-a-ithacaapprimitives)).

Výsledky (`Result`, `Status`), `SecretBytes` a mapování chyb do Pythonu a C popisuje
[společný oddíl primitiv](crypto.md#společné-pro-všechna-primitiva-výsledek-chyby-bajty-tajemství).
Zápis dělá stávající `Status io::writePrivateFile(const std::string& path, std::span<const uint8_t> data)`
(atomicky: dočasný soubor + přejmenování, POSIX 0600, Windows chráněný ACL). **Existující soubor
přepíše** – kdo „načte, a když není, vytvoří“, musí souběh dvou procesů vyloučit zámkem, jinak by si
dva procesy mohly navzájem přepsat klíč. Zámek je ve stejné hlavičce:
`static Result<std::unique_ptr<io::FileLock>> io::FileLock::acquire(const std::string& path)` – drží se
po dobu života objektu, druhý pokus selže hned chybou `Busy`; soubor zámku nejde vytvořit (např. chybí
složka) → `Io`. Soubor zámku na disku smí zůstat. C API ani Python zámek ani zápis soukromého souboru
nemají – v C se klíč jen čte. Soubor zámku vznikne přesně na zadané cestě (doporučeno `klíč + ".lock"`, ve stejné složce). Druhé
`acquire` téže cesty selže `Busy` i ve stejném procesu. V Pythonu zámek není; místo něj zápis do
dočasného souboru (`O_CREAT | O_EXCL`, 0600) a atomické `os.link` na cílové jméno (viz příklad). Zámek C++ a `O_EXCL` Pythonu se navzájem **nevidí** –
jeden soubor klíče má vytvářet jen jeden program (C++ nebo Python), ne oba. Práva `0o600` v Pythonu
platí jen na POSIX; na Windows Python soukromý soubor nevytvoří – tam klíč vytvářejte z C++
(Python kód pro Windows ať při chybějícím klíči skončí chybou, ne vytvořením). `os.open` hlásí
`OSError`, ne `ap.ApError`.
Chybějící **složka** na cestě dává při čtení také `NotFound` (ověřeno); zápis pak selže `Io` – složku si
vytvoří volající. `Io` u čtení znamená, že **cíl cesty je** složka (ne soubor).

<!-- doc-check: skip: výpis podpisů -->
```cpp
Result<std::vector<uint8_t>> readPrivateFile(const std::string& path, size_t max_size);
Result<size_t>               readPrivateFileInto(const std::string& path, std::span<uint8_t> buffer);
Status                       shredFile(const std::string& path);
```

### `readPrivateFile`, `readPrivateFileInto`

- **Účel:** přečíst celý soukromý soubor (cesta UTF-8) a odmítnout ho, když soukromý není
  (**fail-closed**). Kontrola se dělá na **otevřeném** souboru, ne na cestě, takže ji nejde obejít
  záměnou souboru mezi kontrolou a čtením:
  - POSIX: `open(O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)` – symbolický odkaz v posledním článku cesty
    se odmítne (odkazy ve složkách nad ním se nehlídají), pak `fstat`: běžný soubor, vlastník =
    efektivní uživatel procesu, žádná práva pro skupinu a ostatní (`mode & 077 == 0`; 0600 i 0400 projdou).
  - Windows: `CreateFileW` bez následování reparse pointu (odkaz se odmítne), běžný soubor na disku,
    chráněný ACL, jehož povolující záznamy patří jen uživateli procesu (stejná pravidla jako `isPrivateFile`).
- **Parametry:** `max_size` / `buffer.size()` je horní mez obsahu; větší soubor – i ten, který během
  čtení naroste – je chyba. Spodní mez funkce nehlídá: **prázdný soubor je úspěch s 0 bajty** –
  očekávanou délku (např. přesně 32 B klíče) kontroluje volající a jinou délku hlásí **vlastní chybou**:
  v C++ `makeError(ErrorCode::Format, …)`, v Pythonu `ValueError`, v C návratem chyby z vlastní funkce.
  Prázdný soubor (např. po pádu během zápisu) tak volající odmítne kontrolou délky.
  `max_size` 0 je dovolené (projde jen prázdný soubor).
- **Výsledek:** obsah (`readPrivateFile`), počet přečtených bajtů (`readPrivateFileInto`).
- **Chyby:** `NotFound` (Python `ApError` s `name == "NotFound"`) – soubor není (volající např.
  vygeneruje a uloží nový klíč); `Format` (Python `ap.FormatError`) – obsah nad mez; `Io` (Python
  `ApError` s `name == "Io"`) – symbolický odkaz (i s neexistujícím cílem), složka nebo jiný než běžný
  soubor, cizí vlastník nebo příliš široká
  práva, čtení selhalo. Text chyby nese cestu, nikdy obsah. Python bere cestu jako `str` nebo `pathlib.Path`.
- **Tajemství:** vektor z `readPrivateFile` se při zániku nenuluje – pro klíče použijte
  `readPrivateFileInto` do `SecretBytes::mutableView()` (nebo vektor po použití vynulujte
  `crypto::secureZero(v.data(), v.size())`). Při chybě může být buffer částečně přepsaný.
- **Log:** odmítnutý soubor (práva, odkaz, mez, chyba čtení) zapíše varování do kanálu
  `io.private_file` (cesta a důvod, nikdy obsah); chybějící soubor jen ladicí zprávu, úspěšné čtení
  nic. Log jde do loggeru procesu (`log::Logger::instance()`, viz [log](log.md)) – i při volání z C
a z Pythonu, protože funkce běží uvnitř knihovny (výchozí výstup loggeru; Python `logging` se nenapojuje); ladicí zprávy zapne
  `log::Logger::instance().setChannelLevel("io.private_file", log::Severity::Debug)`.
- **Co funkce nezaručují:** nekontrolují obsah (integritu ani původ – to je věc formátu souboru),
  nehlídají odkazy ve složkách nad souborem a nechrání před procesy téhož uživatele ani před správcem
  (root, Administrator).
- **Vlákna:** libovolné mimo audio a GUI (čte disk).

Úplný příklad „načti, a když klíč ještě není, vytvoř a ulož“:

```cpp
#include <ithaca/core/result.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/io/private_file.h>
#include <memory>
#include <string>
using namespace ithaca;

Result<crypto::SecretBytes> loadOrCreateKey(const std::string& path) {
    // Zámek proti druhému procesu, který by klíč vytvářel současně (drží se do konce funkce).
    Result<std::unique_ptr<io::FileLock>> lock = io::FileLock::acquire(path + ".lock");
    if (!lock.ok()) return lock.error();                             // Busy = jiný proces právě pracuje

    crypto::SecretBytes buffer(64);                                  // mez větší než klíč: delší soubor = Format
    Result<size_t> read = io::readPrivateFileInto(path, buffer.mutableView());
    if (read.ok()) {
        if (read.value() != 32) return makeError(ErrorCode::Format, "key file must have 32 bytes: " + path);
        return crypto::SecretBytes(buffer.view().first(32));
    }
    if (read.error().code != ErrorCode::NotFound) return read.error();   // Io / Format: fail-closed, nic nepřepisovat

    crypto::SecretBytes key(32);
    if (Status status = crypto::randomBytes(key.mutableView()); !status.ok()) return status;
    if (Status status = io::writePrivateFile(path, key.view()); !status.ok()) return status;
    return key;
}
```

```python
import os
from pathlib import Path
from ithaca import ap
from ithaca.ap import primitives

def load_or_create_key(path: Path) -> bytes:
    try:
        key = primitives.read_private_file(path, 64)
        if len(key) != 32:
            raise ValueError(f"{path}: klíč musí mít 32 B")   # vlastní chyba aplikace; poškozený soubor
                                                              # (i prázdný po pádu) smaže uživatel nebo shred_file
        return key
    except ap.FormatError:
        raise                                   # větší než mez – nepřepisovat
    except ap.ApError as error:
        if error.name != "NotFound":
            raise                               # Io: odkaz, cizí práva – fail-closed
    if os.name != "posix":
        raise RuntimeError(f"{path}: klíč chybí; na Windows ho vytvoří program v C++")
    key = os.urandom(32)                        # náhoda OS (CSPRNG)
    # Python nemá writePrivateFile. Klíč se zapíše celý do dočasného souboru (0600, O_EXCL) a teprve
    # pak se atomicky „přilinkuje“ na cílové jméno: os.link selže FileExistsError, když klíč mezitím
    # vytvořil jiný proces – nic se nepřepíše a čtenář nikdy nevidí poloviční soubor.
    temp = f"{path}.{os.getpid()}.tmp"
    fd = os.open(temp, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    try:
        with os.fdopen(fd, "wb") as handle:
            handle.write(key)
            handle.flush()
            os.fsync(handle.fileno())
        try:
            os.link(temp, path)                 # jiná OSError (FS bez pevných odkazů) jde volajícímu
        except FileExistsError:
            key = primitives.read_private_file(path, 64)   # souběh: platí klíč druhého procesu
            if len(key) != 32:
                raise ValueError(f"{path}: klíč musí mít 32 B")
    finally:
        os.unlink(temp)
    return key
```

### `shredFile`

- **Účel:** přepsat obsah souboru nulami, zapsat ho na disk (`fsync` / `FlushFileBuffers`) a soubor
  smazat – krok „smazat data“ při wipe.
- **Pravidla:**
  - symbolický odkaz (reparse point) ani jiný než běžný soubor se **nenásleduje ani nemaže**; cíl
    odkazu zůstane netknutý a vrátí se `Io`,
  - když přepis selže (např. soubor bez práva zápisu), soubor se **přesto smaže** a vrátí se chyba
    `Io`; když selže i smazání, kód je také `Io` a text chyby nese obě příčiny,
  - na POSIX se maže jen tentýž soubor, který byl přepsán (zařízení a inode se ověří před `unlink`),
  - chybějící soubor = `NotFound` (při mazání „všeho“ ho volající bere jako hotovo),
  - pevné odkazy (hard link): přepíše se obsah souboru, takže o data přijdou **všechna** jména téhož
    souboru; smaže se jen zadané jméno,
  - po odmítnutí odkazu zůstane odkaz i jeho cíl na místě; volající ho smaže sám (`std::filesystem::remove`
    smaže jen odkaz), pokud ho smazat chce.
- **Chyby:** `NotFound`, `Io`.
- **Log:** selhání (kromě `NotFound`) zapíše varování do kanálu `io.private_file`, úspěch ladicí zprávu.
- **Bezpečnost:** na SSD, v souborových systémech s kopírováním při zápisu (APFS, Btrfs, ZFS),
  v žurnálu a v zálohách (Time Machine, stínové kopie) může starý obsah fyzicky zůstat. Funkce je
  jen pojistka navíc; skutečnou ochranou je šifrování dat a zničení klíče.
- **Vlákna:** libovolné mimo audio a GUI.

C (čtení):

<!-- doc-check
void print_ap_error(const char* what);
const char* path;
-->
```c
/* print_ap_error: pomocná funkce volajícího, viz crypto.md (společné konvence C) */
#include <ithaca/ap/ap_c.h>
#include <stdio.h>

/* int32_t ap_read_private_file(const char* path, size_t max_size, ap_buffer* out_data); */
ap_buffer key = {0};
const int32_t rc = ap_read_private_file(path, 64, &key);
if (rc == AP_NOT_FOUND) { /* klíč chybí: C API ho nevytváří - nahlásit, vytvoří ho program v C++ */ }
else if (rc != AP_OK) print_ap_error("klíč");   /* AP_IO / AP_FORMAT: fail-closed */
else if (key.size != 32) fprintf(stderr, "klíč nemá 32 B\n");          /* délku kontroluje volající */
ap_buffer_free(&key);                                                    /* vynuluje */
```

Testy: `test_io_private_file_read_shred` (práva 0600 / 0400 / 0640 / 0604, symbolický odkaz, složka,
chybějící soubor, mez velikosti; skartace: obsah přepsaný nulami, soubor bez práva zápisu se smaže,
cíl odkazu zůstane).

Při wipe se chyba jednoho souboru zaznamená a pokračuje se dalšími – smazat co nejvíc je důležitější
než skončit u první chyby; na konci aplikace seznam selhání ukáže uživateli nebo zapíše do logu:

<!-- doc-check
#include <ithaca/io/private_file.h>
using namespace ithaca;
std::vector<std::string> files_to_wipe;
-->
```cpp
std::vector<Error> failures;
for (const std::string& path : files_to_wipe) {
    const Status status = io::shredFile(path);
    if (!status.ok() && status.code != ErrorCode::NotFound) failures.push_back(status);
}
```

```python
failures = []
for path in files_to_wipe:
    try:
        primitives.shred_file(path)
    except ap.ApError as error:
        if error.name != "NotFound":
            failures.append(error)
```

<!-- doc-check
#include <ithaca/ap/ap_c.h>
void print_ap_error(const char* what);
const char* path;
-->
```c
const int32_t rc = ap_shred_file(path);                       /* path: UTF-8, ukončený nulou */
if (rc != AP_OK && rc != AP_NOT_FOUND) print_ap_error("shred");
```

## Chyby

- Port `Vfs` a `IFileHandle` / `IFileWriter` hlásí chybu návratovou hodnotou (`false`, `nullptr`,
  `kind == None`) a anglickým textem v `*err`. Pomocné funkce vracejí `Result<T>` / `Status`:
  `NotFound` (soubor není nebo nejde otevřít), `Io` (čtení či zápis selhal), `InvalidArgument`
  (soubor větší než strop `max_bytes`, neplatný obrázek k uložení), `Format` (poškozená data),
  `Unsupported` (HEIC), `Internal` (kodek hodnotu neumí uložit).
- Žádná funkce nevyhazuje výjimku. nlohmann/json běží při čtení v režimu bez výjimek, zápis je
  obalený na hranici adaptéru.
- Čtení celého souboru do paměti má strop: `readAll` 64 MiB, `readBinaryJson` 1 GiB, `loadImage` 256 MiB.
- Zkrácený nebo poškozený binární JSON je vždy `Format` (test zkouší každé zkrácení).
  **Zkrácený PNG stb poznat nemusí** (kontrolní součty PNG neověřuje) a vrátí obrázek s chybějícími
  řádky; celistvost souborů mezi moduly proto hlídají otisky příloh ve vrstvě `artifact`.
- Binární dekodér nlohmann čte blok bajt po bajtu a vektor při tom roste: čtení pole 64 MiB jím trvá
  kolem 140 ms a krátkodobě zabere zhruba čtyřnásobek velikosti dat (258 MiB pro 64 MiB). **MessagePack
  se proto čte vlastní čtečkou `readMsgpack`** (6 ms, 67 MiB – hlídá `test_artifact_large` se stropem 2×);
  čtyřnásobek dál platí pro `decodeBinaryJson` z paměti a pro CBOR a BJData.
- `readMsgpack`: `InvalidArgument` (soubor nad `max_bytes`), `Io`, `Format` (poškozená či zkrácená data,
  vnoření nad 200 úrovní, data za koncem hodnoty). `hashFile`: `NotFound`, `Io`.
- `prefsFile`, `loadPrefsFile`, `savePrefsFile`: `InvalidArgument` (`AppDirs` bez platného identifikátoru
  aplikace), `Io`. Vadný obsah souboru předvoleb chyba není – čtení je tolerantní (`FlatJson`).
- `LayeredConfig`: `loadDefaults` `NotFound` (soubor výchozích hodnot chybí), `loadUser` chybějící soubor
  nehlásí, `setUser` `InvalidArgument` (nebyl volán `loadUser`, prázdný klíč) a `Io` (soubor i vrstva
  v paměti zůstanou beze změny). Čtecí metody nikdy nehlásí chybu – vracejí náhradní hodnotu.
- `workDirPath`, `prepareWorkDir`: `InvalidArgument` (jméno programu či položky prázdné, delší než 64
  bajtů, `.` nebo `..`, s oddělovačem cest `/` `\`, se znakem zakázaným na Windows `: * ? " < > |`,
  s řídicím znakem, s mezerou na začátku nebo s mezerou či tečkou na konci; mezera uvnitř jména je
  povolená, např. `Steinway D`), `Io`. `clearWorkDir`: `InvalidArgument`, když ve složce není značka `.ithaca-work` (nic se
  nesmaže), `Io`, když něco smazat nešlo. `Vfs` neumí mazat složky výslovně: prázdnou podsložku smaže
  adaptér disku, jiný adaptér ji smí nechat.
- `MemVfs::setCommitHook` vrací z `commit()` chybu se stejným kódem jako plný disk (`Io` z `writeAll`).
- Windows: přejmenování přes otevřený soubor používá `FileRenameInfoEx` s POSIX sémantikou (Windows 10
  1607+, NTFS), záložně `MoveFileEx`. **Na Windows to zatím nikdo nespustil.**

## Příklad

Stejný kód se překládá a spouští jako test `test_io_example` (`tests/io/example_io.cpp`).

```cpp
#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>
#include <ithaca/io/vfs.h>

#include <string>
#include <utility>
#include <vector>

// Ulozi vysledek kroku do slozky `dir`: citelne nastaveni (text JSON), body obliceje (binarni
// JSON s ciselnym polem) a nahled (PNG). Kod zna jen port Vfs - na disk pise pres nativeVfs(),
// v testu pres MemVfs.
ithaca::Status saveStepOutput(ithaca::io::Vfs& vfs, const std::string& dir,
                              const std::vector<float>& points_xy, const ithaca::io::Image& preview) {
    namespace io = ithaca::io;

    // 1. Maly citelny soubor: text JSON. Zapis je atomicky (docasny soubor + prejmenovani).
    io::Json settings = {{"model", "head"}, {"points", points_xy.size() / 2}};
    ithaca::Status status = io::writeJson(vfs, vfs.join(dir, "settings.json"), settings);
    if (!status.ok()) return status;

    // 2. Velka cisla: pole {dtype, shape, data} v binarnim JSON (vychozi kodek knihovny).
    io::NdArray array = io::makeArray<float>({points_xy.size() / 2, 2}, points_xy.data(), points_xy.size());
    ithaca::Result<io::Json> array_json = io::arrayToJson(std::move(array));
    if (!array_json.ok()) return array_json.error();
    io::Json document;
    document["points"] = array_json.take();
    const std::string points_path = vfs.join(dir, std::string("points") + io::binaryJsonExtension(io::kDefaultBinaryJsonCodec));
    status = io::writeBinaryJson(vfs, points_path, document);
    if (!status.ok()) return status;

    // 3. Obrazek: PNG, 8 bitu na kanal.
    return io::savePng(vfs, vfs.join(dir, "preview.png"), preview);
}

// Nacte body zpet. Chyba se vraci hodnotou (chybejici soubor, poskozena data, jiny typ pole).
ithaca::Result<std::vector<float>> loadPoints(ithaca::io::Vfs& vfs, const std::string& dir) {
    namespace io = ithaca::io;
    const std::string path = vfs.join(dir, std::string("points") + io::binaryJsonExtension(io::kDefaultBinaryJsonCodec));
    ithaca::Result<io::Json> document = io::readBinaryJson(vfs, path);
    if (!document.ok()) return document.error();
    if (!document.value().contains("points")) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "missing 'points' in " + path);
    }
    ithaca::Result<io::NdArray> array = io::arrayFromJson(std::move(document.value()["points"]));
    if (!array.ok()) return array.error();
    return io::arrayValues<float>(array.value());
}
```

### Příklad: nastavení aplikace

Konfigurace, předvolby a pracovní složka při startu aplikace. Stejný kód se překládá a spouští jako
test `test_io_example_settings` (`tests/io/example_settings.cpp`).

```cpp
#include <ithaca/core/result.h>
#include <ithaca/io/flat_json.h>
#include <ithaca/io/layered_config.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/prefs.h>
#include <ithaca/io/vfs.h>
#include <ithaca/io/work_dir.h>
#include <ithaca/util/config_dir.h>

#include <string>
#include <vector>

// Nastaveni aplikace pri startu.
struct AppSettings {
    std::string              bank_dir;      // konfigurace: kde lezi banky
    ithaca::io::AppPrefs     prefs;         // predvolby: jazyk a motiv
    std::vector<std::string> recent;        // predvolby: nedavne projekty
    std::string              cache_dir;     // pracovni slozka (smazatelna mezipamet) projektu
};

// Nacte nastaveni. `dirs` je spolecna slozka konfigurace (util::appDirs), `args` argumenty
// prikazove radky, `project_dir` slozka otevreneho projektu.
ithaca::Result<AppSettings> loadSettings(ithaca::io::Vfs& vfs, const ithaca::util::AppDirs& dirs,
                                         const std::vector<std::string>& args, const std::string& project_dir) {
    namespace io = ithaca::io;
    AppSettings settings;

    // 1. Konfigurace: vychozi hodnota v kodu -> soubor <app>.json -> promenna prostredi
    //    ITHACA_EDITOR_BANK_DIR -> prikazova radka --bank-dir=...
    io::LayeredConfig config;
    config.setDefault("bank_dir", "ithaca-banks");
    const ithaca::Result<std::string> user_file = ithaca::util::configFile(dirs, ".json");
    if (!user_file.ok()) return user_file.error();
    const ithaca::Status loaded = config.load(vfs, "", user_file.value(), "ITHACA_EDITOR");
    if (!loaded.ok()) return loaded;
    config.applyArguments(args);
    settings.bank_dir = config.getString("bank_dir");

    // 2. Predvolby: <app>.prefs.json; chybejici soubor (prvni spusteni) = vychozi hodnoty.
    const ithaca::Result<io::FlatJson> prefs_file = io::loadPrefsFile(vfs, dirs);
    if (!prefs_file.ok()) return prefs_file.error();
    settings.prefs = io::readPrefs(prefs_file.value());
    io::RecentList recent(6);
    recent.read(prefs_file.value(), "recent");
    settings.recent = recent.items();

    // 3. Pracovni slozka projektu: <projekt>/<app>-work, oznacena jako smazatelna mezipamet.
    ithaca::Result<std::string> cache = io::prepareWorkDir(vfs, project_dir, dirs.app);
    if (!cache.ok()) return cache.error();
    settings.cache_dir = cache.take();
    return settings;
}

// Ulozi predvolby (napr. po zmene jazyka nebo otevreni projektu). Zapis je atomicky.
ithaca::Status saveSettings(ithaca::io::Vfs& vfs, const ithaca::util::AppDirs& dirs, const AppSettings& settings) {
    namespace io = ithaca::io;
    io::FlatJsonWriter writer;
    io::writePrefs(writer, settings.prefs);
    io::RecentList recent(6);
    for (auto item = settings.recent.rbegin(); item != settings.recent.rend(); ++item) recent.push(*item);
    recent.write(writer, "recent");
    return io::savePrefsFile(vfs, dirs, writer);
}
```

## Hooky

Komponenta `io` nemá hooky hook vrstvy. Místem, kde se chování vyměňuje, je port **`io::Vfs`**:
kód dostane `Vfs&` a aplikace mu předá `nativeVfs()`, test `MemVfs` (nebo vlastní obal, který
například zdrží či odmítne vybrané volání). Druhým místem výměny je konstanta
`io::kDefaultBinaryJsonCodec`.
