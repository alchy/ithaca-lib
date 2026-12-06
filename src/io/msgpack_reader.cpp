// @component io
// @purpose   Cteni MessagePacku primo ze souboru: binarni blok se cte rovnou do ciloveho bufferu (bez mezikopie).
// @depends   -
// @thread    worker
//
// Dekoder nlohmann/json cte binarni blok bajt po bajtu do rostouciho vektoru: pole 64 MiB tak
// kratkodobe zabere ctyrnasobek (soubor v pameti + stara a nova kopie pri rustu). Tato ctecka
// cte soubor postupne pres malou vyrovnavaci pamet a blok "bin" nacte jednim ctenim do vektoru
// presne velikosti - nejvyssi spotreba je velikost dat plus desitky kB.
//
// Vstup je NEDUVERYHODNY: kazda delka se pred alokaci porovna se zbytkem souboru, hloubka
// vnoreni je omezena a za hodnotou nesmi nic zbyt. Vysledek je stejny jako u
// decodeBinaryJson(..., MessagePack) - hlida to test nad vsemi tvary hodnot a kazdym zkracenim.
#include <ithaca/io/json_file.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace ithaca::io {

namespace {

// Nejvetsi hloubka vnoreni poli a objektu (ochrana zasobniku pred poskozenym souborem).
constexpr int kMaxDepth = 200;
// Vyrovnavaci pamet pro drobne hodnoty; vetsi bloky se ctou primo do cile.
constexpr size_t kBufferBytes = 64 * 1024;

// Postupne cteni souboru s vyrovnavaci pameti.
class Input {
public:
    explicit Input(const IFileHandle& handle) : handle_(handle), size_(handle.size()), buffer_(kBufferBytes) {}

    // Kolik bajtu zbyva do konce souboru.
    uint64_t remaining() const { return size_ - position_; }

    // Selhalo cteni ze souboru (ne jen konec dat)?
    bool ioFailed() const { return io_failed_; }

    // Precte presne n bajtu; false = konec souboru nebo chyba cteni.
    bool read(void* out, size_t n) {
        if (n > remaining()) return false;
        uint8_t* target = static_cast<uint8_t*>(out);
        // Co uz lezi ve vyrovnavaci pameti.
        const size_t buffered = std::min(n, buffer_end_ - buffer_begin_);
        if (buffered > 0) {
            std::memcpy(target, buffer_.data() + buffer_begin_, buffered);
            buffer_begin_ += buffered;
            position_ += buffered;
            target += buffered;
            n -= buffered;
        }
        if (n == 0) return true;
        // Velky zbytek: rovnou ze souboru do cile.
        if (n >= buffer_.size()) {
            if (!handle_.readAt(position_, target, n)) {
                io_failed_ = true;
                return false;
            }
            position_ += n;
            return true;
        }
        // Maly zbytek: doplnit vyrovnavaci pamet.
        const size_t fill = static_cast<size_t>(std::min<uint64_t>(buffer_.size(), remaining()));
        if (!handle_.readAt(position_, buffer_.data(), fill)) {
            io_failed_ = true;
            return false;
        }
        buffer_begin_ = 0;
        buffer_end_ = fill;
        std::memcpy(target, buffer_.data(), n);
        buffer_begin_ = n;
        position_ += n;
        return true;
    }

