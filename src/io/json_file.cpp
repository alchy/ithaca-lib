// @component io
// @purpose   Adapter nlohmann/json: text JSON a binarni kodeky za jednim uzkym rozhranim.
// @depends   -
// @thread    worker
//
// Vyjimky nlohmann/json se sem nedostanou: cteni bezi v rezimu bez vyjimek (vysledek
// "discarded"), zapis je obaleny try/catch na hranici a vraci chybu hodnotou.
#include <ithaca/io/json_file.h>

#include <cctype>
#include <exception>
#include <memory>

namespace ithaca::io {

namespace {

// Vystup kodeku primo do IFileWriter (bez mezikopie cele zakodovane zpravy v pameti).
class WriterOutput final : public nlohmann::detail::output_adapter_protocol<uint8_t> {
public:
    explicit WriterOutput(IFileWriter& writer) : writer_(writer) {}

    void write_character(uint8_t c) override {
        buffer_[used_++] = c;
        if (used_ == sizeof buffer_) flush();
    }
    void write_characters(const uint8_t* data, std::size_t length) override {
        // Velky blok (binarni data pole) jde rovnou do souboru, drobne kousky pres vyrovnavaci pamet.
        if (length >= sizeof buffer_) {
            flush();
            if (!writer_.write(data, length)) failed_ = true;
            return;
        }
        for (std::size_t i = 0; i < length; ++i) write_character(data[i]);
    }
    // Zapise zbytek vyrovnavaci pameti.
    void flush() {
        if (used_ > 0 && !writer_.write(buffer_, used_)) failed_ = true;
        used_ = 0;
    }
    bool failed() const { return failed_; }

private:
    IFileWriter& writer_;
    uint8_t      buffer_[4096];
    std::size_t  used_ = 0;
    bool         failed_ = false;
};

// Vystup kodeku do vektoru v pameti.
class VectorOutput final : public nlohmann::detail::output_adapter_protocol<uint8_t> {
public:
    explicit VectorOutput(std::vector<uint8_t>& out) : out_(out) {}
    void write_character(uint8_t c) override { out_.push_back(c); }
    void write_characters(const uint8_t* data, std::size_t length) override { out_.insert(out_.end(), data, data + length); }

private:
    std::vector<uint8_t>& out_;
};

// Zakoduje hodnotu zvolenym kodekem do vystupu. JEDINE misto, ktere vola zapisove funkce kodeku.
Status encodeTo(const Json& json, BinaryJsonCodec codec,
                const std::shared_ptr<nlohmann::detail::output_adapter_protocol<uint8_t>>& output) {
    try {
        nlohmann::detail::binary_writer<Json, uint8_t> writer(output);
        switch (codec) {
            case BinaryJsonCodec::MessagePack: writer.write_msgpack(json); break;
            case BinaryJsonCodec::Cbor:        writer.write_cbor(json); break;
            // BJData: use_count = true, use_type = true (pole a binarni bloky s delkou predem).
            case BinaryJsonCodec::BjData:      writer.write_ubjson(json, true, true, true, true); break;
        }
    } catch (const std::exception& e) {
        return makeError(ErrorCode::Internal, std::string("cannot encode ") + binaryJsonCodecName(codec) + ": " + e.what());
    }
    return okStatus();
}

}  // namespace

// ---- text ---------------------------------------------------------------------------------

Result<Json> parseJson(std::string_view text) {
    // allow_exceptions = false: pri chybe vraci hodnotu "discarded".
    Json json = Json::parse(text.begin(), text.end(), nullptr, false);
    if (json.is_discarded()) return makeError(ErrorCode::Format, "invalid JSON text");
    return json;
}

std::string dumpJson(const Json& json, int indent) {
    return json.dump(indent, ' ', false, Json::error_handler_t::replace);
}

Result<Json> readJson(Vfs& vfs, const std::string& path, uint64_t max_bytes) {
    Result<std::string> text = readText(vfs, path, max_bytes);
    if (!text.ok()) return text.error();
    Result<Json> json = parseJson(text.value());
    if (!json.ok()) return makeError(ErrorCode::Format, "invalid JSON in " + path);
    return json;
}

Status writeJson(Vfs& vfs, const std::string& path, const Json& json, int indent) {
    return writeText(vfs, path, dumpJson(json, indent) + "\n");
}

// ---- binarni JSON -------------------------------------------------------------------------

const char* binaryJsonCodecName(BinaryJsonCodec codec) noexcept {
    switch (codec) {
        case BinaryJsonCodec::MessagePack: return "msgpack";
        case BinaryJsonCodec::Cbor:        return "cbor";
        case BinaryJsonCodec::BjData:      return "bjdata";
    }
    return "unknown";
}

const char* binaryJsonExtension(BinaryJsonCodec codec) noexcept {
    switch (codec) {
        case BinaryJsonCodec::MessagePack: return ".msgpack";
        case BinaryJsonCodec::Cbor:        return ".cbor";
        case BinaryJsonCodec::BjData:      return ".bjdata";
    }
    return "";
}

bool binaryJsonCodecFromPath(const std::string& path, BinaryJsonCodec& out) {
    const std::string ext = lowerExt(path);
    for (const BinaryJsonCodec codec : {BinaryJsonCodec::MessagePack, BinaryJsonCodec::Cbor, BinaryJsonCodec::BjData}) {
        if (ext == binaryJsonExtension(codec)) {
            out = codec;
            return true;
        }
    }
    return false;
}

Result<std::vector<uint8_t>> encodeBinaryJson(const Json& json, BinaryJsonCodec codec) {
    std::vector<uint8_t> bytes;
    const Status status = encodeTo(json, codec, std::make_shared<VectorOutput>(bytes));
    if (!status.ok()) return status;
    return bytes;
}

Status encodeBinaryJson(const Json& json, IFileWriter& writer, BinaryJsonCodec codec) {
    const auto output = std::make_shared<WriterOutput>(writer);
    const Status status = encodeTo(json, codec, output);
    if (!status.ok()) return status;
    output->flush();
    if (output->failed()) return makeError(ErrorCode::Io, std::string("cannot write ") + binaryJsonCodecName(codec) + " data");
    return okStatus();
}

Result<Json> decodeBinaryJson(const uint8_t* data, size_t size, BinaryJsonCodec codec) {
    // strict = true: za hodnotou nesmi nic zbyt; allow_exceptions = false: chyba = "discarded".
    Json json;
    try {
        switch (codec) {
            case BinaryJsonCodec::MessagePack: json = Json::from_msgpack(data, data + size, true, false); break;
            case BinaryJsonCodec::Cbor:        json = Json::from_cbor(data, data + size, true, false); break;
            case BinaryJsonCodec::BjData:      json = Json::from_bjdata(data, data + size, true, false); break;
        }
    } catch (const std::exception& e) {
        // Pojistka: i v rezimu bez vyjimek muze dojit pamet (std::bad_alloc u poskozene delky).
        return makeError(ErrorCode::Format, std::string("cannot decode ") + binaryJsonCodecName(codec) + ": " + e.what());
    }
    if (json.is_discarded()) {
        return makeError(ErrorCode::Format, std::string("invalid or truncated ") + binaryJsonCodecName(codec) + " data");
    }
    return json;
}

Result<Json> readBinaryJson(Vfs& vfs, const std::string& path, BinaryJsonCodec codec, uint64_t max_bytes) {
    if (codec == BinaryJsonCodec::MessagePack) {
        // Vlastni ctecka: blok dat jde ze souboru rovnou do ciloveho vektoru (viz msgpack_reader.cpp).
        std::string why;
        const std::shared_ptr<IFileHandle> handle = vfs.openRead(path, &why);
        if (!handle) return makeError(ErrorCode::NotFound, why.empty() ? "cannot open " + path : why);
        Result<Json> json = readMsgpack(*handle, max_bytes);
        if (!json.ok()) return makeError(json.error().code, json.error().message + " in " + path);
        return json;
    }
    Result<std::vector<uint8_t>> bytes = readAll(vfs, path, max_bytes);
    if (!bytes.ok()) return bytes.error();
    Result<Json> json = decodeBinaryJson(bytes.value().data(), bytes.value().size(), codec);
    if (!json.ok()) return makeError(ErrorCode::Format, json.error().message + " in " + path);
    return json;
}

Status writeBinaryJson(Vfs& vfs, const std::string& path, const Json& json, BinaryJsonCodec codec) {
    const std::string dir = vfs.parent(path);
    if (!dir.empty()) vfs.makeDirs(dir);
    std::string why;
    std::unique_ptr<IFileWriter> writer = vfs.openWrite(path, &why);
    if (!writer) return makeError(ErrorCode::Io, why.empty() ? "cannot create " + path : why);
    const Status status = encodeBinaryJson(json, *writer, codec);
    if (!status.ok()) {
        writer->abandon();
        return makeError(status.code, status.message + " (" + path + ")");
    }
    if (!writer->commit(&why)) return makeError(ErrorCode::Io, why.empty() ? "cannot commit " + path : why);
    return okStatus();
}

}  // namespace ithaca::io
