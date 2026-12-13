// @component log-tests
// @purpose   Test zapisu logu do souboru: format radku, rotace, slozka logu, soubor podle programu.
// @depends   log, util
//
// Vsechny soubory vznikaji v docasne slozce; slozka konfigurace se vzdy presmeruje.
#include <doctest.h>

#include <ithaca/log/app_log.h>
#include <ithaca/log/log.h>
#include <ithaca/util/config_dir.h>

#include "log_test_dir.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace ithaca;
using test_support::TempDir;

namespace {

std::vector<std::string> readLines(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) lines.push_back(line);
    return lines;
}

// Odpovida radek tvaru "[HH:MM:SS.mmm] [component] [SEVERITY]: message"?
bool hasLineFormat(const std::string& line, const std::string& component, const std::string& severity,
                   const std::string& message) {
    // Casova znacka ma pevnou delku 14 znaku vcetne zavorek: [12:34:56.789]
    if (line.size() < 14) return false;
    const std::string pattern = "[dd:dd:dd.ddd]";
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == 'd') {
            if (!std::isdigit(static_cast<unsigned char>(line[i]))) return false;
        } else if (line[i] != pattern[i]) {
            return false;
        }
    }
    return line.substr(14) == " [" + component + "] [" + severity + "]: " + message;
}

// Pri zkouseni poradi zdroju slozky logu nesmi prekazet promenne z prostredi testu.
struct CleanEnv {
    CleanEnv() {
        test_support::setEnv(log::kLogDirEnv, "");
        test_support::setEnv(util::kConfigDirEnv, "");
    }
    ~CleanEnv() {
        test_support::setEnv(log::kLogDirEnv, "");
        test_support::setEnv(util::kConfigDirEnv, "");
    }
};

log::AppLogOptions quietOptions(log::Logger& logger, const std::string& app) {
    log::AppLogOptions options;
    options.app = app;
    options.logger = &logger;
    options.start_rt_flush = false;
    return options;
}

}  // namespace

TEST_CASE("soubor logu: format radku, bezne i RT zaznamy, filtr urovne") {
    TempDir temp("log-format");
    const fs::path path = temp.path / "app.log";
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Info);
    REQUIRE(lg.openFile(path.string()).ok());
    CHECK(lg.filePath() == path.string());

    lg.log("bank", log::Severity::Info, "nacteno %d vrstev", 3);
    lg.log("bank", log::Severity::Debug, "pod urovni");          // do souboru nejde
    lg.log("midi.in", log::Severity::Warning, "port zavren");
    lg.logRT("voice", log::Severity::Error, "underrun midi=%d", 60);
    lg.flushRtNow();
    lg.closeFile();
    CHECK(lg.filePath().empty());
    lg.log("bank", log::Severity::Info, "po zavreni");            // uz se nezapise

    const std::vector<std::string> lines = readLines(path);
    REQUIRE(lines.size() == 3u);
    CHECK(hasLineFormat(lines[0], "bank", "INFO", "nacteno 3 vrstev"));
    CHECK(hasLineFormat(lines[1], "midi.in", "WARNING", "port zavren"));
    CHECK(hasLineFormat(lines[2], "voice", "ERROR", "underrun midi=60"));
}

TEST_CASE("soubor logu: nove otevreni pripisuje na konec a vytvori chybejici slozky") {
    TempDir temp("log-append");
    const fs::path path = temp.path / "a" / "b" / "app.log";
    {
        log::Logger lg;
        lg.setConsole(false);
        REQUIRE(lg.openFile(path.string()).ok());
        lg.log("x", log::Severity::Info, "prvni beh");
    }   // destruktor soubor zavre
    {
        log::Logger lg;
        lg.setConsole(false);
        REQUIRE(lg.openFile(path.string()).ok());
        lg.log("x", log::Severity::Info, "druhy beh");
    }
    const std::vector<std::string> lines = readLines(path);
    REQUIRE(lines.size() == 2u);
    CHECK(hasLineFormat(lines[0], "x", "INFO", "prvni beh"));
    CHECK(hasLineFormat(lines[1], "x", "INFO", "druhy beh"));
}

TEST_CASE("soubor logu: chyba otevreni se vrati hodnotou a logger bezi dal") {
    TempDir temp("log-fail");
    std::ofstream(temp.path / "soubor") << "x";
    log::Logger lg;
    lg.setConsole(false);
    const Status blocked = lg.openFile((temp.path / "soubor" / "pod" / "app.log").string());   // slozka pod souborem
    CHECK_FALSE(blocked.ok());
    CHECK(blocked.code == ErrorCode::Io);
    CHECK_FALSE(blocked.message.empty());
    const Status empty = lg.openFile("");
    CHECK(empty.code == ErrorCode::InvalidArgument);
    CHECK(lg.filePath().empty());

    int delivered = 0;
    lg.addSubscriber([&](const log::LogEntry&) { ++delivered; });
    lg.log("x", log::Severity::Info, "bez souboru");
    CHECK(delivered == 1);
}

