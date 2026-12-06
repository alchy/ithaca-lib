// @component io
// @purpose   Prevod ciselneho pole NdArray na objekt JSON {dtype, shape, data} a zpet.
// @depends   -
// @thread    any
#include <ithaca/io/ndarray.h>

#include <bit>
#include <limits>
#include <utility>

namespace ithaca::io {

// Blok dat se uklada tak, jak lezi v pameti; format souboru je little-endian.
static_assert(std::endian::native == std::endian::little, "ithaca::io::NdArray predpoklada little-endian stroj");

namespace {

struct DTypeInfo {
    DType       dtype;
    const char* name;
    size_t      size;
};

constexpr DTypeInfo kDTypes[] = {
    {DType::UInt8, "uint8", 1},     {DType::Int8, "int8", 1},       {DType::UInt16, "uint16", 2},
    {DType::Int16, "int16", 2},     {DType::UInt32, "uint32", 4},   {DType::Int32, "int32", 4},
    {DType::UInt64, "uint64", 8},   {DType::Int64, "int64", 8},     {DType::Float32, "float32", 4},
    {DType::Float64, "float64", 8},
};

// Soucin rozmeru s ochranou proti preteceni; false = preteklo.
bool elementCountChecked(const std::vector<uint64_t>& shape, uint64_t& out) noexcept {
    uint64_t count = 1;
    for (const uint64_t dim : shape) {
        if (dim != 0 && count > std::numeric_limits<uint64_t>::max() / dim) return false;
        count *= dim;
    }
    out = count;
    return true;
}

// Spolecna cast arrayFromJson: precte dtype a shape (ne data).
Status readArrayHeader(const Json& json, NdArray& array) {
    if (!isArrayJson(json)) return makeError(ErrorCode::Format, "array object needs dtype (string), shape (array) and data (binary)");
    if (!dtypeFromName(json["dtype"].get_ref<const std::string&>(), array.dtype)) {
        return makeError(ErrorCode::Format, "unknown array dtype '" + json["dtype"].get_ref<const std::string&>() + "'");
    }
    array.shape.clear();
    for (const Json& dim : json["shape"]) {
        // Cele cislo se znamenkem i bez (literal v kodu je "signed", cislo z binarniho JSON "unsigned").
        if (!dim.is_number_integer() || (!dim.is_number_unsigned() && dim.get<int64_t>() < 0)) {
            return makeError(ErrorCode::Format, "array shape must contain non-negative integers");
        }
        array.shape.push_back(dim.get<uint64_t>());
    }
    return okStatus();
}

Status checkDataSize(const NdArray& array) {
    if (array.consistent()) return okStatus();
    return makeError(ErrorCode::Format, "array data has " + std::to_string(array.data.size()) +
                                            " bytes, which does not match its shape and dtype " + dtypeName(array.dtype));
}

}  // namespace

size_t dtypeSize(DType dtype) noexcept {
    for (const DTypeInfo& info : kDTypes) {
        if (info.dtype == dtype) return info.size;
    }
    return 0;
}

const char* dtypeName(DType dtype) noexcept {
    for (const DTypeInfo& info : kDTypes) {
        if (info.dtype == dtype) return info.name;
    }
    return "unknown";
}

bool dtypeFromName(std::string_view name, DType& out) noexcept {
    for (const DTypeInfo& info : kDTypes) {
        if (name == info.name) {
            out = info.dtype;
            return true;
        }
    }
    return false;
}

uint64_t NdArray::elementCount() const noexcept {
    uint64_t count = 0;
    return elementCountChecked(shape, count) ? count : 0;
}

bool NdArray::consistent() const noexcept {
    uint64_t count = 0;
    if (!elementCountChecked(shape, count)) return false;
    const uint64_t element = dtypeSize(dtype);
    if (element == 0 || count > std::numeric_limits<uint64_t>::max() / element) return false;
    return count * element == data.size();
}

Result<Json> arrayToJson(NdArray&& array) {
    if (!array.consistent()) {
        return makeError(ErrorCode::InvalidArgument, "array data size does not match its shape and dtype");
    }
    Json json = Json::object();
    json["dtype"] = dtypeName(array.dtype);
    json["shape"] = array.shape;
    json["data"] = Json::binary(std::move(array.data));
    array.data.clear();
    return json;
}

Result<Json> arrayToJson(const NdArray& array) {
    NdArray copy = array;
    return arrayToJson(std::move(copy));
}

bool isArrayJson(const Json& json) noexcept {
    if (!json.is_object()) return false;
    const auto dtype = json.find("dtype");
    const auto shape = json.find("shape");
    const auto data = json.find("data");
    return dtype != json.end() && dtype->is_string() && shape != json.end() && shape->is_array() &&
           data != json.end() && data->is_binary();
}

Result<NdArray> arrayFromJson(Json&& json) {
    NdArray array;
    const Status header = readArrayHeader(json, array);
    if (!header.ok()) return header;
    // Binarni hodnota nlohmann dedi z std::vector<uint8_t>: presun vektoru = zadna kopie dat.
    std::vector<uint8_t>& bytes = json["data"].get_binary();
    array.data = std::move(bytes);
    bytes.clear();
    const Status size = checkDataSize(array);
    if (!size.ok()) return size;
    return array;
}

Result<NdArray> arrayFromJson(const Json& json) {
    NdArray array;
    const Status header = readArrayHeader(json, array);
    if (!header.ok()) return header;
    const std::vector<uint8_t>& bytes = json["data"].get_binary();
    array.data = bytes;
    const Status size = checkDataSize(array);
    if (!size.ok()) return size;
    return array;
}

}  // namespace ithaca::io
