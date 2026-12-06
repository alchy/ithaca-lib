// @component log-tests
// @purpose   Test cerne skrinky loggeru: vsechny urovne, poslednich 512 zaznamu, cekajici RT zaznamy.
// @depends   log
//
// dumpBlackBox se vola v klidu (zadne soubezne zapisy): za behu vice vlaken je to zamerne
// "nejlepsi snaha" pro obsluhu padu.
#include <doctest.h>

#include <ithaca/log/log.h>

#include <string>

using namespace ithaca;

namespace {

void appendToString(const char* text, size_t len, void* user) { static_cast<std::string*>(user)->append(text, len); }

std::string dump(const log::Logger& logger) {
    std::string out;
    logger.dumpBlackBox(&appendToString, &out);
    return out;
}

int countOccurrences(const std::string& text, const std::string& needle) {
    int count = 0;
    for (size_t pos = text.find(needle); pos != std::string::npos; pos = text.find(needle, pos + needle.size())) ++count;
    return count;
}

int countLines(const std::string& text) { return countOccurrences(text, "\n"); }

}  // namespace

TEST_CASE("cerna skrinka drzi i zaznamy pod nastavenou urovni") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Error);   // Debug na vystup nejde ...
    lg.log("test", log::Severity::Debug, "skryty-zaznam-7731");
    lg.log("test", log::Severity::Error, "viditelny zaznam");
    const std::string text = dump(lg);
    CHECK(text.find("[test] [DEBUG]: skryty-zaznam-7731\n") != std::string::npos);   // ... ale skrinka ho ma
    CHECK(text.find("[test] [ERROR]: viditelny zaznam\n") != std::string::npos);
    CHECK(countLines(text) == 2);
}

TEST_CASE("cerna skrinka drzi poslednich kBlackBoxSize zaznamu") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Off);
    const int total = static_cast<int>(log::Logger::kBlackBoxSize) + 88;
    for (int i = 0; i < total; ++i) lg.log("bb", log::Severity::Info, "zaznam-%04d-konec", i);
    const std::string text = dump(lg);
    CHECK(countLines(text) == static_cast<int>(log::Logger::kBlackBoxSize));
    CHECK(text.find("zaznam-0087-konec") == std::string::npos);    // nejstarsi vypadly
    CHECK(text.find("zaznam-0088-konec") != std::string::npos);    // prvni, ktery zustal
    CHECK(text.find("zaznam-0599-konec") != std::string::npos);    // posledni
    // Poradi: nejstarsi prvni.
    CHECK(text.find("zaznam-0088-konec") < text.find("zaznam-0599-konec"));
}

TEST_CASE("cerna skrinka vypise i RT zaznamy cekajici ve fronte a nespotrebuje je") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    lg.log("plain", log::Severity::Info, "bezny zaznam");
    lg.logRT("audio", log::Severity::Warning, "cekajici-rt-%d", 1);
    lg.logRT("audio", log::Severity::Debug, "cekajici-rt-%d", 2);

    // Pred vyprazdnenim: RT zaznamy jsou ve vypisu se znackou RT.
    const std::string before = dump(lg);
    CHECK(before.find("[plain] [INFO]: bezny zaznam\n") != std::string::npos);
    CHECK(before.find(" RT [audio] [WARNING]: cekajici-rt-1\n") != std::string::npos);
    CHECK(before.find(" RT [audio] [DEBUG]: cekajici-rt-2\n") != std::string::npos);
    CHECK(countLines(before) == 3);
    CHECK(dump(lg) == before);   // vypis nic nespotreboval: druhy je stejny

    // Fronta zustala netknuta: vyprazdneni najde oba zaznamy.
    int delivered = 0;
    lg.addSubscriber([&](const log::LogEntry&) { ++delivered; });
    CHECK(lg.flushRtNow() == 2);
    CHECK(delivered == 2);

    // Po vyprazdneni jsou ve skrince jako bezne zaznamy - kazdy prave jednou, uz bez znacky RT.
    const std::string after = dump(lg);
    CHECK(countOccurrences(after, "cekajici-rt-1") == 1);
    CHECK(countOccurrences(after, "cekajici-rt-2") == 1);
    CHECK(after.find(" RT [") == std::string::npos);
    CHECK(countLines(after) == 3);
}

TEST_CASE("cerna skrinka: plna RT fronta se vypise cela, i po nekolika kolech fronty") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Off);
    const int capacity = static_cast<int>(log::Logger::kRtQueueSize);
    // Nejdriv frontu jednou protocit, aby pozice nezacinaly od nuly.
    for (int i = 0; i < capacity; ++i) lg.logRT("warm", log::Severity::Info, "zahrivaci");
    lg.flushRtNow();

    for (int i = 0; i < capacity + 10; ++i) lg.logRT("audio", log::Severity::Info, "plna-fronta-%04d-konec", i);
    const std::string text = dump(lg);
    CHECK(countOccurrences(text, " RT [audio] [INFO]: plna-fronta-") == capacity);
    CHECK(text.find("plna-fronta-0000-konec") != std::string::npos);
    CHECK(text.find("plna-fronta-1023-konec") != std::string::npos);
    CHECK(text.find("plna-fronta-1024-konec") == std::string::npos);   // zahozeno pri zapisu
    CHECK(lg.rtDroppedCount() == 10u);
}

TEST_CASE("cerna skrinka: prazdny logger a chybejici prijemce") {
    log::Logger lg;
    CHECK(dump(lg).empty());
    lg.dumpBlackBox(nullptr, nullptr);   // nesmi spadnout
    CHECK(true);
}

TEST_CASE("dumpProcessBlackBox vypise skrinku loggeru procesu") {
    log::Logger& lg = log::Logger::instance();
    lg.setConsole(false);
    lg.log("proc", log::Severity::Debug, "zaznam-procesu-9102");
    lg.logRT("proc", log::Severity::Debug, "rt-zaznam-procesu-9103");
    std::string text;
    log::dumpProcessBlackBox(&appendToString, &text);
    CHECK(text.find("zaznam-procesu-9102") != std::string::npos);
    CHECK(text.find(" RT [proc] [DEBUG]: rt-zaznam-procesu-9103") != std::string::npos);
    lg.flushRtNow();
    lg.setConsole(true);
}
