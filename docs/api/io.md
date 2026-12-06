# `ithaca::io` – soubory a formáty (komponenta `io`)

Cíl CMake `ithaca::io` (STATIC). Staví na [`core`](core.md) a [`util`](util.md); nad ním stojí
[`artifact`](artifact.md).

## Účel

Jediná cesta aplikací a modulů k disku: port souborového systému `Vfs` se dvěma adaptéry (skutečný
disk, paměť pro testy), poziční čtení velkých souborů, zápis s atomickou záměnou, JSON v textu i
v binárním kódování, číselná pole a obrázky PNG/JPG.

Vychází z `ithaca-legacy` (`sdk/ports/io/vfs.*`, `sdk/io/file_handle.*`, `sdk/io/file_writer.*`,
`lib/adapters/io_native/`, `sdk/testkit/mem_vfs.h`, `lib/app/flat_json.*`). **Nepřenáší se** šifrování (`DecryptingFileHandle`)
a čtení a zápis WAV a převzorkování – ty podle návrhu (kap. 2.2) zůstávají v `ithaca-legacy-wlib`.

## Závislosti

- `core` (`Result`, `Status`), `util` (`u8path` – cesty UTF-8, i na Windows).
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
| `readAll`, `writeAll`, `readJson`, `writeJson`, `readBinaryJson`, `writeBinaryJson`, `loadImage`, `savePng` | libovolné mimo audio a GUI |
| `parseJson`, `dumpJson`, `encodeBinaryJson`, `decodeBinaryJson`, `arrayToJson`, `arrayFromJson`, `decodeImage`, `encodePng` | libovolné mimo RT (alokují; velká data trvají desítky ms) |
| `dtypeSize`, `dtypeName`, `binaryJsonCodecName`, `bytesPerPixel` | libovolné, `RT-SAFE` |

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/io/vfs.h` | port `Vfs`, `Stat`, `DirEntry`; `readAll`, `readText`, `writeAll`, `writeText`, `stem`, `lowerExt` |
| `ithaca/io/native_vfs.h` | `nativeVfs()` – adaptér skutečného disku |
| `ithaca/io/mem_vfs.h` | `MemVfs` – souborový systém v paměti pro testy (s řízeným selháním zápisu) |
| `ithaca/io/file_handle.h` | `IFileHandle` (poziční čtení), `openFileHandle`, `SequentialReader`, `replaceFile` |
| `ithaca/io/file_writer.h` | `IFileWriter` (dočasný soubor + přejmenování), `openFileWriter` |
| `ithaca/io/json_file.h` | `Json`, `parseJson`, `dumpJson`, `readJson`, `writeJson`; binární JSON: `BinaryJsonCodec`, `kDefaultBinaryJsonCodec`, `encodeBinaryJson`, `decodeBinaryJson`, `readBinaryJson`, `writeBinaryJson` |
| `ithaca/io/flat_json.h` | `FlatJson`, `FlatJsonWriter`, `jsonQuote` – plochý JSON nastavení s tolerantním čtením |
| `ithaca/io/ndarray.h` | `NdArray`, `DType`, `makeArray`, `arrayValues`, `arrayToJson`, `arrayFromJson` |
| `ithaca/io/image.h` | `Image`, `PixelFormat`, `loadImage`, `decodeImage`, `savePng`, `encodePng`, `makeImage` |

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

**`io::Image`** – obrázek v paměti (`Gray8`, `Rgb8`, `Rgba8`; řádky shora dolů, `stride` bajtů na
řádek). `loadImage` čte PNG a JPG a převádí do požadovaného formátu (výchozí RGBA). `savePng` zapisuje
8 bitů na kanál; **16bitové PNG knihovna nezapisuje** (stb to neumí, export jde přes Python).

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
- Binární dekodér nlohmann čte blok bajt po bajtu a vektor při tom roste: čtení pole 64 MiB trvá
  kolem 140 ms a krátkodobě zabere zhruba čtyřnásobek velikosti dat (naměřeno testem
  `test_artifact_large`: 258 MiB pro 64 MiB).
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

## Hooky

Komponenta `io` nemá hooky hook vrstvy. Místem, kde se chování vyměňuje, je port **`io::Vfs`**:
kód dostane `Vfs&` a aplikace mu předá `nativeVfs()`, test `MemVfs` (nebo vlastní obal, který
například zdrží či odmítne vybrané volání). Druhým místem výměny je konstanta
`io::kDefaultBinaryJsonCodec`.