    // Cele cislo bez znamenka o `width` bajtech, big-endian.
    bool readUnsigned(size_t width, uint64_t& out) {
        uint8_t bytes[8];
        if (!read(bytes, width)) return false;
        uint64_t value = 0;
        for (size_t i = 0; i < width; ++i) value = (value << 8) | bytes[i];
        out = value;
        return true;
    }

private:
    const IFileHandle&   handle_;
    uint64_t             size_;
    uint64_t             position_ = 0;       // pozice dalsiho neprecteneho bajtu
    std::vector<uint8_t> buffer_;
    size_t               buffer_begin_ = 0;
    size_t               buffer_end_ = 0;
    bool                 io_failed_ = false;
};

Error damaged() { return makeError(ErrorCode::Format, "invalid or truncated msgpack data"); }

Status readValue(Input& input, Json& out, int depth);

// Retezec o `length` bajtech.
Status readString(Input& input, uint64_t length, std::string& out) {
    if (length > input.remaining()) return damaged();
    out.resize(static_cast<size_t>(length));
    if (length > 0 && !input.read(out.data(), out.size())) return damaged();
    return okStatus();
}

// Binarni blok o `length` bajtech: jedna alokace presne velikosti, jedno cteni.
Status readBinary(Input& input, uint64_t length, std::vector<uint8_t>& out) {
    if (length > input.remaining()) return damaged();
    out.resize(static_cast<size_t>(length));
    if (length > 0 && !input.read(out.data(), out.size())) return damaged();
    return okStatus();
}

// Rozsireny typ (ext): bajt typu a blok; uklada se jako binarni hodnota s podtypem (jako nlohmann).
Status readExtension(Input& input, uint64_t length, Json& out) {
    uint64_t subtype = 0;
    if (!input.readUnsigned(1, subtype)) return damaged();
    std::vector<uint8_t> bytes;
    const Status status = readBinary(input, length, bytes);
    if (!status.ok()) return status;
    out = Json::binary(std::move(bytes), static_cast<uint8_t>(subtype));
    return okStatus();
}

Status readArray(Input& input, uint64_t count, Json& out, int depth) {
    if (depth >= kMaxDepth || count > input.remaining()) return damaged();   // kazdy prvek ma aspon 1 bajt
    out = Json::array();
    for (uint64_t i = 0; i < count; ++i) {
        Json item;
        const Status status = readValue(input, item, depth + 1);
        if (!status.ok()) return status;
        out.push_back(std::move(item));
    }
    return okStatus();
}

Status readMap(Input& input, uint64_t count, Json& out, int depth) {
    if (depth >= kMaxDepth || count > input.remaining() / 2) return damaged();   // klic + hodnota = aspon 2 bajty
    out = Json::object();
    for (uint64_t i = 0; i < count; ++i) {
        // Klic musi byt retezec (JSON jine klice nema).
        uint64_t type = 0;
        if (!input.readUnsigned(1, type)) return damaged();
        uint64_t length = 0;
        if (type >= 0xa0 && type <= 0xbf) {
            length = type & 0x1f;
        } else if (type == 0xd9 || type == 0xda || type == 0xdb) {
            if (!input.readUnsigned(size_t{1} << (type - 0xd9), length)) return damaged();
        } else {
            return damaged();
        }
        std::string key;
        Status status = readString(input, length, key);
        if (!status.ok()) return status;
        Json value;
        status = readValue(input, value, depth + 1);
        if (!status.ok()) return status;
        out[std::move(key)] = std::move(value);   // opakovany klic: plati posledni (jako nlohmann)
    }
    return okStatus();
}

Status readValue(Input& input, Json& out, int depth) {
    uint64_t type = 0;
    if (!input.readUnsigned(1, type)) return damaged();
    uint64_t number = 0;

    if (type <= 0x7f) {   // kladne male cislo
        out = type;
        return okStatus();
    }
    if (type <= 0x8f) return readMap(input, type & 0x0f, out, depth);
    if (type <= 0x9f) return readArray(input, type & 0x0f, out, depth);
    if (type <= 0xbf) {   // kratky retezec
        std::string text;
        const Status status = readString(input, type & 0x1f, text);
        if (status.ok()) out = std::move(text);
        return status;
    }
    if (type >= 0xe0) {   // zaporne male cislo
        out = static_cast<int64_t>(static_cast<int8_t>(type));
        return okStatus();
    }

    switch (type) {
        case 0xc0: out = nullptr; return okStatus();
        case 0xc2: out = false; return okStatus();
        case 0xc3: out = true; return okStatus();

        case 0xc4: case 0xc5: case 0xc6: {   // bin 8 / 16 / 32
            if (!input.readUnsigned(size_t{1} << (type - 0xc4), number)) return damaged();
            std::vector<uint8_t> bytes;
            const Status status = readBinary(input, number, bytes);
            if (status.ok()) out = Json::binary(std::move(bytes));
            return status;
        }
        case 0xc7: case 0xc8: case 0xc9:     // ext 8 / 16 / 32
            if (!input.readUnsigned(size_t{1} << (type - 0xc7), number)) return damaged();
            return readExtension(input, number, out);

        case 0xca: {   // float 32
            if (!input.readUnsigned(4, number)) return damaged();
            const uint32_t bits = static_cast<uint32_t>(number);
            float value = 0.0f;
            std::memcpy(&value, &bits, sizeof value);
            out = static_cast<double>(value);
            return okStatus();
        }
        case 0xcb: {   // float 64
            if (!input.readUnsigned(8, number)) return damaged();
            double value = 0.0;
            std::memcpy(&value, &number, sizeof value);
            out = value;
            return okStatus();
        }

        case 0xcc: case 0xcd: case 0xce: case 0xcf:   // uint 8 / 16 / 32 / 64
            if (!input.readUnsigned(size_t{1} << (type - 0xcc), number)) return damaged();
            out = number;
            return okStatus();

        case 0xd0:   // int 8
            if (!input.readUnsigned(1, number)) return damaged();
            out = static_cast<int64_t>(static_cast<int8_t>(number));
            return okStatus();
        case 0xd1:   // int 16
            if (!input.readUnsigned(2, number)) return damaged();
            out = static_cast<int64_t>(static_cast<int16_t>(number));
            return okStatus();
        case 0xd2:   // int 32
            if (!input.readUnsigned(4, number)) return damaged();
            out = static_cast<int64_t>(static_cast<int32_t>(number));
            return okStatus();
        case 0xd3:   // int 64
            if (!input.readUnsigned(8, number)) return damaged();
            out = static_cast<int64_t>(number);
            return okStatus();

        case 0xd4: case 0xd5: case 0xd6: case 0xd7: case 0xd8:   // fixext 1 / 2 / 4 / 8 / 16
            return readExtension(input, uint64_t{1} << (type - 0xd4), out);

        case 0xd9: case 0xda: case 0xdb: {   // str 8 / 16 / 32
            if (!input.readUnsigned(size_t{1} << (type - 0xd9), number)) return damaged();
            std::string text;
            const Status status = readString(input, number, text);
            if (status.ok()) out = std::move(text);
            return status;
        }

        case 0xdc: case 0xdd:   // array 16 / 32
            if (!input.readUnsigned(size_t{2} << (type - 0xdc), number)) return damaged();
            return readArray(input, number, out, depth);
        case 0xde: case 0xdf:   // map 16 / 32
            if (!input.readUnsigned(size_t{2} << (type - 0xde), number)) return damaged();
            return readMap(input, number, out, depth);

        default:   // 0xc1 se nepouziva
            return damaged();
    }
}

}  // namespace

Result<Json> readMsgpack(const IFileHandle& handle, uint64_t max_bytes) {
    if (handle.size() > max_bytes) {
        return makeError(ErrorCode::InvalidArgument, "msgpack data has " + std::to_string(handle.size()) +
                                                         " bytes, the limit is " + std::to_string(max_bytes));
    }
    Input input(handle);
    Json json;
    const Status status = readValue(input, json, 0);
    if (input.ioFailed()) return makeError(ErrorCode::Io, "cannot read msgpack data");
    if (!status.ok()) return status;
    if (input.remaining() != 0) return damaged();   // za hodnotou nesmi nic zbyt
    return json;
}

}  // namespace ithaca::io
