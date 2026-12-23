// @component ap_codec
// @purpose   Implementace deterministickeho koderu CBOR a prisneho dekoderu pro protokol ap.
// @depends   -
// @thread    any
#include <ithaca/ap/codec/cbor.h>

#include <ithaca/ap/codec/text.h>

#include <algorithm>
#include <atomic>
#include <cassert>
#include <utility>

namespace ithaca::ap::codec {

// Pristup dekoderu k vnitrku hodnoty: prida dvojici mapy bez hledani klice. Dekoder uz overil,
// ze klice striktne rostou, takze se neopakuji (a hledani by u velke mapy bylo kvadraticke).
struct CborAccess {
    static void appendEntry(CborValue& map, std::string_view key, CborValue value) {
        map.keys_.emplace_back(key);
        map.items_.push_back(std::move(value));
    }
};

namespace {

constexpr uint8_t kMajorUnsigned = 0;
constexpr uint8_t kMajorBytes = 2;
constexpr uint8_t kMajorText = 3;
constexpr uint8_t kMajorArray = 4;
constexpr uint8_t kMajorMap = 5;
constexpr uint8_t kSimpleFalse = 0xF4;
constexpr uint8_t kSimpleTrue = 0xF5;

// Hlavicka polozky: hlavni typ a cislo (hodnota nebo delka) v nejkratsim tvaru.
void writeHead(std::vector<uint8_t>& out, uint8_t major, uint64_t value) {
    const uint8_t top = static_cast<uint8_t>(major << 5);
    int extra_bytes = 0;
    if (value < 24) {
        out.push_back(static_cast<uint8_t>(top | value));
        return;
    }
    if (value <= 0xFFu) {
        out.push_back(top | 24);
        extra_bytes = 1;
    } else if (value <= 0xFFFFu) {
        out.push_back(top | 25);
        extra_bytes = 2;
    } else if (value <= 0xFFFFFFFFull) {
        out.push_back(top | 26);
        extra_bytes = 4;
    } else {
        out.push_back(top | 27);
        extra_bytes = 8;
    }
    for (int shift = (extra_bytes - 1) * 8; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

void encodeText(std::vector<uint8_t>& out, std::string_view text) {
    writeHead(out, kMajorText, text.size());
    out.insert(out.end(), text.begin(), text.end());
}

void encodeItem(std::vector<uint8_t>& out, const CborValue& value) {
    switch (value.type()) {
        case CborValue::Type::Unsigned:
            writeHead(out, kMajorUnsigned, value.asUnsigned());
            return;
        case CborValue::Type::Boolean:
            out.push_back(value.asBoolean() ? kSimpleTrue : kSimpleFalse);
            return;
        case CborValue::Type::Bytes:
            writeHead(out, kMajorBytes, value.asBytes().size());
            out.insert(out.end(), value.asBytes().begin(), value.asBytes().end());
            return;
        case CborValue::Type::Text:
            encodeText(out, value.asText());
            return;
        case CborValue::Type::Array:
            writeHead(out, kMajorArray, value.size());
            for (size_t i = 0; i < value.size(); ++i) encodeItem(out, value.at(i));
            return;
        case CborValue::Type::Map: {
            // Razeni podle bajtu zakodovaneho klice (RFC 8949, 4.2.1).
            std::vector<std::pair<std::vector<uint8_t>, size_t>> order;
            order.reserve(value.size());
            for (size_t i = 0; i < value.size(); ++i) {
                std::vector<uint8_t> encoded_key;
                encodeText(encoded_key, value.keyAt(i));
                order.emplace_back(std::move(encoded_key), i);
            }
            std::sort(order.begin(), order.end());
            writeHead(out, kMajorMap, value.size());
            for (const auto& [encoded_key, index] : order) {
                out.insert(out.end(), encoded_key.begin(), encoded_key.end());
                encodeItem(out, value.at(index));
            }
            return;
        }
    }
}

// Ctenar vstupu. Prvni chyba se zapamatuje; dalsi cteni uz nic nevraci.
class Reader {
public:
    explicit Reader(ByteView data) : data_(data) {}

    bool failed() const noexcept { return !error_.empty(); }
    const std::string& error() const noexcept { return error_; }
    bool atEnd() const noexcept { return position_ == data_.size(); }
    size_t position() const noexcept { return position_; }
    ByteView slice(size_t begin, size_t end) const { return data_.subspan(begin, end - begin); }

    void fail(const char* message) {
        if (error_.empty()) error_ = message;
    }

    // Vezme `count` bajtu, nebo ohlasi chybu a vrati prazdny pohled.
    ByteView take(uint64_t count) {
        if (failed()) return {};
        if (count > data_.size() - position_) {
            fail("input ends inside an item");
            return {};
        }
        const ByteView chunk = data_.subspan(position_, static_cast<size_t>(count));
        position_ += static_cast<size_t>(count);
        return chunk;
    }

    // Precte hlavicku: hlavni typ a cislo. Odmita neurcite delky, rezervovane hodnoty a cisla,
    // ktera nejsou v nejkratsim tvaru.
    bool head(uint8_t& major, uint64_t& value) {
        const ByteView initial = take(1);
        if (failed()) return false;
        major = static_cast<uint8_t>(initial[0] >> 5);
        const uint8_t info = initial[0] & 0x1F;
        if (info < 24) {
            value = info;
            return true;
        }
        if (info > 27) {
            fail("indefinite length or reserved value");
            return false;
        }
        const size_t size = static_cast<size_t>(1) << (info - 24);
        const ByteView raw = take(size);
        if (failed()) return false;
        value = 0;
        for (const uint8_t byte : raw) value = (value << 8) | byte;
        const uint64_t minimum = size == 1 ? 24 : (static_cast<uint64_t>(1) << (4 * size));
        if (value < minimum) {
            fail("number or length is not in the shortest form");
            return false;
        }
        return true;
    }

    CborValue item(int depth) {
        if (failed()) return {};
        if (depth > kCborMaxDepth) {
            fail("nesting is too deep");
            return {};
        }
        if (position_ < data_.size() && (data_[position_] == kSimpleFalse || data_[position_] == kSimpleTrue)) {
            return CborValue::boolean(take(1)[0] == kSimpleTrue);
        }
        uint8_t major = 0;
        uint64_t value = 0;
        if (!head(major, value)) return {};
        switch (major) {
            case kMajorUnsigned:
                return CborValue::unsignedInteger(value);
            case kMajorBytes: {
                const ByteView raw = take(value);
                if (failed()) return {};
                return CborValue::bytes(raw);
            }
            case kMajorText: {
                const ByteView raw = take(value);
                if (failed()) return {};
                const std::string_view text(reinterpret_cast<const char*>(raw.data()), raw.size());
                if (!isValidUtf8(text)) {
                    fail("text is not valid UTF-8");
                    return {};
                }
                return CborValue::text(text);
            }
            case kMajorArray: {
                CborValue array = CborValue::array();
                // Kazdy prvek ma aspon 1 bajt: delka nad zbytek vstupu je chyba hned (zadna velka alokace).
                if (value > data_.size() - position_) {
                    fail("input ends inside an item");
                    return {};
                }
                for (uint64_t i = 0; i < value && !failed(); ++i) array.append(item(depth + 1));
                return array;
            }
            case kMajorMap: {
                CborValue map = CborValue::map();
                if (value > (data_.size() - position_) / 2) {
                    fail("input ends inside an item");
                    return {};
                }
                ByteView previous_key;
                bool has_previous = false;
                for (uint64_t i = 0; i < value && !failed(); ++i) {
                    const size_t key_begin = position_;
                    const CborValue key = item(depth + 1);
                    if (failed()) break;
                    if (!key.isText()) {
                        fail("map key is not text");
                        break;
                    }
                    const ByteView encoded_key = slice(key_begin, position_);
                    if (has_previous && !std::lexicographical_compare(previous_key.begin(), previous_key.end(),
                                                                      encoded_key.begin(), encoded_key.end())) {
                        fail("map keys are not sorted or repeat");
                        break;
                    }
                    previous_key = encoded_key;
                    has_previous = true;
                    CborValue entry = item(depth + 1);
                    if (failed()) break;
                    CborAccess::appendEntry(map, key.asText(), std::move(entry));
                }
                return map;
            }
            default:
                fail("type is not used by the protocol");
                return {};
        }
    }

private:
    ByteView    data_;
    size_t      position_ = 0;
    std::string error_;
};

}  // namespace

CborValue CborValue::unsignedInteger(uint64_t value) {
    CborValue result;
    result.number_ = value;
    return result;
}

CborValue CborValue::bytes(ByteView value) {
    CborValue result;
    result.type_ = Type::Bytes;
    result.bytes_.assign(value.begin(), value.end());
    return result;
}

CborValue CborValue::text(std::string_view value) {
    CborValue result;
    result.type_ = Type::Text;
    result.bytes_.assign(value.begin(), value.end());
    return result;
}

CborValue CborValue::boolean(bool value) {
    CborValue result;
    result.type_ = Type::Boolean;
    result.number_ = value ? 1 : 0;
    return result;
}

CborValue CborValue::array() {
    CborValue result;
    result.type_ = Type::Array;
    return result;
}

CborValue CborValue::map() {
    CborValue result;
    result.type_ = Type::Map;
    return result;
}

std::string_view CborValue::asText() const noexcept {
    if (type_ != Type::Text) return {};
    return std::string_view(reinterpret_cast<const char*>(bytes_.data()), bytes_.size());
}

const CborValue& CborValue::at(size_t index) const {
    assert(index < items_.size() && "CborValue::at: index mimo rozsah");
    return items_[index];
}

const std::string& CborValue::keyAt(size_t index) const {
    assert(index < keys_.size() && "CborValue::keyAt: index mimo rozsah");
    return keys_[index];
}

CborValue& CborValue::append(CborValue item) {
    if (type_ == Type::Array) items_.push_back(std::move(item));
    return *this;
}

CborValue& CborValue::set(std::string_view key, CborValue value) {
    if (type_ != Type::Map) return *this;
    for (size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) {
            items_[i] = std::move(value);
            return *this;
        }
    }
    keys_.emplace_back(key);
    items_.push_back(std::move(value));
    return *this;
}

const CborValue* CborValue::find(std::string_view key) const noexcept {
    if (type_ != Type::Map) return nullptr;
    for (size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) return &items_[i];
    }
    return nullptr;
}

bool CborValue::hasExactKeys(std::initializer_list<std::string_view> keys) const noexcept {
    if (type_ != Type::Map || keys_.size() != keys.size()) return false;
    for (const std::string_view key : keys) {
        if (find(key) == nullptr) return false;
    }
    return true;
}

namespace {

// Nulovani, ktere prekladac nevynecha (volatile zapis + bariera); ap_codec nezavisi na crypto.
void zeroMemory(void* data, size_t size) noexcept {
    volatile unsigned char* out = static_cast<volatile unsigned char*>(data);
    for (size_t index = 0; index < size; ++index) out[index] = 0;
    std::atomic_signal_fence(std::memory_order_seq_cst);
}

}  // namespace

void CborValue::wipe() noexcept {
    if (!bytes_.empty()) zeroMemory(bytes_.data(), bytes_.size());
    for (std::string& key : keys_) {
        if (!key.empty()) zeroMemory(key.data(), key.size());
    }
    for (CborValue& item : items_) item.wipe();
    bytes_.clear();
    keys_.clear();
    items_.clear();
    number_ = 0;
    type_ = Type::Unsigned;
}

std::vector<uint8_t> encodeCbor(const CborValue& value) {
    std::vector<uint8_t> out;
    encodeItem(out, value);
    return out;
}

Result<CborValue> decodeCbor(ByteView data) {
    Reader reader(data);
    CborValue value = reader.item(0);
    if (!reader.failed() && !reader.atEnd()) reader.fail("bytes after the item");
    if (reader.failed()) return makeError(ErrorCode::Format, "CBOR: " + reader.error());
    return value;
}

}  // namespace ithaca::ap::codec
