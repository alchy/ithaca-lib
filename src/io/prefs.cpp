// @component io
// @purpose   Cteni a zapis spolecnych predvoleb, seznam nedavnych polozek, soubor <app>.prefs.json.
// @depends   -
// @thread    worker
#include <ithaca/io/prefs.h>

#include <algorithm>

namespace ithaca::io {

AppPrefs readPrefs(const FlatJson& file, const AppPrefs& defaults) {
    AppPrefs prefs = defaults;
    const std::string language = file.str(kPrefLanguage);
    const std::string theme = file.str(kPrefTheme);
    if (!language.empty()) prefs.language = language;
    if (!theme.empty()) prefs.theme = theme;
    return prefs;
}

void writePrefs(FlatJsonWriter& writer, const AppPrefs& prefs) {
    writer.str(kPrefLanguage, prefs.language);
    writer.str(kPrefTheme, prefs.theme);
}

void RecentList::push(const std::string& item) {
    if (item.empty() || max_ == 0) return;
    items_.erase(std::remove(items_.begin(), items_.end(), item), items_.end());
    items_.insert(items_.begin(), item);
    if (items_.size() > max_) items_.resize(max_);
}

void RecentList::read(const FlatJson& file, const std::string& prefix) {
    items_.clear();
    for (size_t n = 0; n < max_; ++n) {
        const std::string value = file.str(prefix + "." + std::to_string(n));
        if (!value.empty()) items_.push_back(value);
    }
}

void RecentList::write(FlatJsonWriter& writer, const std::string& prefix) const {
    for (size_t n = 0; n < items_.size(); ++n) writer.str(prefix + "." + std::to_string(n), items_[n]);
}

Result<std::string> prefsFile(const util::AppDirs& dirs) { return util::configFile(dirs, kPrefsFileSuffix); }

Result<FlatJson> loadPrefsFile(Vfs& vfs, const util::AppDirs& dirs) {
    const Result<std::string> path = prefsFile(dirs);
    if (!path.ok()) return path.error();
    if (vfs.stat(path.value()).kind != FileKind::File) return FlatJson();   // prvni spusteni
    Result<FlatJson> file = FlatJson::load(vfs, path.value());
    if (!file.ok() && file.error().code == ErrorCode::NotFound) return FlatJson();   // zmizel mezi stat a ctenim
    return file;
}

Status savePrefsFile(Vfs& vfs, const util::AppDirs& dirs, const FlatJsonWriter& writer) {
    const Result<std::string> path = prefsFile(dirs);
    if (!path.ok()) return path.error();
    return writer.save(vfs, path.value());
}

}  // namespace ithaca::io
