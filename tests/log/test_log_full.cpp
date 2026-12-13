// @component log-tests
// @purpose   Test Logger::logFull: zprava delsi nez kMessageMax jde bez orezu odberatelum i do souboru, log() se orezava dal.
// @depends   log
//
// Vsechny soubory vznikaji v docasne slozce.
#include <doctest.h>

#include <ithaca/log/log.h>

#include "log_test_dir.h"

#include <filesystem>
#include <fstream>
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

// Zprava o `size` bajtech, ktera obsahuje i znacky printf (logFull je nesmi vykladat).
std::string longMessage(size_t size) {
    std::string message = "{\"event\":\"100%s %d %n\",\"value\":\"";
    while (message.size() + 2 < size) message.push_back(static_cast<char>('a' + message.size() % 26));
    message += "\"}";
    return message;
}

struct BlackBoxText {
    std::string text;
    static void sink(const char* data, size_t size, void* user) { static_cast<BlackBoxText*>(user)->text.append(data, size); }
};

}  // namespace

TEST_CASE("logFull doruci odberateli celou zpravu, log() ji dal orezava") {
    log::Logger lg;
    lg.setConsole(false);
    std::vector<log::LogEntry> entries;
    lg.addSubscriber([&](const log::LogEntry& entry) { entries.push_back(entry); });

    const std::string message = longMessage(3000);
    REQUIRE(message.size() == 3000);
    lg.logFull("apssh.secure", log::Severity::Warning, message);
    lg.log("apssh.secure", log::Severity::Warning, "%s", message.c_str());

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].message == message);
    CHECK(entries[0].topic == "apssh.secure");
    CHECK(entries[0].sev == log::Severity::Warning);
    CHECK(entries[0].timestamp_us > 0);
    // Stavajici cesta se nezmenila: nejvys kMessageMax - 1 bajtu.
    CHECK(entries[1].message == message.substr(0, log::Logger::kMessageMax - 1));
}

TEST_CASE("logFull: kratka a prazdna zprava, filtr urovne a kanalu") {
    log::Logger lg;
    lg.setConsole(false);
    std::vector<std::string> messages;
    lg.addSubscriber([&](const log::LogEntry& entry) { messages.push_back(entry.message); });

    lg.logFull("apssh.identity", log::Severity::Info, "{\"event\":\"x\"}");
    lg.logFull("apssh.identity", log::Severity::Info, "");
    lg.logFull("apssh.identity", log::Severity::Debug, "pod globalni urovni");
    lg.setChannelLevel("apssh", log::Severity::Debug);
    lg.logFull("apssh.identity", log::Severity::Debug, "kanal povolil debug");
    lg.setChannelLevel("apssh", log::Severity::Off);
    lg.logFull("apssh.identity", log::Severity::Error, "kanal je umlceny");

    REQUIRE(messages.size() == 3);
    CHECK(messages[0] == "{\"event\":\"x\"}");
    CHECK(messages[1].empty());
    CHECK(messages[2] == "kanal povolil debug");
}

TEST_CASE("logFull zapise do souboru cely radek ve stejnem formatu jako log()") {
    TempDir dir("log-full");
    const fs::path path = dir.path / "full.log";
    const std::string message = longMessage(1200);
    {
        log::Logger lg;
        lg.setConsole(false);
        REQUIRE(lg.openFile(path.string()).ok());
        lg.log("apssh.secure", log::Severity::Info, "kratka");
        lg.logFull("apssh.secure", log::Severity::Error, message);
        lg.logFull("apssh.secure", log::Severity::Info, "za dlouhou");
    }
    const std::vector<std::string> lines = readLines(path);
    REQUIRE(lines.size() == 3);
    // "[HH:MM:SS.mmm] " ma 15 znaku; zbytek radku je dany.
    REQUIRE(lines[0].size() > 15);
    CHECK(lines[0].substr(15) == "[apssh.secure] [INFO]: kratka");
    CHECK(lines[1].substr(15) == "[apssh.secure] [ERROR]: " + message);
    CHECK(lines[2].substr(15) == "[apssh.secure] [INFO]: za dlouhou");
}

TEST_CASE("logFull pocita bajty pro rotaci souboru") {
    TempDir dir("log-full-rotate");
    const fs::path path = dir.path / "rotate.log";
    log::Logger lg;
    lg.setConsole(false);
    REQUIRE(lg.openFile(path.string(), 1000).ok());
    lg.logFull("apssh", log::Severity::Info, longMessage(1500));   // prekroci mez -> rotace
    lg.logFull("apssh", log::Severity::Info, "po rotaci");
    lg.closeFile();

    fs::path rotated = path;
    rotated += ".1";
    REQUIRE(fs::exists(rotated));
    CHECK(fs::file_size(rotated) > 1500);
    const std::vector<std::string> lines = readLines(path);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].substr(15) == "[apssh] [INFO]: po rotaci");
}

TEST_CASE("logFull: cerna skrinka drzi zacatek zpravy a kanal se eviduje") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Off);   // do skrinky jde zaznam i pod urovni
    const std::string message = longMessage(900);
    lg.logFull("apssh.service", log::Severity::Info, message);

    BlackBoxText dump;
    lg.dumpBlackBox(&BlackBoxText::sink, &dump);
    CHECK(dump.text.find("[apssh.service] [INFO]: " + message.substr(0, log::Logger::kMessageMax - 1) + "\n") !=
          std::string::npos);
    CHECK(dump.text.find(message.substr(0, log::Logger::kMessageMax)) == std::string::npos);
    const std::vector<std::string> channels = lg.channels();
    REQUIRE(channels.size() == 1);
    CHECK(channels[0] == "apssh.service");
}
