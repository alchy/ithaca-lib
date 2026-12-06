// @component io
// @purpose   Vrstvena konfigurace nad plochym JSON: vychozi hodnoty, uzivatelsky soubor, prepsani z prostredi a argumentu.
// @depends   -
// @thread    worker
#include <ithaca/io/layered_config.h>

#include <ithaca/io/flat_json.h>
#include <ithaca/io/json_file.h>

#include <cerrno>
#include <cstdlib>
#include <set>

namespace ithaca::io {

namespace {

// Je text cele cislo, ktere se vejde do int64? (cely text, zadne mezery)
bool parseInt(const std::string& text, int64_t& out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno == ERANGE || end != text.c_str() + text.size()) return false;
    out = static_cast<int64_t>(value);
    return true;
}

// Prida do zapisovace hodnotu tak, aby soubor zustal citelny: bool a cele cislo jako literal,
// vse ostatni jako retezec (cteni pres FlatJson dava v obou pripadech stejny text).
void writeValue(FlatJsonWriter& writer, const std::string& key, const std::string& value) {
    int64_t number = 0;
    if (value == "true" || value == "false") {
        writer.b(key, value == "true");
    } else if (parseInt(value, number) && std::to_string(number) == value) {
        writer.i(key, number);
    } else {
        writer.str(key, value);
    }
}

// Klic, jak ho zapise uzivatel na prikazove radce: podtrzitko jako pomlcka.
std::string dashed(std::string key) {
    for (char& c : key) {
        if (c == '_') c = '-';
    }
    return key;
}

}  // namespace

const char* configLayerName(ConfigLayer layer) noexcept {
    switch (layer) {
        case ConfigLayer::None:     return "none";
        case ConfigLayer::Default:  return "default";
        case ConfigLayer::User:     return "user";
        case ConfigLayer::Override: return "override";
    }
    return "unknown";
}

std::string configEnvName(const std::string& prefix, const std::string& key) {
    std::string name = prefix + "_";
    for (const char c : key) {
        if (c >= 'a' && c <= 'z') {
            name += static_cast<char>(c - 'a' + 'A');
        } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            name += c;
        } else {
            name += '_';
        }
    }
    return name;
}

void LayeredConfig::setDefault(const std::string& key, const std::string& value) { defaults_[key] = value; }

Status LayeredConfig::loadDefaults(Vfs& vfs, const std::string& path) {
    const Result<FlatJson> file = FlatJson::load(vfs, path);
    if (!file.ok()) return file.error();
    for (const auto& [key, value] : file.value().all()) defaults_[key] = value;
    return okStatus();
}

Status LayeredConfig::loadUser(Vfs& vfs, const std::string& path) {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "user configuration path is empty");
    user_vfs_ = &vfs;
    user_path_ = path;
    user_.clear();
    if (vfs.stat(path).kind != FileKind::File) return okStatus();   // prvni spusteni: vrstva je prazdna
    const Result<FlatJson> file = FlatJson::load(vfs, path);
    if (!file.ok()) return file.error().code == ErrorCode::NotFound ? okStatus() : Status(file.error());
    user_ = file.value().all();
    return okStatus();
}

Status LayeredConfig::setUser(const std::string& key, const std::string& value) {
    if (user_vfs_ == nullptr) return makeError(ErrorCode::InvalidArgument, "LayeredConfig::setUser needs loadUser first");
    if (key.empty()) return makeError(ErrorCode::InvalidArgument, "configuration key is empty");

    Layer changed = user_;
    changed[key] = value;
    FlatJsonWriter writer;
    for (const auto& [name, text] : changed) writeValue(writer, name, text);
    const Status saved = writer.save(*user_vfs_, user_path_);
    if (!saved.ok()) return saved;   // soubor i vrstva v pameti zustavaji beze zmeny
    user_ = std::move(changed);
    return okStatus();
}

void LayeredConfig::setOverride(const std::string& key, const std::string& value) { overrides_[key] = value; }

size_t LayeredConfig::applyEnvironment(const std::string& prefix) {
    if (prefix.empty()) return 0;
    size_t count = 0;
    for (const std::string& key : keys()) {
        // getenv: cte se pri startu aplikace z jednoho vlakna (viz uvod hlavicky).
        const char* value = std::getenv(configEnvName(prefix, key).c_str());
        if (value == nullptr || value[0] == '\0') continue;
        overrides_[key] = value;
        ++count;
    }
    return count;
}

size_t LayeredConfig::applyArguments(const std::vector<std::string>& args) {
    const std::vector<std::string> known = keys();
    size_t count = 0;
    for (const std::string& arg : args) {
        const size_t equals = arg.find('=');
        if (arg.rfind("--", 0) != 0 || equals == std::string::npos || equals <= 2) continue;
        const std::string name = arg.substr(2, equals - 2);
        for (const std::string& key : known) {
            if (name == key || name == dashed(key)) {
                overrides_[key] = arg.substr(equals + 1);
                ++count;
                break;
            }
        }
    }
    return count;
}

Status LayeredConfig::load(Vfs& vfs, const std::string& default_file, const std::string& user_file, const std::string& env_prefix) {
    if (!default_file.empty()) {
        const Status status = loadDefaults(vfs, default_file);
        if (!status.ok()) return status;
    }
    if (!user_file.empty()) {
        const Status status = loadUser(vfs, user_file);
        if (!status.ok()) return status;
    }
    applyEnvironment(env_prefix);
    return okStatus();
}

const std::string* LayeredConfig::find(const std::string& key) const {
    for (const Layer* layer : {&overrides_, &user_, &defaults_}) {
        const auto found = layer->find(key);
        if (found != layer->end()) return &found->second;
    }
    return nullptr;
}

ConfigLayer LayeredConfig::layerOf(const std::string& key) const {
    if (overrides_.count(key) != 0) return ConfigLayer::Override;
    if (user_.count(key) != 0) return ConfigLayer::User;
    if (defaults_.count(key) != 0) return ConfigLayer::Default;
    return ConfigLayer::None;
}

std::string LayeredConfig::getString(const std::string& key, const std::string& fallback) const {
    const std::string* value = find(key);
    return value != nullptr ? *value : fallback;
}

int64_t LayeredConfig::getInt(const std::string& key, int64_t fallback) const {
    const std::string* value = find(key);
    int64_t number = 0;
    return (value != nullptr && parseInt(*value, number)) ? number : fallback;
}

double LayeredConfig::getNumber(const std::string& key, double fallback) const {
    const std::string* value = find(key);
    if (value == nullptr) return fallback;
    // Rozbor pres JSON: desetinna tecka bez ohledu na jazyk systemu (strtod se ridi LC_NUMERIC).
    const Json parsed = Json::parse(*value, nullptr, false);
    return parsed.is_number() ? parsed.get<double>() : fallback;
}

bool LayeredConfig::getBool(const std::string& key, bool fallback) const {
    const std::string* value = find(key);
    if (value == nullptr) return fallback;
    if (*value == "true" || *value == "1") return true;
    if (*value == "false" || *value == "0") return false;
    return fallback;
}

std::vector<std::string> LayeredConfig::keys() const {
    std::set<std::string> all;
    for (const Layer* layer : {&defaults_, &user_, &overrides_}) {
        for (const auto& [key, value] : *layer) all.insert(key);
    }
    return {all.begin(), all.end()};
}

}  // namespace ithaca::io
