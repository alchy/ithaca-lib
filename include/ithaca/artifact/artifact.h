// @component artifact
// @purpose   Normalizovany soubor mezi moduly: mala hlavicka JSON + prilohy, atomicky zapis, konzistentni cteni.
// @depends   core, io
// @thread    worker
//
// Moduly se potkavaji JEN pres soubory (rozhodnuti D4, D5). Artefakt = maly citelny soubor
// hlavicky (text JSON) + prilohy s velkymi daty vedle nej. Hlavicka nese format, verzi,
// poradove cislo zapisu (revize), stav rozpracovano / hotovo, puvod a otisky.
//
// ZAPIS (write) je atomicky jako celek. Poradi:
//   1. prilohy     - kazda do docasneho souboru a prejmenovanim na "<zaklad>.r<revize>.<jmeno><pripona>";
//                    jmeno nese cislo revize, takze NIKDY neprepise soubor, na ktery odkazuje
//                    platna hlavicka,
//   2. hlavicka    - docasny soubor a prejmenovani; teprve timto krokem zacne nova revize platit,
//   3. uklid       - smazou se prilohy, na ktere neodkazuje nova ani predchozi hlavicka.
// Ctenar tak nikdy nevidi novou hlavicku se starou prilohou: bud celou starou revizi, nebo
// celou novou. Selze-li krok 1 nebo 2, plati dal predchozi revize.
//
// CTENI: readHeader() cte jen malou hlavicku (stav zalozek, sledovani zmen). open() k ni otevre
// vsechny prilohy; kdyz mezitim zapisovatel postoupil o dve revize a prilohy uklidil, open()
// hlavicku precte znovu a zkusi to s novou revizi.
//
// Vsechny funkce: libovolne vlakno mimo audio a GUI (blokuji na disku). Jeden artefakt smi
// zapisovat jen jeden zapisovatel; ctenaru muze byt libovolne mnoho.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/vfs.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::artifact {

// Verze tvaru samotne hlavicky (pole "artifact"). Jinou verzi readHeader odmitne chybou Format.
inline constexpr int kHeaderSchemaVersion = 1;
// Nejvetsi velikost souboru hlavicky. Pole "data" ma byt male (doporuceny strop 64 kB);
// vetsi data patri do prilohy.
inline constexpr uint64_t kHeaderSizeLimit = 1024 * 1024;

// Ocekavany format artefaktu a rozsah verzi, ktere program umi cist.
struct ArtifactType {
    std::string format;
    int version_min = 1;
    int version_max = 1;
};

// Stav vystupu: rozpracovano (bude se menit) / hotovo.
// (V navrhu "enum Status"; prejmenovano, aby se jmeno nesrazilo s ithaca::Status.)
enum class State : uint8_t { Draft, Final };

// Z ceho vystup vznikl: revize a otisk vstupniho artefaktu v okamziku vypoctu.
struct InputRef {
    std::string role;          // ucel vstupu v modulu, napr. "tracking"
    std::string format;
    int         version = 0;
    std::string path;          // informativni cesta ke vstupu (smi byt relativni)
    uint64_t    revision = 0;
    std::string fingerprint;
};

// Priloha, jak je zapsana v hlavicce.
struct FileRef {
    std::string name;          // logicke jmeno v ramci artefaktu, napr. "lid_curves"
    std::string path;          // jmeno souboru ve slozce hlavicky (bez slozek)
    uint64_t    bytes = 0;
    std::string fingerprint;   // CRC-32 obsahu, 8 hexadecimalnich znaku
    std::string key;           // nepovinny klic obsahu od zapisovatele (viz Attachment::key)
};

// Kdo soubor vytvoril.
struct Producer {
    std::string module;
    std::string module_version;
    std::string app;
    std::string lib;           // verze ithaca-lib; prazdne doplni write()
};

