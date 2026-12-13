// @component util
// @purpose   Urceni a priprava spolecne slozky konfigurace a skladani jmen souboru aplikace.
// @depends   -
// @thread    any
#include <ithaca/util/config_dir.h>

#include <ithaca/util/iso_time.h>
#include <ithaca/util/utf8_path.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace ithaca::util {

namespace fs = std::filesystem;

namespace {

// Hodnota promenne prostredi; prazdny retezec, kdyz neni nastavena.
std::string envValue(const char* name) {
    const char* value = std::getenv(name);
    return (value && *value) ? std::string(value) : std::string();
}

// Spoji slozku a jmeno do cesty v UTF-8.
std::string joinPath(const std::string& dir, const std::string& name) {
    return u8str(u8path(dir) / u8path(name));
}

// Vytvori slozku a overi zapis zkusebnim souborem. Prazdny vysledek = v poradku,
// jinak anglicky popis problemu.
std::string tryDirectory(const std::string& dir) {
    if (dir.empty()) return "location unknown (environment variable not set)";
    const fs::path path = u8path(dir);
    std::error_code ec;
    fs::create_directories(path, ec);
    if (ec) return "cannot create " + dir + ": " + ec.message();

    // Jmeno zkusebniho souboru je jedinecne (cas v mikrosekundach), aby si dva soucasne
    // startujici procesy zkusebni soubor navzajem nesmazaly.
    char probe_name[64];
    std::snprintf(probe_name, sizeof(probe_name), ".write-test-%llu", static_cast<unsigned long long>(nowMicros()));
    const fs::path probe = path / probe_name;
    bool written = false;
    {
        std::ofstream file(probe, std::ios::trunc);
        file << "ok";
        file.flush();
        written = file.good();
    }
    fs::remove(probe, ec);
    if (!written) return "cannot write to " + dir;
    return {};
}

// Kontrola pripony jmena souboru nebo podslozky. Prazdny vysledek = v poradku.
// Pripona zacina teckou; tecka v identifikatoru aplikace byt nesmi, takze cast jmena pred prvni
// teckou je vzdy presne identifikator a dve aplikace se nemohou potkat na stejnem jmene.
std::string checkSuffix(const std::string& suffix) {
    if (suffix.size() < 2) return "suffix is empty";
    if (suffix[0] != '.') return "suffix must start with '.'";
    if (suffix.find('/') != std::string::npos || suffix.find('\\') != std::string::npos) {
        return "suffix must not contain a path separator";
    }
    if (suffix.find("..") != std::string::npos) return "suffix must not contain '..'";
    return {};
}

// Kontrola struktury AppDirs pred vydanim cesty. Prazdny vysledek = v poradku.
std::string checkDirs(const AppDirs& dirs) {
    if (!isValidAppId(dirs.app)) return "application id is missing or invalid: '" + dirs.app + "'";
    if (dirs.config_dir.empty()) return "config directory is not set (use appDirs())";
    return {};
}

}  // namespace

ConfigDirCandidates defaultConfigDirCandidates() {
    return defaultConfigDirCandidates(ConfigDirScope::Roaming);
}

ConfigDirCandidates defaultConfigDirCandidates(ConfigDirScope scope) {
    ConfigDirCandidates candidates;
    std::string base;   // systemova slozka pro data aplikaci
    std::string home;   // domovska slozka uzivatele
#if defined(_WIN32)
    base = envValue(scope == ConfigDirScope::Local ? "LOCALAPPDATA" : "APPDATA");
    home = envValue("USERPROFILE");
    if (home.empty()) home = envValue("HOME");
#elif defined(__APPLE__)
    home = envValue("HOME");
    if (!home.empty()) base = joinPath(joinPath(home, "Library"), "Application Support");
#else
    home = envValue("HOME");
    base = envValue("XDG_CONFIG_HOME");
    if (base.empty() && !home.empty()) base = joinPath(home, ".config");
#endif
#if !defined(_WIN32)
    (void)scope;   // mimo Windows je slozka uzivatele vzdy mistni
#endif
    if (!base.empty()) candidates.primary = joinPath(base, kConfigDirName);
    if (!home.empty()) candidates.fallback = joinPath(home, kConfigDirName);
    return candidates;
}

