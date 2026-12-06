// @component io
// @purpose   Ciselne pole (dtype, shape, data) a jeho prevod do JSON s binarnim blokem (rozhodnuti D8).
// @depends   core
// @thread    any
//
// Velka pole (vrcholy site, body obliceje, obrazek) se do binarniho JSON ukladaji jako objekt
//
//   { "dtype": "float32", "shape": [10000, 68, 2], "data": <binarni blok> }
//
// Blok "data" je souvisly, po radcich (posledni rozmer se meni nejrychleji), little-endian.
// Knihovna cili jen na little-endian stroje (macOS arm64 / x86-64, Windows x86-64); prevod
// poradi bajtu se proto nedela a hlida ho static_assert v ndarray.cpp.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/json_file.h>

#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ithaca::io {

enum class DType : uint8_t { UInt8, Int8, UInt16, Int16, UInt32, Int32, UInt64, Int64, Float32, Float64 };

// Velikost jednoho prvku v bajtech. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
size_t dtypeSize(DType dtype) noexcept;
// Jmeno typu v souboru: "uint8", "float32", ... Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
const char* dtypeName(DType dtype) noexcept;
// Typ podle jmena. Vlakno: libovolne. Chyba: false = nezname jmeno (`out` se nezmeni).
bool dtypeFromName(std::string_view name, DType& out) noexcept;

// Typ prvku C++ -> DType (jen pro podporovane ciselne typy; jiny typ se neprelozi).
template <class T>
constexpr DType dtypeOf() noexcept {
    if constexpr (std::is_same_v<T, uint8_t>)  return DType::UInt8;
    else if constexpr (std::is_same_v<T, int8_t>)   return DType::Int8;
    else if constexpr (std::is_same_v<T, uint16_t>) return DType::UInt16;
    else if constexpr (std::is_same_v<T, int16_t>)  return DType::Int16;
    else if constexpr (std::is_same_v<T, uint32_t>) return DType::UInt32;
    else if constexpr (std::is_same_v<T, int32_t>)  return DType::Int32;
    else if constexpr (std::is_same_v<T, uint64_t>) return DType::UInt64;
    else if constexpr (std::is_same_v<T, int64_t>)  return DType::Int64;
    else if constexpr (std::is_same_v<T, float>)    return DType::Float32;
    else {
        static_assert(std::is_same_v<T, double>, "ndarray: nepodporovany typ prvku");
        return DType::Float64;
    }
}

// Ciselne pole v pameti: typ prvku, rozmery a souvisly blok bajtu.
struct NdArray {
    DType                 dtype = DType::UInt8;
    std::vector<uint64_t> shape;   // napr. {4096, 4096, 4}; prazdny = skalar (1 prvek)
    std::vector<uint8_t>  data;    // elementCount() * dtypeSize(dtype) bajtu, little-endian

    // Pocet prvku = soucin rozmeru. Vlakno: libovolne. Chybu nehlasi.
    uint64_t elementCount() const noexcept;
    // Odpovida velikost bloku dat typu a rozmerum? Vlakno: libovolne. Chybu nehlasi.
    bool consistent() const noexcept;
};

// Sestavi pole zkopirovanim `count` prvku typu T. Vlakno: libovolne mimo RT (alokuje).
// Chybu nehlasi; nesoulad `count` a `shape` odhali consistent() a arrayToJson().
template <class T>
NdArray makeArray(std::vector<uint64_t> shape, const T* values, size_t count) {
    NdArray array;
    array.dtype = dtypeOf<T>();
    array.shape = std::move(shape);
    array.data.resize(count * sizeof(T));
    if (count > 0) std::memcpy(array.data.data(), values, count * sizeof(T));
    return array;
}

// Zkopiruje prvky pole do vektoru typu T. Vlakno: libovolne mimo RT (alokuje).
// Chyby: InvalidArgument (pole ma jiny dtype nez T), Format (blok dat neodpovida rozmerum).
template <class T>
Result<std::vector<T>> arrayValues(const NdArray& array) {
    if (array.dtype != dtypeOf<T>()) {
        return makeError(ErrorCode::InvalidArgument, std::string("array has dtype ") + dtypeName(array.dtype) +
                                                         ", requested " + dtypeName(dtypeOf<T>()));
    }
    if (!array.consistent()) return makeError(ErrorCode::Format, "array data size does not match its shape");
    std::vector<T> values(static_cast<size_t>(array.elementCount()));
    if (!values.empty()) std::memcpy(values.data(), array.data.data(), array.data.size());
    return values;
}

// Prevede pole na objekt JSON {dtype, shape, data}. Blok dat se PRESUNE (zadna kopie); pole je
// po volani prazdne. Vlakno: libovolne mimo RT. Chyba: InvalidArgument (blok neodpovida rozmerum).
Result<Json> arrayToJson(NdArray&& array);
// Totez s kopii dat (pole zustane pouzitelne). Vlakno a chyba jako vyse.
Result<Json> arrayToJson(const NdArray& array);

// Je hodnota objekt tvaru {dtype, shape, data}? Vlakno: libovolne. Chybu nehlasi.
bool isArrayJson(const Json& json) noexcept;

// Prevede objekt JSON zpet na pole. Blok dat se z `json` PRESUNE (json pak nese prazdny blok).
// Vlakno: libovolne mimo RT. Chyba: Format (chybi pole, neznamy dtype, velikost bloku neodpovida).
Result<NdArray> arrayFromJson(Json&& json);
// Totez s kopii dat. Vlakno a chyba jako vyse.
Result<NdArray> arrayFromJson(const Json& json);

}  // namespace ithaca::io
