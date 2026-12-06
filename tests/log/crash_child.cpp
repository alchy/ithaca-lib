// @component log-tests
// @purpose   Pomocny program testu zpravy o padu: nainstaluje obsluhu, zaloguje znacky a opravdu spadne.
// @depends   log, util, core
//
// Pouziti: crash_child <slozka pro zpravy> <terminate|segv>
// Spousti ho tests/log/test_crash_report.cpp. Je to samostatny program bez doctestu, aby mu do
// obsluhy signalu nic nezasahovalo.
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>
#include <ithaca/util/crash_handler.h>

#include <cstdio>
#include <string>
#include <thread>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "pouziti: crash_child <slozka> <terminate|segv>\n");
        return 2;
    }
    const std::string dir = argv[1];
    const std::string kind = argv[2];

    ithaca::log::Logger& logger = ithaca::log::Logger::instance();
    logger.setConsole(false);
    logger.setMinSeverity(ithaca::log::Severity::Error);   // Debug se nikam nevypise ...

    ithaca::crash::Options options;
    options.app = "crash-test";
    options.version = "t-1";
    options.dir = dir;
    options.black_box = &ithaca::log::dumpProcessBlackBox;
    if (!ithaca::crash::install(options).ok()) return 2;

    // ... ale cerna skrinka ho ma. RT zaznam navic zustane cekat ve fronte (nikdo nevyprazdni).
    logger.log("test", ithaca::log::Severity::Debug, "cerna-skrinka-znacka-7731");
    logger.logRT("audio", ithaca::log::Severity::Debug, "cekajici-rt-znacka-%d", 4242);

    if (kind == "terminate") {
        std::thread first([] {});
        first = std::thread([] {});   // prirazeni do bezici std::thread -> std::terminate
    } else if (kind == "segv") {
        volatile int* null_pointer = nullptr;
        *null_pointer = 1;            // zapis na neplatnou adresu -> SIGSEGV
    }
    return 0;   // sem se pri padu nedojde
}
