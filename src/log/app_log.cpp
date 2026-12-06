// @component log
// @purpose   Urceni slozky logu a otevreni souboru logu aplikace.
// @depends   core, util
// @thread    any
#include <ithaca/log/app_log.h>

#include <ithaca/util/config_dir.h>
#include <ithaca/util/iso_time.h>
#include <ithaca/util/utf8_path.h>

#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace ithaca::log {

namespace fs = std::filesystem;

Result<std::string> resolveLogDir(const AppLogOptions& options) {
    if (!util::isValidAppId(options.app)) {
        return makeError(ErrorCode::InvalidArgument, "log: application id is missing or invalid: '" + options.app + "'");
    }

    // 1. vyslovne zadana slozka, 2. promenna prostredi.
    std::string dir = options.log_dir;
    if (dir.empty()) {
        const char* from_env = std::getenv(kLogDirEnv);
        if (from_env && *from_env) dir = from_env;
    }
    // 3. podslozka "logs" ve spolecne slozce konfigurace.
    if (dir.empty()) {
        Result<util::AppDirs> dirs = util::appDirs(options.app, options.config_dir);
        if (!dirs.ok()) return dirs.error();
        dir = util::u8str(util::u8path(dirs.value().config_dir) / "logs");
    }

    std::error_code ec;
    fs::create_directories(util::u8path(dir), ec);
    if (ec) return makeError(ErrorCode::Io, "log: cannot create log directory " + dir + ": " + ec.message());
    return dir;
}

Result<std::string> openAppLog(const AppLogOptions& options) {
    const std::string program = options.program.empty() ? options.app : options.program;
    if (!util::isValidAppId(program)) {
        return makeError(ErrorCode::InvalidArgument, "log: program name is missing or invalid: '" + program + "'");
    }

    Result<std::string> dir = resolveLogDir(options);
    if (!dir.ok()) return dir.error();

    const std::string path = util::u8str(util::u8path(dir.value()) / util::u8path(program + ".log"));
    Logger& logger = options.logger ? *options.logger : Logger::instance();
    const Status opened = logger.openFile(path, options.rotate_bytes);
    if (!opened.ok()) return opened;

    // Uvodni radek behu: v souboru, do ktereho se pripisuje, oddeli jednotliva spusteni.
    logger.log("app", Severity::Info, "==== %s start %s ====", program.c_str(), util::nowIso().c_str());
    if (options.start_rt_flush) logger.startRtFlush();
    return path;
}

}  // namespace ithaca::log
