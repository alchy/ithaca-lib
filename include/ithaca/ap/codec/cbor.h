// @component ap_codec
// @purpose   Deterministicke CBOR protokolu ap (RFC 8949, 4.2.1): hodnota, koder a prisny dekoder.
// @depends   core
// @thread    any
//
// Jen podmnozina, kterou protokol pouziva: nezaporna cela cisla (0 .. 2^64-1), bajty, text UTF-8,
// pole, mapy s textovymi klici a logicke hodnoty. Zadne tagy, zaporna ani desetinna cisla, null,
// neurcite delky.
//
// Koder vzdy vyda deterministicky tvar (nejkratsi zapis cisel a delek, klice map serazene podle
// bajtu zakodovaneho klice). Dekoder je PRISNY: cokoli mimo deterministicky tvar je chyba Format -
// delsi zapis cisla nebo delky, neurcita delka, neserazene nebo opakovane klice, klic, ktery neni
// text, neplatne UTF-8, neznamy typ, vnoreni hlubsi nez kCborMaxDepth, bajty za koncem polozky.
// Diky tomu ma kazda hodnota prave jeden zapis a prijate bajty lze porovnavat a hashovat.
//
// Proc vlastni kodek a ne nlohmann/json (io/json_file.h): jeho dekoder CBOR prijme i nekanonicke
// tvary, neurcite delky, tagy a opakovane klice a neda se zprisnit; koder neradi klice podle
// zakodovanych bajtu. Protokol prisnost potrebuje kvuli podpisum (docs/protocols/ap-protocol.md).
//
// Vlakno: libovolne mimo RT (alokace). Bez I/O.
#pragma once

#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::codec {

// Pohled na bajty jen pro cteni. Stejny typ jako crypto::ByteView.
using ByteView = std::span<const uint8_t>;

// Nejvetsi hloubka vnoreni poli a map pri dekodovani (polozka na vrchu ma hloubku 0).
inline constexpr int kCborMaxDepth = 8;

// Jedna hodnota CBOR. Mapa drzi dvojice (klic, hodnota); kazdy klic nejvys jednou.
// Po dekodovani jsou klice v poradi z drate (= deterministicke poradi).
class CborValue {
public:
    enum class Type : uint8_t { Unsigned, Bytes, Text, Array, Map, Boolean };

    // Cislo 0.
    CborValue() = default;

    // Tovarny. Text ma byt platne UTF-8 (koder to nekontroluje; dekoder protejsku by neplatny
    // text odmitl). Chybu nehlasi.
    static CborValue unsignedInteger(uint64_t value);
    static CborValue bytes(ByteView value);
    static CborValue text(std::string_view value);
    static CborValue boolean(bool value);
    static CborValue array();
    static CborValue map();

    Type type() const noexcept { return type_; }
    bool isUnsigned() const noexcept { return type_ == Type::Unsigned; }
    bool isBytes() const noexcept { return type_ == Type::Bytes; }
    bool isText() const noexcept { return type_ == Type::Text; }
    bool isArray() const noexcept { return type_ == Type::Array; }
    bool isMap() const noexcept { return type_ == Type::Map; }
    bool isBoolean() const noexcept { return type_ == Type::Boolean; }

    // Obsah. U jineho typu vraci 0 / prazdne / false - typ si volajici overi predem.
    uint64_t                    asUnsigned() const noexcept { return type_ == Type::Unsigned ? number_ : 0; }
    bool                        asBoolean() const noexcept { return type_ == Type::Boolean && number_ != 0; }
    const std::vector<uint8_t>& asBytes() const noexcept { return bytes_; }
    std::string_view            asText() const noexcept;

    // Je to retezec bajtu prave teto delky?
    bool isBytesOfSize(size_t size) const noexcept { return type_ == Type::Bytes && bytes_.size() == size; }

    // Pocet prvku pole nebo dvojic mapy (jinak 0).
    size_t size() const noexcept { return items_.size(); }
    // Prvek pole nebo hodnota i-te dvojice mapy. Index mimo rozsah je chyba programatora (assert).
    const CborValue& at(size_t index) const;
    // Klic i-te dvojice mapy.
    const std::string& keyAt(size_t index) const;

    // Pole: prida prvek na konec. U jineho typu nedela nic. Vraci *this (retezeni).
    CborValue& append(CborValue item);
    // Mapa: nastavi hodnotu klice (existujici klic prepise). U jineho typu nedela nic. Vraci *this.
    CborValue& set(std::string_view key, CborValue value);
    // Mapa: hodnota klice, nebo nullptr.
    const CborValue* find(std::string_view key) const noexcept;
    // Mapa ma prave tyto klice (zadny navic, zadny nechybi)? U jineho typu false.
    bool hasExactKeys(std::initializer_list<std::string_view> keys) const noexcept;

    // Prepise nulami obsah bajtu, textu a klicu cele hodnoty (rekurzivne pole a mapy) a hodnotu
    // vyprazdni na cislo 0. Pro stromy s tajemstvim (napr. seedy) pred zanikem - viz CborWipeGuard.
    // Nuluje jen pamet, kterou hodnota drzi ted: kopie po realokaci vektoru (append, set) ani kopie
    // hodnoty jinde nenuluje. Vlakno: vlastnik hodnoty. Chybu nehlasi.
    void wipe() noexcept;

private:
    friend struct CborAccess;   // dekoder sklada mapu bez hledani opakovanych klicu (uz je overil)

    Type                     type_ = Type::Unsigned;
    uint64_t                 number_ = 0;
    std::vector<uint8_t>     bytes_;    // Bytes; u Text bajty UTF-8
    std::vector<std::string> keys_;     // Map
    std::vector<CborValue>   items_;    // Array, Map
};

// RAII: pri zaniku zavola wipe() na hlidane hodnote - i na chybovych cestach (predcasny return,
// vyjimka). Hodnota musi zit dele nez strazce. Nekopirovatelny. Priklad:
//   Result<CborValue> decoded = decodeCbor(plaintext);
//   if (!decoded.ok()) return decoded.error();
//   CborWipeGuard wipe_decoded(decoded.value());   // seedy ve stromu se vynuluji pri kazdem navratu
class CborWipeGuard {
public:
    explicit CborWipeGuard(CborValue& value) noexcept : value_(value) {}
    ~CborWipeGuard() { value_.wipe(); }
    CborWipeGuard(const CborWipeGuard&) = delete;
    CborWipeGuard& operator=(const CborWipeGuard&) = delete;

private:
    CborValue& value_;
};

// Zakoduje hodnotu deterministicky. Chybu nehlasi.
std::vector<uint8_t> encodeCbor(const CborValue& value);

// Prisne dekoduje prave jednu polozku. Chyba: Format (viz uvod souboru).
Result<CborValue> decodeCbor(ByteView data);

}  // namespace ithaca::ap::codec