ConfigDir resolveConfigDir(const std::string& primary, const std::string& fallback) {
    ConfigDir result;
    const std::string primary_problem = tryDirectory(primary);
    if (primary_problem.empty()) {
        result.dir = primary;
        result.ok = true;
        return result;
    }
    const std::string fallback_problem = tryDirectory(fallback);
    if (fallback_problem.empty()) {
        result.dir = fallback;
        result.ok = true;
        result.fallback = true;
        result.problem = primary_problem + " - using " + fallback;
        return result;
    }
    result.problem = primary_problem + "; fallback " + fallback_problem + " - settings will NOT be saved";
    return result;
}

bool isValidAppId(const std::string& app) noexcept {
    if (app.empty() || app.size() > 48) return false;
    for (const char c : app) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = (c >= '0' && c <= '9');
        const bool mark = (c == '-' || c == '_');
        if (!letter && !digit && !mark) return false;
    }
    return true;
}

Result<AppDirs> appDirs(const std::string& app, const std::string& override_dir) {
    return appDirs(app, override_dir, ConfigDirScope::Roaming);
}

Result<AppDirs> appDirs(const std::string& app, const std::string& override_dir, ConfigDirScope scope) {
    if (!isValidAppId(app)) {
        return makeError(ErrorCode::InvalidArgument,
                         "application id is missing or invalid: '" + app +
                             "' (allowed: 1-48 characters a-z A-Z 0-9 - _)");
    }

    AppDirs dirs;
    dirs.app = app;

    // 1. a 2.: vyslovne presmerovani (parametr, potom promenna prostredi). Zadna zalozni slozka:
    // kdo si slozku urcil sam, chce vedet, ze nejde pouzit.
    std::string redirected = override_dir;
    if (redirected.empty()) redirected = envValue(kConfigDirEnv);
    if (!redirected.empty()) {
        const std::string problem = tryDirectory(redirected);
        if (!problem.empty()) return makeError(ErrorCode::Io, problem);
        dirs.config_dir = redirected;
        return dirs;
    }

    // 3.: vychozi umisteni podle platformy, se zalozni slozkou v domove.
    const ConfigDirCandidates candidates = defaultConfigDirCandidates(scope);
    const ConfigDir resolved = resolveConfigDir(candidates.primary, candidates.fallback);
    if (!resolved.ok) return makeError(ErrorCode::Io, resolved.problem);
    dirs.config_dir = resolved.dir;
    dirs.fallback = resolved.fallback;
    dirs.note = resolved.problem;
    return dirs;
}

Result<std::string> configFile(const AppDirs& dirs, const std::string& suffix) {
    const std::string dirs_problem = checkDirs(dirs);
    if (!dirs_problem.empty()) return makeError(ErrorCode::InvalidArgument, dirs_problem);
    const std::string suffix_problem = checkSuffix(suffix);
    if (!suffix_problem.empty()) return makeError(ErrorCode::InvalidArgument, suffix_problem + ": '" + suffix + "'");
    return joinPath(dirs.config_dir, dirs.app + suffix);
}

Result<std::string> configSubdir(const AppDirs& dirs, const std::string& suffix) {
    const std::string dirs_problem = checkDirs(dirs);
    if (!dirs_problem.empty()) return makeError(ErrorCode::InvalidArgument, dirs_problem);
    const std::string suffix_problem = checkSuffix(suffix);
    if (!suffix_problem.empty()) return makeError(ErrorCode::InvalidArgument, suffix_problem + ": '" + suffix + "'");
    const std::string path = joinPath(dirs.config_dir, dirs.app + suffix);
    std::error_code ec;
    fs::create_directories(u8path(path), ec);
    if (ec) return makeError(ErrorCode::Io, "cannot create " + path + ": " + ec.message());
    return path;
}

}  // namespace ithaca::util
