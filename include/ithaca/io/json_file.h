// @component io
// @purpose   Cteni a zapis JSON: citelny text a binarne kodovany JSON (MessagePack, CBOR, BJData).
// @depends   core
// @thread    worker
//
// JSON je nlohmann/json z 3rd-party (cil CMake ithaca::json). Zadna funkce odtud nevyhazuje
// vyjimku: vadny vstup vraci chybu Format.
//
// Binarni JSON (rozhodnuti D8) nese velka data: hodnota typu "binary" je blok bajtu ulozeny
// bez prevodu na text (viz io/ndarray.h pro ciselna pole). KTERY kodek se pouziva, urcuje jedine
// misto: kDefaultBinaryJsonCodec. Kazdy kodek ma vlastni priponu souboru, takze zmena vychoziho
// kodeku nerozbije cteni starych souboru (ctenar voli kodek podle pripony).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::io {

using Json = nlohmann::json;

// ---- text ---------------------------------------------------------------------------------

// Rozebere text JSON. Vlakno: libovolne mimo RT. Chyba: Format (neplatny JSON).
Result<Json> parseJson(std::string_view text);

// Prevede JSON na text. indent < 0 = jeden radek. Neplatne UTF-8 v retezcich se nahradi znakem
// U+FFFD (nikdy nevyhodi vyjimku); binarni hodnoty se vypisi jako pole cisel - velka binarni
// data proto do textu nepatri. Vlakno: libovolne mimo RT. Chybu nehlasi.
std::string dumpJson(const Json& json, int indent = 2);

// Nacte a rozebere textovy soubor JSON. Vlakno: libovolne mimo audio a GUI.
// Chyby: NotFound, InvalidArgument (soubor vetsi nez max_bytes), Io, Format.
Result<Json> readJson(Vfs& vfs, const std::string& path, uint64_t max_bytes = kDefaultReadLimit);

// Zapise JSON jako text s atomickou zamenou souboru. Vlakno: libovolne mimo audio a GUI. Chyba: Io.
Status writeJson(Vfs& vfs, const std::string& path, const Json& json, int indent = 2);

// ---- binarni JSON -------------------------------------------------------------------------

enum class BinaryJsonCodec : uint8_t { MessagePack, Cbor, BjData };

// JEDINE misto, ktere urcuje vychozi kodek binarniho JSON v cele knihovne.
inline constexpr BinaryJsonCodec kDefaultBinaryJsonCodec = BinaryJsonCodec::MessagePack;

// Vychozi strop velikosti binarniho souboru pri cteni do pameti (1 GiB).
inline constexpr uint64_t kBinaryJsonReadLimit = 1024ull * 1024 * 1024;

// Jmeno kodeku pro vypisy: "msgpack", "cbor", "bjdata". Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
const char* binaryJsonCodecName(BinaryJsonCodec codec) noexcept;
// Pripona souboru kodeku vcetne tecky: ".msgpack", ".cbor", ".bjdata". Vlakno: libovolne, RT-SAFE.
const char* binaryJsonExtension(BinaryJsonCodec codec) noexcept;
// Urci kodek podle pripony souboru (bez ohledu na velikost pismen).
// Vlakno: libovolne mimo RT. Chyba: false = neznama pripona (`out` se nezmeni).
bool binaryJsonCodecFromPath(const std::string& path, BinaryJsonCodec& out);

// Vrati se binarni blok po zakodovani a dekodovani zase jako binarni hodnota (is_binary())?
// true: MessagePack, CBOR. false: BJData - nlohmann/json 3.11.3 z bloku pri cteni udela pole
// cisel (16 B na prvek v pameti), takze pro velka pole (io/ndarray.h) je nepouzitelny.
// Vychozi kodek MUSI vracet true (hlida test). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
constexpr bool binaryJsonKeepsBinary(BinaryJsonCodec codec) noexcept { return codec != BinaryJsonCodec::BjData; }
static_assert(binaryJsonKeepsBinary(kDefaultBinaryJsonCodec), "vychozi kodek musi zachovavat binarni bloky");

// Zakoduje JSON do pameti. Vlakno: libovolne mimo RT. Chyba: Internal (kodek hodnotu neumi ulozit).
Result<std::vector<uint8_t>> encodeBinaryJson(const Json& json, BinaryJsonCodec codec = kDefaultBinaryJsonCodec);

// Zakoduje JSON primo do rozepsaneho souboru (bez mezikopie v pameti - vhodne pro velka pole).
// Vlakno: libovolne mimo audio a GUI. Chyby: Io (zapis selhal), Internal.
Status encodeBinaryJson(const Json& json, IFileWriter& writer, BinaryJsonCodec codec = kDefaultBinaryJsonCodec);

// Dekoduje binarni JSON z pameti; cely vstup musi byt prave jedna hodnota.
// Vlakno: libovolne mimo RT. Chyba: Format (poskozena nebo zkracena data).
Result<Json> decodeBinaryJson(const uint8_t* data, size_t size, BinaryJsonCodec codec = kDefaultBinaryJsonCodec);

// Precte MessagePack primo z otevreneho souboru. Binarni blok se cte jednim ctenim rovnou do
// ciloveho vektoru - nejvyssi spotreba pameti je velikost dat (dekodovani z pameti pres
// decodeBinaryJson potrebuje kratkodobe az ctyrnasobek). Vysledek je stejny jako u decodeBinaryJson.
// Vlakno: libovolne mimo audio a GUI. Chyby: InvalidArgument (soubor vetsi nez max_bytes), Io,
// Format (poskozena nebo zkracena data, vnoreni hlubsi nez 200, data za koncem hodnoty).
Result<Json> readMsgpack(const IFileHandle& handle, uint64_t max_bytes = kBinaryJsonReadLimit);

// Nacte a dekoduje soubor binarniho JSON (MessagePack pres readMsgpack, bez mezikopie souboru).
// Vlakno: libovolne mimo audio a GUI. Chyby: NotFound, InvalidArgument (vetsi nez max_bytes), Io, Format.
Result<Json> readBinaryJson(Vfs& vfs, const std::string& path, BinaryJsonCodec codec = kDefaultBinaryJsonCodec,
                            uint64_t max_bytes = kBinaryJsonReadLimit);

// Zapise binarni JSON s atomickou zamenou souboru. Vlakno: libovolne mimo audio a GUI.
// Chyby: Io, Internal.
Status writeBinaryJson(Vfs& vfs, const std::string& path, const Json& json,
                       BinaryJsonCodec codec = kDefaultBinaryJsonCodec);

}  // namespace ithaca::io
