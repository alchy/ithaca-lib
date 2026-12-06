// @component artifact
// @purpose   Hlavicka artefaktu (rozbor, zapis), atomicky zapis revize s prilohami, konzistentni cteni, kontrola.
// @depends   core, util
// @thread    worker
#include <ithaca/artifact/artifact.h>

#include <ithaca/core/version.h>
#include <ithaca/util/crc32.h>
#include <ithaca/util/iso_time.h>

#include <cstdio>
#include <optional>
#include <set>
#include <utility>

namespace ithaca::artifact {

namespace {

// Kolikrat open() zkusi hlavicku precist znovu, kdyz mu zapisovatel uklidil prilohy pod rukama.
constexpr int kOpenAttempts = 8;
// Velikost bloku pri pocitani otisku prilohy (pamet nezavisi na velikosti souboru).
constexpr size_t kChunkBytes = 1024 * 1024;

// ---- drobne pomucky ---------------------------------------------------------------------------

// CRC-32 jako 8 hexadecimalnich znaku.
std::string hex8(uint32_t value) {
    char text[9];
    std::snprintf(text, sizeof text, "%08x", static_cast<unsigned>(value));
    return text;
}

// Zaklad jmen priloh: "eye.artifact.json" -> "eye", "eye.json" -> "eye", jinak cele jmeno.
std::string baseName(const std::string& filename) {
    for (const std::string suffix : {".artifact.json", ".json"}) {
        if (filename.size() > suffix.size() && filename.compare(filename.size() - suffix.size(), suffix.size(), suffix) == 0) {
            return filename.substr(0, filename.size() - suffix.size());
        }
    }
    return filename;
}

// Logicke jmeno prilohy: neprazdne, jen pismena, cislice, '_' a '-'.
bool isSafeName(const std::string& name) {
    if (name.empty() || name.size() > 64) return false;
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

// Pripona prilohy: prazdna, nebo tecka a pak pismena, cislice a tecky (".png", ".tar.gz").
bool isSafeExtension(const std::string& extension) {
    if (extension.empty()) return true;
    if (extension[0] != '.' || extension.size() < 2 || extension.size() > 16) return false;
    for (const char c : extension) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.';
        if (!ok) return false;
    }
    return true;
}

// Jmeno souboru prilohy z hlavicky: jen jmeno ve slozce hlavicky (zadne slozky, zadne "..").
bool isPlainFileName(const std::string& path) {
    if (path.empty() || path == "." || path == "..") return false;
    return path.find('/') == std::string::npos && path.find('\\') == std::string::npos;
}

// Cislo revize ze jmena souboru prilohy "<zaklad>.r<cislo>.<zbytek>"; nullopt = neni to nase priloha.
std::optional<uint64_t> revisionFromFileName(const std::string& filename, const std::string& base) {
    const std::string prefix = base + ".r";
    if (filename.compare(0, prefix.size(), prefix) != 0) return std::nullopt;
    size_t position = prefix.size();
    uint64_t revision = 0;
    size_t digits = 0;
    while (position < filename.size() && filename[position] >= '0' && filename[position] <= '9' && digits < 19) {
        revision = revision * 10 + static_cast<uint64_t>(filename[position] - '0');
        ++position;
        ++digits;
    }
    if (digits == 0 || position >= filename.size() || filename[position] != '.') return std::nullopt;
    return revision;
}

// Slozka, ve ktere lezi hlavicka (pro holy nazev souboru pracovni slozka).
std::string folderOf(io::Vfs& vfs, const std::string& path) {
    const std::string dir = vfs.parent(path);
    return dir.empty() ? vfs.cwd() : dir;
}

const FileRef* findFile(const Header& header, std::string_view name) {
    for (const FileRef& file : header.files) {
        if (file.name == name) return &file;
    }
    return nullptr;
}

// Lezi soubor prilohy na disku a ma velikost z hlavicky?
bool fileOnDisk(io::Vfs& vfs, const std::string& folder, const FileRef& file) {
    const io::Stat stat = vfs.stat(vfs.join(folder, file.path));
    return stat.kind == io::FileKind::File && stat.size == file.bytes;
}

// Otisk obsahu artefaktu: z otisku priloh a z pole data (viz docs/api/artifact.md).
std::string contentFingerprint(const Header& header) {
    uint32_t crc = 0;
    for (const FileRef& file : header.files) {
        const std::string line = file.name + "\n" + file.fingerprint + "\n" + std::to_string(file.bytes) + "\n";
        crc = util::crc32Update(crc, line.data(), line.size());
    }
    const std::string data = io::dumpJson(header.data, -1);
    crc = util::crc32Update(crc, data.data(), data.size());
    return "r" + std::to_string(header.revision) + "-" + hex8(crc);
}

// CRC-32 celeho souboru, cteno po castech.
bool crcOfHandle(const io::IFileHandle& handle, uint32_t& out) {
    std::vector<uint8_t> chunk(static_cast<size_t>(std::min<uint64_t>(kChunkBytes, handle.size())));
    uint32_t crc = 0;
    uint64_t offset = 0;
    while (offset < handle.size()) {
        const size_t take = static_cast<size_t>(std::min<uint64_t>(chunk.size(), handle.size() - offset));
        if (!handle.readAt(offset, chunk.data(), take)) return false;
        crc = util::crc32Update(crc, chunk.data(), take);
        offset += take;
    }
    out = crc;
    return true;
}

// Obal zapisovace prilohy: pocita otisk obsahu prubezne, behem zapisu.
class FingerprintWriter final : public io::IFileWriter {
public:
    explicit FingerprintWriter(io::IFileWriter& inner) : inner_(inner) {}