struct Header {
    std::string format;                    // jmeno formatu anglicky, napr. "ithaca-eye-fit"
    int         version = 0;               // verze formatu (>= 1)
    uint64_t    revision = 0;              // poradove cislo zapisu; prideluje write()
    State       status = State::Draft;
    std::string updated;                   // cas zapisu ISO 8601 UTC; doplni write()
    std::string fingerprint;               // otisk obsahu "r<revize>-<crc>"; pocita write()
    Producer    producer;
    std::vector<InputRef> inputs;
    std::vector<FileRef>  files;           // vyplni write()
    io::Json    data = io::Json::object(); // mala metadata modulu
};

// ---- hlavicka -------------------------------------------------------------------------------

// Rozebere text hlavicky. Vlakno: libovolne mimo RT.
// Chyba: Format (neni JSON, chybi povinne pole, spatny typ pole, neznama verze tvaru hlavicky).
Result<Header> parseHeader(std::string_view text);

// Prevede hlavicku na JSON (poradi poli jako v dokumentaci). Vlakno: libovolne mimo RT. Chybu nehlasi.
io::Json headerToJson(const Header& header);

// Otisk obsahu "r<revize>-<8 hex>" spocitany z hlavicky: z jmen, otisku a velikosti priloh
// (v poradi header.files) a z kanonickeho JSON pole data (io/hash.h). Zavazny postup je v
// docs/protocols/artifact-header.md. write() ho uklada do Header::fingerprint, validate()
// ho prepocitava. Vlakno: libovolne mimo RT. Chybu nehlasi.
std::string contentFingerprint(const Header& header);

// Precte JEN hlavicku (prilohy neotvira). Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound (soubor neni), Io, Format (poskozena nebo prilis velka hlavicka).
Result<Header> readHeader(io::Vfs& vfs, const std::string& path);

// Overi format a rozsah verzi. Vlakno: libovolne mimo RT.
// Chyba: Format s textem, co se cekalo a co v souboru je (jiny format, neznama verze).
Status checkType(const Header& header, const ArtifactType& expected);

// ---- zapis ----------------------------------------------------------------------------------

// Priloha k zapsani.
struct Attachment {
    std::string name;        // logicke jmeno: pismena, cislice, '_' a '-'; v artefaktu jedinecne
    std::string extension;   // pripona souboru vcetne tecky, napr. ".msgpack", ".png"
    // Nepovinny klic obsahu (napr. cislo verze dat v modulu). Kdyz je neprazdny a stejny jako
    // u predchozi revize, priloha se VUBEC nezapisuje (`write` se nezavola) a hlavicka odkaze
    // na stary soubor - tak se neprepisuje velke platno, ktere se nezmenilo.
    std::string key;
    // Zapise obsah prilohy. Vola se na vlakne, ktere vola artifact::write().
    std::function<Status(io::IFileWriter&)> write;
};

// Priloha s binarnim JSON ve vychozim kodeku knihovny (io::kDefaultBinaryJsonCodec).
// Vlakno: libovolne mimo RT. Chybu nehlasi (chyba kodovani se vrati az z write()).
Attachment jsonAttachment(std::string name, io::Json json, std::string key = {});

// Priloha z hotovych bajtu (napr. PNG). Vlakno: libovolne mimo RT. Chybu nehlasi.
Attachment bytesAttachment(std::string name, std::string extension, std::vector<uint8_t> bytes, std::string key = {});

// Zapise novou revizi artefaktu (poradi viz uvod souboru). Z `header` se pouzije format,
// version, status, producer, inputs a data; revizi, cas, otisky a seznam priloh doplni funkce.
// Priloha, jejiz obsah (otisk a velikost) se proti predchozi revizi nezmenil, se neprejmenuje
// a hlavicka odkaze na stary soubor. Vraci hlavicku tak, jak byla zapsana.
// Vlakno: libovolne mimo audio a GUI; jeden zapisovatel na artefakt.
// Chyby: InvalidArgument (prazdny format, verze < 1, spatne nebo opakovane jmeno prilohy,
// prilis velka hlavicka), Io (zapis selhal - plati dal predchozi revize), chyba z Attachment::write.
Result<Header> write(io::Vfs& vfs, const std::string& path, Header header,
                     const std::vector<Attachment>& attachments = {});

