// @component cmake-tests
// @purpose   Test pomocnych funkci CMake: program postaveny pres ithaca_add_executable overi generovany registr (poradi, tabulka, prazdny registr).
// @depends   core
// @thread    any
#include "registry_demo.h"

#include <ithaca/core/version.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

// Kontrola s vypisem; test nepouziva doctest, aby program linkoval jen to, co mu da CMake funkce.
void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("FAILED: %s\n", what);
    ++failures;
}

}  // namespace

int main() {
    // Poradi polozek je poradi z CMake (beta-two pred alpha), ne abecedni.
    demo::Log log;
    demo::installAll(log);
    check(log.size() == 2, "installAll called two items");
    check(log.size() == 2 && log[0] == "beta-two" && log[1] == "alpha", "installAll keeps the CMake order");

    // Tabulka: jmena jsou presne polozky z CMake (s pomlckou), funkce jdou volat jednotlive.
    const std::vector<demo::Entry>& entries = demo::entries();
    check(entries.size() == 2, "entries has two rows");
    if (entries.size() == 2) {
        check(std::strcmp(entries[0].name, "beta-two") == 0, "first entry name");
        check(std::strcmp(entries[1].name, "alpha") == 0, "second entry name");
        demo::Log single;
        entries[1].install(single);
        check(single.size() == 1 && single[0] == "alpha", "entry function installs its item");
    }

    // Prazdny registr se prelozi a nic nevola.
    demo::Log none;
    demo::installNone(none);
    check(none.empty(), "empty registry installs nothing");

    // ITHACA_TEST_REQUIRED_VERSION predal CMake z ithaca_lib_require (ITHACA_LIB_FOUND_VERSION).
    check(std::string(ITHACA_TEST_FOUND_VERSION) == ithaca::core::versionString(), "ithaca_lib_require reports the library version");

    if (failures == 0) std::printf("cmake helpers: OK\n");
    return failures == 0 ? 0 : 1;
}
