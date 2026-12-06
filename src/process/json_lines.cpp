// @component process
// @purpose   Rozbor radku protokolu ithaca-job-events/1 na udalosti a stavba prikazu, bez vyjimek.
// @depends   -
// @thread    any
#include <ithaca/process/json_lines.h>

#include <utility>

namespace ithaca::process {

namespace {

// Cteni poli objektu bez vyjimek: pole spatneho typu nebo chybejici pole necha `out` beze zmeny.

void readString(const Json& object, const char* key, std::string& out) {
    auto it = object.find(key);
    if (it != object.end() && it->is_string()) out = it->get_ref<const std::string&>();
}

void readInt(const Json& object, const char* key, int64_t& out) {
    auto it = object.find(key);
    if (it == object.end()) return;
    if (it->is_number_integer()) out = it->get<int64_t>();
    else if (it->is_number_float()) out = static_cast<int64_t>(it->get<double>());
}

void readUnsigned(const Json& object, const char* key, uint64_t& out) {
    auto it = object.find(key);
    if (it == object.end()) return;
    if (it->is_number_unsigned()) out = it->get<uint64_t>();
    else if (it->is_number_integer() && it->get<int64_t>() >= 0) out = static_cast<uint64_t>(it->get<int64_t>());
}

void readBool(const Json& object, const char* key, bool& out) {
    auto it = object.find(key);
    if (it != object.end() && it->is_boolean()) out = it->get<bool>();
}

void readJson(const Json& object, const char* key, Json& out) {
    auto it = object.find(key);
    if (it != object.end()) out = *it;
}

}  // namespace

const char* jobEventTypeName(JobEventType type) noexcept {
    switch (type) {
        case JobEventType::Hello:    return "hello";
        case JobEventType::Progress: return "progress";
        case JobEventType::Log:      return "log";
        case JobEventType::State:    return "state";
        case JobEventType::Ack:      return "ack";
        case JobEventType::Result:   return "result";
        case JobEventType::Error:    return "error";
        case JobEventType::Text:     return "text";
        case JobEventType::Exited:   return "exited";
        case JobEventType::Stalled:  return "stalled";
    }
    return "unknown";
}

JobEvent parseEventLine(std::string_view line) {
    JobEvent event;
    event.type = JobEventType::Text;
    event.text = std::string(line);

    // Rychla cesta: radek protokolu zacina slozenou zavorkou.
    const size_t first = line.find_first_not_of(" \t");
    if (first == std::string_view::npos || line[first] != '{') return event;

    // Treti parametr false = pri chybe vrati "discarded" misto vyjimky.
    Json parsed = Json::parse(line.begin(), line.end(), nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) return event;
    auto name_it = parsed.find("event");
    if (name_it == parsed.end() || !name_it->is_string()) return event;
    const std::string& name = name_it->get_ref<const std::string&>();

    if (name == "hello") {
        event.type = JobEventType::Hello;
        readString(parsed, "protocol", event.protocol);
        readString(parsed, "job", event.job);
        readString(parsed, "worker_version", event.worker_version);
        readInt(parsed, "pid", event.pid);
        readJson(parsed, "capabilities", event.capabilities);
    } else if (name == "progress") {
        event.type = JobEventType::Progress;
        readString(parsed, "phase", event.phase);
        readString(parsed, "message", event.message);
        readInt(parsed, "done", event.done);
        readInt(parsed, "total", event.total);
    } else if (name == "log") {
        event.type = JobEventType::Log;
        event.level = "info";
        readString(parsed, "level", event.level);
        readString(parsed, "message", event.message);
    } else if (name == "state") {
        event.type = JobEventType::State;
        readUnsigned(parsed, "seq", event.seq);
        readUnsigned(parsed, "applied", event.applied);
        readUnsigned(parsed, "iteration", event.iteration);
        readString(parsed, "path", event.path);
        readJson(parsed, "data", event.data);
    } else if (name == "ack") {
        event.type = JobEventType::Ack;
        readUnsigned(parsed, "id", event.id);
        readBool(parsed, "ok", event.ok);
        readString(parsed, "error", event.error);
    } else if (name == "result") {
        event.type = JobEventType::Result;
        readString(parsed, "path", event.path);
        readJson(parsed, "data", event.data);
    } else if (name == "error") {
        event.type = JobEventType::Error;
        readString(parsed, "code", event.code);
        readString(parsed, "message", event.message);
        readString(parsed, "detail", event.detail);
        readBool(parsed, "fatal", event.fatal);
    } else {
        return event;   // neznama udalost: bere se jako text (novejsi proces, starsi knihovna)
    }
    event.raw = std::move(parsed);
    return event;
}

Json makeSetCommand(std::string key, Json value) {
    Json command = Json::object();
    command["cmd"] = "set";
    command["key"] = std::move(key);
    command["value"] = std::move(value);
    return command;
}

Json makeSyncCommand(Json state) {
    Json command = Json::object();
    command["cmd"] = "sync";
    command["state"] = std::move(state);
    return command;
}

Json makeRequestCommand(std::string what, Json args) {
    Json command = Json::object();
    command["cmd"] = "request";
    command["what"] = std::move(what);
    command["args"] = std::move(args);
    return command;
}

Json makeSimpleCommand(std::string name) {
    Json command = Json::object();
    command["cmd"] = std::move(name);
    return command;
}

std::string encodeLine(const Json& json) {
    // indent -1 = bez zalomeni; error_handler replace = neplatne UTF-8 se nahradi, bez vyjimky.
    return json.dump(-1, ' ', false, Json::error_handler_t::replace);
}

}  // namespace ithaca::process