// ---- konzistentni cteni ---------------------------------------------------------------------

// Otevrena priloha.
struct OpenFile {
    FileRef ref;
    std::shared_ptr<io::IFileHandle> handle;
};

// Hlavicka a k ni patrici otevrene prilohy - vse z JEDNE revize.
struct Snapshot {
    Header header;
    std::vector<OpenFile> files;

    // Priloha podle logickeho jmena; nullptr = artefakt takovou nema. Vlakno: libovolne. Chybu nehlasi.
    const OpenFile* find(std::string_view name) const;
};

// Precte hlavicku a otevre vsechny jeji prilohy. Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound (hlavicka neni, nebo priloha chybi a hlavicka se nezmenila), Format
// (poskozena hlavicka, priloha ma jinou velikost nez v hlavicce), Io, Busy (zapisovatel
// prepisuje artefakt rychleji, nez ho jde otevrit - ani opakovane pokusy neuspely).
Result<Snapshot> open(io::Vfs& vfs, const std::string& path);

// Nacte prilohu s binarnim JSON (kodek podle pripony souboru). MessagePack se cte primo ze
// souboru (io::readMsgpack): pamet = velikost dat, ne jejich nasobek.
// Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound (artefakt takovou prilohu nema), Unsupported (pripona neni binarni JSON),
// InvalidArgument (priloha vetsi nez max_bytes), Io, Format.
Result<io::Json> readJsonAttachment(const Snapshot& snapshot, std::string_view name,
                                    uint64_t max_bytes = io::kBinaryJsonReadLimit);

// Nacte prilohu jako bajty. Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound, InvalidArgument (vetsi nez max_bytes), Io.
Result<std::vector<uint8_t>> readAttachmentBytes(const Snapshot& snapshot, std::string_view name,
                                                 uint64_t max_bytes = io::kBinaryJsonReadLimit);

// ---- kontrola a aktualnost ------------------------------------------------------------------

// Uplna kontrola (testy, prikazova radka, podezreni na poskozeni): otevre prilohy, prepocita
// jejich otisky i otisk hlavicky. `expected` == nullptr = format a verze se nekontroluje.
// Prilohy se ctou po castech (pamet nezavisi na velikosti). Vlakno: libovolne mimo audio a GUI.
// Chyby: jako open() a checkType(); Format s popisem, ktery otisk nebo velikost nesedi.
Status validate(io::Vfs& vfs, const std::string& path, const ArtifactType* expected = nullptr);

// Je vystup aktualni vuci vstupum?
enum class Freshness : uint8_t {
    Missing,   // vystup neexistuje
    Fresh,     // vznikl presne z dnesnich vstupu
    Stale,     // nektery vstup se od vypoctu zmenil, zmizel nebo pribyl
    Invalid,   // vystup odkazuje na vstup jineho formatu, nez jaky tam dnes lezi
};

// Dnesni stav jednoho vstupu: role a jeho hlavicka (nullptr = vstup neexistuje).
struct CurrentInput {
    std::string   role;
    const Header* header = nullptr;
};

// Porovna otisky ulozene ve vystupu s hlavickami dnesnich vstupu. POUZE porovnani retezcu z
// hlavicek - nic se necte z disku a nic se nepocita. `output` == nullptr = vystup neexistuje.
// Vlakno: libovolne mimo RT. Chybu nehlasi.
Freshness freshness(const Header* output, const std::vector<CurrentInput>& current_inputs);

// Sestavi odkaz na vstup z jeho hlavicky (to, co si modul zapise do Header::inputs).
// Vlakno: libovolne mimo RT. Chybu nehlasi.
InputRef makeInputRef(std::string role, std::string path, const Header& input);

// Jmeno stavu v souboru: "draft" / "final". Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
const char* stateName(State state) noexcept;
// Jmeno aktualnosti pro vypisy: "missing", "fresh", "stale", "invalid". Vlakno: libovolne, RT-SAFE.
const char* freshnessName(Freshness freshness) noexcept;

}  // namespace ithaca::artifact