TEST_CASE("rotace pri otevreni: velky soubor z minula se presune na .1") {
    TempDir temp("log-rotate-open");
    const fs::path path = temp.path / "app.log";
    const fs::path old_path = temp.path / "app.log.1";
    // Binarne: readLines() cte binarne a textovy rezim by na Windows zapsal \r\n.
    std::ofstream(path, std::ios::binary) << std::string(2000, 'a') << "\n";
    std::ofstream(old_path, std::ios::binary) << "jeste starsi\n";

    log::Logger lg;
    lg.setConsole(false);
    REQUIRE(lg.openFile(path.string(), /*rotate_bytes=*/1000).ok());
    lg.log("x", log::Severity::Info, "novy");
    lg.closeFile();

    const std::vector<std::string> current = readLines(path);
    REQUIRE(current.size() == 1u);
    CHECK(hasLineFormat(current[0], "x", "INFO", "novy"));
    const std::vector<std::string> old_lines = readLines(old_path);
    REQUIRE(old_lines.size() == 1u);
    CHECK(old_lines[0] == std::string(2000, 'a'));   // puvodni .1 byla nahrazena
}

TEST_CASE("rotace pri otevreni: maly soubor zustava a rotate_bytes 0 rotaci vypina") {
    TempDir temp("log-rotate-none");
    const fs::path path = temp.path / "app.log";
    std::ofstream(path) << std::string(2000, 'a') << "\n";
    log::Logger lg;
    lg.setConsole(false);
    REQUIRE(lg.openFile(path.string(), /*rotate_bytes=*/0).ok());
    for (int i = 0; i < 50; ++i) lg.log("x", log::Severity::Info, "radek %d", i);
    lg.closeFile();
    CHECK(readLines(path).size() == 51u);
    CHECK_FALSE(fs::exists(temp.path / "app.log.1"));
}

TEST_CASE("rotace za behu: soubor neroste bez omezeni a zadny radek se neztrati") {
    TempDir temp("log-rotate-run");
    const fs::path path = temp.path / "app.log";
    const fs::path old_path = temp.path / "app.log.1";
    log::Logger lg;
    lg.setConsole(false);
    const uint64_t limit = 2000;
    REQUIRE(lg.openFile(path.string(), limit).ok());
    // Kazdy radek ma kolem 50 bajtu; 60 radku = asi 3000 bajtu -> prave jedna rotace.
    for (int i = 0; i < 60; ++i) lg.log("x", log::Severity::Info, "radek cislo %04d s vyplni........", i);
    lg.closeFile();

    REQUIRE(fs::exists(old_path));
    const std::vector<std::string> old_lines = readLines(old_path);
    const std::vector<std::string> new_lines = readLines(path);
    CHECK(old_lines.size() + new_lines.size() == 60u);
    CHECK_FALSE(old_lines.empty());
    CHECK_FALSE(new_lines.empty());
    CHECK(fs::file_size(old_path) > limit);                 // rotuje se po prekroceni
    CHECK(fs::file_size(old_path) < limit + 200);           // ... nejvys o jeden radek
    CHECK(fs::file_size(path) <= limit);
    // Poradi zustalo: stary soubor konci radkem tesne pred prvnim radkem noveho.
    CHECK(old_lines.front().find("radek cislo 0000") != std::string::npos);
    CHECK(new_lines.back().find("radek cislo 0059") != std::string::npos);
}

TEST_CASE("openAppLog: slozka z parametru ma prednost, soubor se jmenuje podle programu") {
    CleanEnv clean_env;
    TempDir by_option("applog-option");
    TempDir by_env("applog-env");
    test_support::setEnv(log::kLogDirEnv, by_env.str());

    log::Logger lg;
    lg.setConsole(false);
    log::AppLogOptions options = quietOptions(lg, "ithaca-legacy");
    options.program = "sampler-extractor";
    options.log_dir = by_option.str();
    const Result<std::string> path = log::openAppLog(options);
    REQUIRE(path.ok());
    CHECK(fs::path(path.value()) == by_option.path / "sampler-extractor.log");
    CHECK(lg.filePath() == path.value());
    CHECK_FALSE(lg.rtFlushRunning());   // start_rt_flush = false

    lg.closeFile();
    const std::vector<std::string> lines = readLines(path.value());
    REQUIRE(lines.size() == 1u);        // uvodni radek behu
    CHECK(lines[0].find("[app] [INFO]: ==== sampler-extractor start ") != std::string::npos);
    CHECK(fs::is_empty(by_env.path));   // promenna prostredi se nepouzila
}

