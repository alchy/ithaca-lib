// @component artifact
// @purpose   Shrnuti obsahu artefaktu pro cloveka a prikazy dump / header / verify.
// @depends   io
// @thread    worker
#include <ithaca/artifact/inspect.h>

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/hash.h>
#include <ithaca/io/ndarray.h>

namespace ithaca::artifact {

namespace {

constexpr size_t kMaxStringLength = 200;
// Prilohy vetsi nez tento strop se pri vypisu nedekoduji (jen se uvede velikost).
constexpr uint64_t kDescribeLimit = 512ull * 1024 * 1024;

const char* kUsage =
    "usage: ithaca-artifact <command> <file>\n"
    "  dump <file>     readable JSON: header and a summary of attachments\n"
    "  header <file>   header only\n"
    "  verify <file>   full check of fingerprints and sizes\n";

}  // namespace

io::Json summarizeJson(const io::Json& value, size_t max_items) {
    if (value.is_binary()) {
        return {{"$binary", value.get_binary().size()}};
    }
    if (io::isArrayJson(value)) {
        io::Json summary = {{"dtype", value["dtype"]}, {"shape", value["shape"]}, {"bytes", value["data"].get_binary().size()}};
        return {{"$array", std::move(summary)}};
    }
    if (value.is_object()) {
        io::Json out = io::Json::object();
        for (auto it = value.begin(); it != value.end(); ++it) out[it.key()] = summarizeJson(it.value(), max_items);
        return out;
    }
    if (value.is_array()) {
        io::Json out = io::Json::array();
        size_t index = 0;
        for (const io::Json& item : value) {
            if (index == max_items) {
                out.push_back({{"$more", value.size() - max_items}});
                break;
            }
            out.push_back(summarizeJson(item, max_items));
            ++index;
        }
        return out;
    }
    if (value.is_string()) {
        const std::string& text = value.get_ref<const std::string&>();
        if (text.size() > kMaxStringLength) return text.substr(0, kMaxStringLength) + "...";
    }
    return value;
}

Result<io::Json> describe(io::Vfs& vfs, const std::string& path) {
    const Result<Snapshot> snapshot = open(vfs, path);
    if (!snapshot.ok()) return snapshot.error();

    io::Json out = io::Json::object();
    out["header"] = headerToJson(snapshot.value().header);
    out["attachments"] = io::Json::array();
    for (const OpenFile& file : snapshot.value().files) {
        io::Json item = {{"name", file.ref.name}, {"path", file.ref.path}, {"bytes", file.ref.bytes},
                         {"fingerprint", file.ref.fingerprint}, {"content", nullptr}};
        io::BinaryJsonCodec codec = io::kDefaultBinaryJsonCodec;
        if (io::binaryJsonCodecFromPath(file.ref.path, codec)) {
            item["codec"] = io::binaryJsonCodecName(codec);
            const Result<io::Json> content = readJsonAttachment(snapshot.value(), file.ref.name, kDescribeLimit);
            if (content.ok()) {
                item["content"] = summarizeJson(content.value());
            } else {
                item["error"] = errorText(content.error());
            }
        }
        out["attachments"].push_back(std::move(item));
    }
    return out;
}

int runCli(const std::vector<std::string>& args, io::Vfs& vfs, std::string& out, std::string& err) {
    if (args.size() != 2) {
        err += kUsage;
        return 2;
    }
    const std::string& command = args[0];
    const std::string& path = args[1];

    if (command == "dump") {
        const Result<io::Json> description = describe(vfs, path);
        if (!description.ok()) {
            err += "error: " + errorText(description.error()) + "\n";
            return 1;
        }
        out += io::canonicalJson(description.value(), 2) + "\n";
        return 0;
    }
    if (command == "header") {
        const Result<Header> header = readHeader(vfs, path);
        if (!header.ok()) {
            err += "error: " + errorText(header.error()) + "\n";
            return 1;
        }
        out += io::canonicalJson(headerToJson(header.value()), 2) + "\n";
        return 0;
    }
    if (command == "verify") {
        const Status status = validate(vfs, path);
        if (!status.ok()) {
            err += "FAILED " + path + ": " + errorText(status) + "\n";
            return 1;
        }
        const Result<Header> header = readHeader(vfs, path);
        if (!header.ok()) {
            err += "error: " + errorText(header.error()) + "\n";
            return 1;
        }
        uint64_t bytes = 0;
        for (const FileRef& file : header.value().files) bytes += file.bytes;
        out += "OK " + path + ": " + header.value().format + " v" + std::to_string(header.value().version) + ", revision " +
               std::to_string(header.value().revision) + ", " + stateName(header.value().status) + ", " +
               std::to_string(header.value().files.size()) + " attachment(s), " + std::to_string(bytes) + " bytes\n";
        return 0;
    }
    err += "unknown command '" + command + "'\n";
    err += kUsage;
    return 2;
}

}  // namespace ithaca::artifact