    bool write(const void* data, size_t n) override {
        if (!inner_.write(data, n)) {
            failed_ = true;
            return false;
        }
        crc_ = util::crc32Update(crc_, data, n);
        return true;
    }
    bool writeAt(uint64_t offset, const void* data, size_t n) override {
        rewritten_ = true;   // prubezny otisk uz neplati, spocita se znovu ze souboru
        if (!inner_.writeAt(offset, data, n)) {
            failed_ = true;
            return false;
        }
        return true;
    }
    uint64_t size() const override { return inner_.size(); }
    std::shared_ptr<io::IFileHandle> readBack() override { return inner_.readBack(); }
    // commit a abandon ridi artifact::write(), ne funkce, ktera prilohu plni.
    bool commit(std::string* err) override {
        if (err) *err = "attachment writer is committed by artifact::write";
        return false;
    }
    void abandon() override {}

    bool failed() const { return failed_; }

    // Otisk zapsaneho obsahu; false = obsah nejde precist zpet.
    bool fingerprint(uint32_t& out) {
        if (!rewritten_) {
            out = crc_;
            return true;
        }
        const std::shared_ptr<io::IFileHandle> handle = inner_.readBack();
        return handle != nullptr && crcOfHandle(*handle, out);
    }

private:
    io::IFileWriter& inner_;
    uint32_t         crc_ = 0;
    bool             rewritten_ = false;
    bool             failed_ = false;
};

// ---- rozbor hlavicky --------------------------------------------------------------------------

Error formatError(const std::string& what) { return makeError(ErrorCode::Format, "artifact header: " + what); }

// Nepovinny retezec: chybi = prazdny; jiny typ nez retezec = chyba.
Status readString(const io::Json& object, const char* key, std::string& out) {
    const auto found = object.find(key);
    if (found == object.end()) return okStatus();
    if (!found->is_string()) return formatError(std::string("field '") + key + "' must be a string");
    out = found->get<std::string>();
    return okStatus();
}

// Nepovinne nezaporne cele cislo: chybi = 0.
Status readUnsigned(const io::Json& object, const char* key, uint64_t& out) {
    const auto found = object.find(key);
    if (found == object.end()) return okStatus();
    const bool non_negative = found->is_number_unsigned() || (found->is_number_integer() && found->get<int64_t>() >= 0);
    if (!non_negative) return formatError(std::string("field '") + key + "' must be a non-negative integer");
    out = found->get<uint64_t>();
    return okStatus();
}

// Cele cislo, ktere se vejde do int (verze formatu).
Status readInt(const io::Json& object, const char* key, int& out) {
    uint64_t value = 0;
    const Status status = readUnsigned(object, key, value);
    if (!status.ok()) return status;
    if (value > 1000000000u) return formatError(std::string("field '") + key + "' is out of range");
    out = static_cast<int>(value);
    return okStatus();
}

// Pole objektu (inputs, files): chybi = prazdne.
Status readObjectArray(const io::Json& object, const char* key, const io::Json*& out) {
    out = nullptr;
    const auto found = object.find(key);
    if (found == object.end()) return okStatus();
    if (!found->is_array()) return formatError(std::string("field '") + key + "' must be an array");
    for (const io::Json& item : *found) {
        if (!item.is_object()) return formatError(std::string("items of '") + key + "' must be objects");
    }
    out = &*found;
    return okStatus();
}

// Zkrati zapis: pri chybe se z funkce vrati.
#define ITHACA_ARTIFACT_TRY(expression)                 \
    do {                                                \
        const Status try_status_ = (expression);        \
        if (!try_status_.ok()) return try_status_;      \
    } while (false)

Status parseHeaderJson(const io::Json& json, Header& header) {
    if (!json.is_object()) return formatError("the file is not a JSON object");

    // Verze tvaru hlavicky: bez ni (nebo s jinou) nevime, jak zbytek cist.
    if (!json.contains("artifact")) return formatError("missing field 'artifact' (this is not an artifact header)");
    int schema = 0;
    ITHACA_ARTIFACT_TRY(readInt(json, "artifact", schema));
    if (schema != kHeaderSchemaVersion) {
        return formatError("header schema version " + std::to_string(schema) + " is not supported (this library reads version " +
                           std::to_string(kHeaderSchemaVersion) + ")");
    }

    for (const char* required : {"format", "version", "revision", "status", "fingerprint"}) {
        if (!json.contains(required)) return formatError(std::string("missing field '") + required + "'");
    }
    ITHACA_ARTIFACT_TRY(readString(json, "format", header.format));
    if (header.format.empty()) return formatError("field 'format' is empty");
    ITHACA_ARTIFACT_TRY(readInt(json, "version", header.version));
    if (header.version < 1) return formatError("field 'version' must be 1 or more");
    ITHACA_ARTIFACT_TRY(readUnsigned(json, "revision", header.revision));
    if (header.revision < 1) return formatError("field 'revision' must be 1 or more");

    std::string status;
    ITHACA_ARTIFACT_TRY(readString(json, "status", status));
    if (status == "draft") {
        header.status = State::Draft;
    } else if (status == "final") {
        header.status = State::Final;
    } else {
        return formatError("field 'status' must be \"draft\" or \"final\", found \"" + status + "\"");
    }
    ITHACA_ARTIFACT_TRY(readString(json, "updated", header.updated));
    ITHACA_ARTIFACT_TRY(readString(json, "fingerprint", header.fingerprint));

    if (const auto producer = json.find("producer"); producer != json.end()) {
        if (!producer->is_object()) return formatError("field 'producer' must be an object");
        ITHACA_ARTIFACT_TRY(readString(*producer, "module", header.producer.module));
        ITHACA_ARTIFACT_TRY(readString(*producer, "module_version", header.producer.module_version));
        ITHACA_ARTIFACT_TRY(readString(*producer, "app", header.producer.app));
        ITHACA_ARTIFACT_TRY(readString(*producer, "lib", header.producer.lib));
    }

    const io::Json* inputs = nullptr;
    ITHACA_ARTIFACT_TRY(readObjectArray(json, "inputs", inputs));
    if (inputs != nullptr) {
        for (const io::Json& item : *inputs) {
            InputRef input;
            ITHACA_ARTIFACT_TRY(readString(item, "role", input.role));
            ITHACA_ARTIFACT_TRY(readString(item, "format", input.format));
            ITHACA_ARTIFACT_TRY(readInt(item, "version", input.version));
            ITHACA_ARTIFACT_TRY(readString(item, "path", input.path));
            ITHACA_ARTIFACT_TRY(readUnsigned(item, "revision", input.revision));
            ITHACA_ARTIFACT_TRY(readString(item, "fingerprint", input.fingerprint));
            header.inputs.push_back(std::move(input));
        }
    }

    const io::Json* files = nullptr;
    ITHACA_ARTIFACT_TRY(readObjectArray(json, "files", files));
    if (files != nullptr) {
        for (const io::Json& item : *files) {
            FileRef file;
            ITHACA_ARTIFACT_TRY(readString(item, "name", file.name));
            ITHACA_ARTIFACT_TRY(readString(item, "path", file.path));
            ITHACA_ARTIFACT_TRY(readUnsigned(item, "bytes", file.bytes));
            ITHACA_ARTIFACT_TRY(readString(item, "fingerprint", file.fingerprint));
            ITHACA_ARTIFACT_TRY(readString(item, "key", file.key));
            if (file.name.empty()) return formatError("an item of 'files' has no name");
            // Cesta prilohy je neduveryhodny vstup: jen jmeno souboru vedle hlavicky.
            if (!isPlainFileName(file.path)) {
                return formatError("attachment '" + file.name + "' has an invalid path (must be a file name next to the header)");
            }
            if (findFile(header, file.name) != nullptr) return formatError("attachment name '" + file.name + "' is repeated");
            header.files.push_back(std::move(file));
        }
    }

    if (const auto data = json.find("data"); data != json.end()) {
        if (!data->is_object()) return formatError("field 'data' must be an object");
        header.data = *data;
    }
    return okStatus();
}

}  // namespace

// ---- hlavicka -------------------------------------------------------------------------------

Result<Header> parseHeader(std::string_view text) {
    Result<io::Json> json = io::parseJson(text);
    if (!json.ok()) return formatError("the file is not valid JSON");
    Header header;
    const Status status = parseHeaderJson(json.value(), header);
    if (!status.ok()) return status;
    return header;
}

io::Json headerToJson(const Header& header) {
    io::Json json = io::Json::object();
    json["artifact"] = kHeaderSchemaVersion;
    json["format"] = header.format;
    json["version"] = header.version;
    json["revision"] = header.revision;
    json["status"] = stateName(header.status);
    json["updated"] = header.updated;
    json["fingerprint"] = header.fingerprint;
    json["producer"] = {{"module", header.producer.module},
                        {"module_version", header.producer.module_version},
                        {"app", header.producer.app},
                        {"lib", header.producer.lib}};
    json["inputs"] = io::Json::array();
    for (const InputRef& input : header.inputs) {
        json["inputs"].push_back({{"role", input.role},
                                  {"format", input.format},
                                  {"version", input.version},
                                  {"path", input.path},
                                  {"revision", input.revision},
                                  {"fingerprint", input.fingerprint}});
    }
    json["files"] = io::Json::array();
    for (const FileRef& file : header.files) {
        io::Json item = {{"name", file.name}, {"path", file.path}, {"bytes", file.bytes}, {"fingerprint", file.fingerprint}};
        if (!file.key.empty()) item["key"] = file.key;
        json["files"].push_back(std::move(item));
    }
    json["data"] = header.data.is_object() ? header.data : io::Json::object();
    return json;
}

namespace {

// Text hlavicky pro soubor. io::Json radi klice abecedne; hlavicka se ale cte i ocima, proto
// se hlavni pole vypisi v pevnem poradi (ordered_json drzi poradi vlozeni), odsazeni 2 mezery.
std::string headerText(const Header& header) {
    const io::Json sorted = headerToJson(header);
    nlohmann::ordered_json ordered;
    for (const char* key : {"artifact", "format", "version", "revision", "status", "updated", "fingerprint",
                            "producer", "inputs", "files", "data"}) {
        ordered[key] = sorted[key];
    }
    return ordered.dump(2, ' ', false, nlohmann::ordered_json::error_handler_t::replace) + "\n";
}

}  // namespace

Result<Header> readHeader(io::Vfs& vfs, const std::string& path) {
    Result<std::string> text = io::readText(vfs, path, kHeaderSizeLimit);
    if (!text.ok()) {
        if (text.error().code == ErrorCode::InvalidArgument) {
            return makeError(ErrorCode::Format, "artifact header is too large (over " + std::to_string(kHeaderSizeLimit) + " bytes): " + path);
        }
        return text.error();
    }
    Result<Header> header = parseHeader(text.value());
    if (!header.ok()) return makeError(ErrorCode::Format, header.error().message + " (" + path + ")");
    return header;
}

Status checkType(const Header& header, const ArtifactType& expected) {
    if (header.format != expected.format) {
        return makeError(ErrorCode::Format, "artifact has format '" + header.format + "', expected '" + expected.format + "'");
    }
    if (header.version < expected.version_min || header.version > expected.version_max) {
        return makeError(ErrorCode::Format, "artifact '" + header.format + "' has format version " + std::to_string(header.version) +
                                                ", this program reads versions " + std::to_string(expected.version_min) + " to " +
                                                std::to_string(expected.version_max));
    }
    return okStatus();
}

// ---- zapis ----------------------------------------------------------------------------------

Attachment jsonAttachment(std::string name, io::Json json, std::string key) {
    Attachment attachment;
    attachment.name = std::move(name);
    attachment.extension = io::binaryJsonExtension(io::kDefaultBinaryJsonCodec);
    attachment.key = std::move(key);
    // std::function musi jit kopirovat; velky dokument se proto drzi pres shared_ptr (bez kopie dat).
    const auto shared = std::make_shared<const io::Json>(std::move(json));
    attachment.write = [shared](io::IFileWriter& writer) { return io::encodeBinaryJson(*shared, writer, io::kDefaultBinaryJsonCodec); };
    return attachment;
}

Attachment bytesAttachment(std::string name, std::string extension, std::vector<uint8_t> bytes, std::string key) {
    Attachment attachment;
    attachment.name = std::move(name);
    attachment.extension = std::move(extension);
    attachment.key = std::move(key);
    const auto shared = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
    attachment.write = [shared](io::IFileWriter& writer) -> Status {
        if (!shared->empty() && !writer.write(shared->data(), shared->size())) {
            return makeError(ErrorCode::Io, "cannot write attachment bytes");
        }
        return okStatus();
    };
    return attachment;
}

Result<Header> write(io::Vfs& vfs, const std::string& path, Header header, const std::vector<Attachment>& attachments) {
    // -- kontrola vstupu (nez se cokoli zapise) --
    if (header.format.empty()) return makeError(ErrorCode::InvalidArgument, "artifact format is empty");
    if (header.version < 1) return makeError(ErrorCode::InvalidArgument, "artifact format version must be 1 or more");
    if (!header.data.is_object()) return makeError(ErrorCode::InvalidArgument, "artifact data must be a JSON object");
    if (io::dumpJson(header.data, -1).size() > kHeaderSizeLimit / 2) {
        return makeError(ErrorCode::InvalidArgument, "artifact data is too large for the header, move it to an attachment");
    }
    std::set<std::string> names;
    for (const Attachment& attachment : attachments) {
        if (!isSafeName(attachment.name)) {
            return makeError(ErrorCode::InvalidArgument, "invalid attachment name '" + attachment.name + "' (use letters, digits, '_' and '-')");
        }
        if (!isSafeExtension(attachment.extension)) {
            return makeError(ErrorCode::InvalidArgument, "invalid attachment extension '" + attachment.extension + "'");
        }
        if (!names.insert(attachment.name).second) {
            return makeError(ErrorCode::InvalidArgument, "attachment name '" + attachment.name + "' is repeated");
        }
        if (!attachment.write) return makeError(ErrorCode::InvalidArgument, "attachment '" + attachment.name + "' has no write function");
    }

    // -- predchozi revize: cislo a seznam priloh --
    const std::string folder = folderOf(vfs, path);
    vfs.makeDirs(folder);
    const std::string base = baseName(vfs.filename(path));
    const Result<Header> previous_result = readHeader(vfs, path);
    const Header* previous = previous_result.ok() ? &previous_result.value() : nullptr;

    // Nova revize je o jednu vyssi nez predchozi. Kdyz hlavicka chybi nebo je poskozena, cislo
    // se odvodi ze jmen priloh ve slozce, aby nova priloha neprepsala starou stejneho jmena.
    uint64_t last_revision = previous ? previous->revision : 0;
    for (const io::DirEntry& entry : vfs.list(folder)) {
        const std::optional<uint64_t> revision = revisionFromFileName(entry.name, base);
        if (revision && *revision > last_revision) last_revision = *revision;
    }
    header.revision = last_revision + 1;

    // -- krok 1: prilohy --
    header.files.clear();
    for (const Attachment& attachment : attachments) {
        const FileRef* old = previous ? findFile(*previous, attachment.name) : nullptr;

        // Stejny klic obsahu jako minule: priloha se vubec nezapisuje.
        if (old != nullptr && !attachment.key.empty() && old->key == attachment.key && fileOnDisk(vfs, folder, *old)) {
            header.files.push_back(*old);
            continue;
        }

        FileRef file;
        file.name = attachment.name;
        file.key = attachment.key;
        file.path = base + ".r" + std::to_string(header.revision) + "." + attachment.name + attachment.extension;
        std::string why;
        std::unique_ptr<io::IFileWriter> writer = vfs.openWrite(vfs.join(folder, file.path), &why);
        if (!writer) return makeError(ErrorCode::Io, why.empty() ? "cannot create attachment " + file.path : why);

        FingerprintWriter fingerprint_writer(*writer);
        const Status written = attachment.write(fingerprint_writer);
        if (!written.ok()) {
            writer->abandon();
            return makeError(written.code, "attachment '" + attachment.name + "': " + written.message);
        }
        uint32_t crc = 0;
        if (fingerprint_writer.failed() || !fingerprint_writer.fingerprint(crc)) {
            writer->abandon();
            return makeError(ErrorCode::Io, "cannot write attachment " + file.path);
        }
        file.bytes = writer->size();
        file.fingerprint = hex8(crc);

        // Stejny obsah jako minule: novy soubor se zahodi a hlavicka odkaze na stary.
        if (old != nullptr && old->fingerprint == file.fingerprint && old->bytes == file.bytes && fileOnDisk(vfs, folder, *old)) {
            writer->abandon();
            FileRef kept = *old;
            kept.key = attachment.key;
            header.files.push_back(std::move(kept));
            continue;
        }
        if (!writer->commit(&why)) return makeError(ErrorCode::Io, why.empty() ? "cannot commit attachment " + file.path : why);
        header.files.push_back(std::move(file));
    }

    // -- krok 2: hlavicka (timto prejmenovanim zacne nova revize platit) --
    header.updated = util::nowIso();
    if (header.producer.lib.empty()) header.producer.lib = core::versionString();
    header.fingerprint = contentFingerprint(header);
    const std::string text = headerText(header);
    if (text.size() > kHeaderSizeLimit) {
        return makeError(ErrorCode::InvalidArgument, "artifact header is too large (" + std::to_string(text.size()) + " bytes)");
    }
    const Status header_written = io::writeText(vfs, path, text);
    if (!header_written.ok()) return header_written;

    // -- krok 3: uklid priloh, na ktere neodkazuje nova ani predchozi hlavicka --
    // Ridi se ODKAZEM, ne cislem revize: nezmenena priloha nese stare cislo a musi zustat.
    // Chyba mazani nevadi (Windows: soubor ma nekdo otevreny) - zkusi se to pri pristim zapisu.
    std::set<std::string> keep;
    for (const FileRef& file : header.files) keep.insert(file.path);
    if (previous != nullptr) {
        for (const FileRef& file : previous->files) keep.insert(file.path);
    }
    for (const io::DirEntry& entry : vfs.list(folder)) {
        if (entry.kind != io::FileKind::File || keep.count(entry.name) != 0) continue;
        if (revisionFromFileName(entry.name, base)) vfs.remove(entry.path);
    }
    return header;
}

// ---- konzistentni cteni ---------------------------------------------------------------------

const OpenFile* Snapshot::find(std::string_view name) const {
    for (const OpenFile& file : files) {
        if (file.ref.name == name) return &file;
    }
    return nullptr;
}

Result<Snapshot> open(io::Vfs& vfs, const std::string& path) {
    const std::string folder = folderOf(vfs, path);
    uint64_t last_revision = 0;
    for (int attempt = 0; attempt < kOpenAttempts; ++attempt) {
        Result<Header> header = readHeader(vfs, path);
        if (!header.ok()) return header.error();

        Snapshot snapshot;
        snapshot.header = header.take();
        std::string missing;
        for (const FileRef& ref : snapshot.header.files) {
            std::shared_ptr<io::IFileHandle> handle = vfs.openRead(vfs.join(folder, ref.path));
            if (!handle) {
                missing = ref.path;
                break;
            }
            if (handle->size() != ref.bytes) {
                return makeError(ErrorCode::Format, "attachment " + ref.path + " has " + std::to_string(handle->size()) +
                                                        " bytes, the header says " + std::to_string(ref.bytes));
            }
            snapshot.files.push_back({ref, std::move(handle)});
        }
        if (missing.empty()) return snapshot;

        // Priloha chybi. Bud ji zapisovatel uklidil, protoze mezitim postoupil o dve revize
        // (pak je na disku novejsi hlavicka a zkusi se to znovu), nebo opravdu chybi.
        if (attempt > 0 && snapshot.header.revision == last_revision) {
            return makeError(ErrorCode::NotFound, "attachment " + missing + " of " + path + " is missing");
        }
        last_revision = snapshot.header.revision;
    }
    return makeError(ErrorCode::Busy, "artifact " + path + " is being rewritten faster than it can be opened");
}

Result<std::vector<uint8_t>> readAttachmentBytes(const Snapshot& snapshot, std::string_view name, uint64_t max_bytes) {
    const OpenFile* file = snapshot.find(name);
    if (file == nullptr) return makeError(ErrorCode::NotFound, "artifact has no attachment '" + std::string(name) + "'");
    const uint64_t size = file->handle->size();
    if (size > max_bytes) {
        return makeError(ErrorCode::InvalidArgument, "attachment " + file->ref.path + " has " + std::to_string(size) +
                                                         " bytes, the limit is " + std::to_string(max_bytes));
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (size > 0 && !file->handle->readAt(0, bytes.data(), bytes.size())) {
        return makeError(ErrorCode::Io, "cannot read attachment " + file->ref.path);
    }
    return bytes;
}

Result<io::Json> readJsonAttachment(const Snapshot& snapshot, std::string_view name, uint64_t max_bytes) {
    const OpenFile* file = snapshot.find(name);
    if (file == nullptr) return makeError(ErrorCode::NotFound, "artifact has no attachment '" + std::string(name) + "'");
    io::BinaryJsonCodec codec = io::kDefaultBinaryJsonCodec;
    if (!io::binaryJsonCodecFromPath(file->ref.path, codec)) {
        return makeError(ErrorCode::Unsupported, "attachment " + file->ref.path + " is not binary JSON");
    }
    Result<std::vector<uint8_t>> bytes = readAttachmentBytes(snapshot, name, max_bytes);
    if (!bytes.ok()) return bytes.error();
    Result<io::Json> json = io::decodeBinaryJson(bytes.value().data(), bytes.value().size(), codec);
    if (!json.ok()) return makeError(ErrorCode::Format, json.error().message + " in attachment " + file->ref.path);
    return json;
}

// ---- kontrola a aktualnost ------------------------------------------------------------------

Status validate(io::Vfs& vfs, const std::string& path, const ArtifactType* expected) {
    const Result<Snapshot> snapshot = open(vfs, path);
    if (!snapshot.ok()) return snapshot.error();
    const Header& header = snapshot.value().header;
    if (expected != nullptr) {
        const Status type = checkType(header, *expected);
        if (!type.ok()) return type;
    }
    for (const OpenFile& file : snapshot.value().files) {
        uint32_t crc = 0;
        if (!crcOfHandle(*file.handle, crc)) return makeError(ErrorCode::Io, "cannot read attachment " + file.ref.path);
        if (hex8(crc) != file.ref.fingerprint) {
            return makeError(ErrorCode::Format, "attachment " + file.ref.path + " is damaged: fingerprint " + hex8(crc) +
                                                    ", the header says " + file.ref.fingerprint);
        }
    }
    const std::string fingerprint = contentFingerprint(header);
    if (fingerprint != header.fingerprint) {
        return makeError(ErrorCode::Format, "artifact header was changed after writing: fingerprint " + fingerprint +
                                                ", the header says " + header.fingerprint);
    }
    return okStatus();
}

Freshness freshness(const Header* output, const std::vector<CurrentInput>& current_inputs) {
    if (output == nullptr) return Freshness::Missing;
    bool stale = false;

    // Kazdy vstup, ze ktereho vystup vznikl, musi dnes existovat se stejnym otiskem.
    for (const InputRef& used : output->inputs) {
        const Header* current = nullptr;
        bool listed = false;
        for (const CurrentInput& input : current_inputs) {
            if (input.role == used.role) {
                listed = true;
                current = input.header;
                break;
            }
        }
        if (!listed || current == nullptr) {
            stale = true;   // vstup zmizel
            continue;
        }
        if (current->format != used.format) return Freshness::Invalid;
        if (current->fingerprint != used.fingerprint || current->version != used.version) stale = true;
    }

    // Dnesni vstup, o kterem vystup nevi (pribyl po vypoctu).
    for (const CurrentInput& input : current_inputs) {
        if (input.header == nullptr) continue;
        bool known = false;
        for (const InputRef& used : output->inputs) {
            if (used.role == input.role) known = true;
        }
        if (!known) stale = true;
    }
    return stale ? Freshness::Stale : Freshness::Fresh;
}

InputRef makeInputRef(std::string role, std::string path, const Header& input) {
    InputRef ref;
    ref.role = std::move(role);
    ref.path = std::move(path);
    ref.format = input.format;
    ref.version = input.version;
    ref.revision = input.revision;
    ref.fingerprint = input.fingerprint;
    return ref;
}

const char* stateName(State state) noexcept { return state == State::Final ? "final" : "draft"; }

const char* freshnessName(Freshness freshness) noexcept {
    switch (freshness) {
        case Freshness::Missing: return "missing";
        case Freshness::Fresh:   return "fresh";
        case Freshness::Stale:   return "stale";
        case Freshness::Invalid: return "invalid";
    }
    return "unknown";
}

}  // namespace ithaca::artifact