TEST_CASE("openAppLog: bez parametru plati ITHACA_LOG_DIR, jinak <slozka konfigurace>/logs") {
    CleanEnv clean_env;
    TempDir by_env("applog-env2");
    TempDir config("applog-config");

    {
        test_support::setEnv(log::kLogDirEnv, by_env.str());
        log::Logger lg;
        lg.setConsole(false);
        log::AppLogOptions options = quietOptions(lg, "ithaca-editor");
        options.config_dir = config.str();
        const Result<std::string> path = log::openAppLog(options);
        REQUIRE(path.ok());
        CHECK(fs::path(path.value()) == by_env.path / "ithaca-editor.log");   // program = app
        CHECK(fs::is_empty(config.path));
        test_support::setEnv(log::kLogDirEnv, "");
    }
    {
        log::Logger lg;
        lg.setConsole(false);
        log::AppLogOptions options = quietOptions(lg, "ithaca-editor");
        options.config_dir = config.str();
        const Result<std::string> dir = log::resolveLogDir(options);
        REQUIRE(dir.ok());
        CHECK(fs::path(dir.value()) == config.path / "logs");
        const Result<std::string> path = log::openAppLog(options);
        REQUIRE(path.ok());
        CHECK(fs::path(path.value()) == config.path / "logs" / "ithaca-editor.log");
    }
}

TEST_CASE("openAppLog: neplatny identifikator nebo jmeno programu je chyba") {
    CleanEnv clean_env;
    TempDir temp("applog-invalid");
    log::Logger lg;
    lg.setConsole(false);

    log::AppLogOptions no_app = quietOptions(lg, "");
    no_app.log_dir = temp.str();
    const Result<std::string> a = log::openAppLog(no_app);
    CHECK_FALSE(a.ok());
    CHECK(a.error().code == ErrorCode::InvalidArgument);

    log::AppLogOptions bad_program = quietOptions(lg, "ithaca-editor");
    bad_program.program = "../utek";
    bad_program.log_dir = temp.str();
    CHECK(log::openAppLog(bad_program).error().code == ErrorCode::InvalidArgument);

    std::ofstream(temp.path / "soubor") << "x";
    log::AppLogOptions blocked = quietOptions(lg, "ithaca-editor");
    blocked.log_dir = (temp.path / "soubor" / "pod").string();
    CHECK(log::openAppLog(blocked).error().code == ErrorCode::Io);
    CHECK(lg.filePath().empty());
}

TEST_CASE("dva programy teze aplikace maji oddelene soubory logu a navzajem si je nerotuji") {
    CleanEnv clean_env;
    TempDir logs("applog-two");
    log::Logger player;
    log::Logger tool;
    player.setConsole(false);
    tool.setConsole(false);

    log::AppLogOptions player_options = quietOptions(player, "ithaca-legacy");
    player_options.program = "ithaca-legacy-gui";
    player_options.log_dir = logs.str();
    player_options.rotate_bytes = 1500;
    log::AppLogOptions tool_options = quietOptions(tool, "ithaca-legacy");
    tool_options.program = "sampler-extractor";
    tool_options.log_dir = logs.str();
    tool_options.rotate_bytes = 1500;

    const Result<std::string> player_path = log::openAppLog(player_options);
    const Result<std::string> tool_path = log::openAppLog(tool_options);
    REQUIRE(player_path.ok());
    REQUIRE(tool_path.ok());
    CHECK(player_path.value() != tool_path.value());

    // Prehravac zapise hodne (dojde k rotaci), nastroj jen par radku.
    for (int i = 0; i < 60; ++i) player.log("player", log::Severity::Info, "radek prehravace %04d ...............", i);
    for (int i = 0; i < 3; ++i) tool.log("tool", log::Severity::Info, "radek nastroje %d", i);
    player.closeFile();
    tool.closeFile();

    CHECK(fs::exists(logs.path / "ithaca-legacy-gui.log.1"));       // prehravac rotoval svuj soubor
    CHECK_FALSE(fs::exists(logs.path / "sampler-extractor.log.1")); // soubor nastroje zustal nedotcen
    const std::vector<std::string> tool_lines = readLines(tool_path.value());
    REQUIRE(tool_lines.size() == 4u);                                // uvodni radek + 3
    for (const std::string& line : tool_lines) CHECK(line.find("prehravace") == std::string::npos);
    for (const std::string& line : readLines(player_path.value())) CHECK(line.find("nastroje") == std::string::npos);
}

TEST_CASE("openAppLog spusti flush vlakno, kdyz se o to pozada") {
    CleanEnv clean_env;
    TempDir logs("applog-flush");
    log::Logger lg;
    lg.setConsole(false);
    log::AppLogOptions options = quietOptions(lg, "ithaca-editor");
    options.log_dir = logs.str();
    options.start_rt_flush = true;
    REQUIRE(log::openAppLog(options).ok());
    CHECK(lg.rtFlushRunning());
    lg.logRT("rt", log::Severity::Info, "z rt vlakna");
    lg.stopRtFlush();   // zastaveni frontu vyprazdni
    lg.closeFile();
    const std::vector<std::string> lines = readLines(logs.path / "ithaca-editor.log");
    REQUIRE(lines.size() == 2u);
    CHECK(hasLineFormat(lines[1], "rt", "INFO", "z rt vlakna"));
}
