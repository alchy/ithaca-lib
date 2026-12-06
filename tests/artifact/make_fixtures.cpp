// @component artifact-tests
// @purpose   Generator spolecnych testovacich souboru zapsanych C++: zapise sadu fixtures do zadane slozky.
// @depends   io
//
// Pouziti (program neni test; spousti se rucne po zmene sady):
//   build/tests/artifact/ithaca_make_artifact_fixtures tests/fixtures/artifact/cpp
// Slozka se pred zapisem vyprazdni (stare soubory by zmenily cisla revizi). Obsah sady je ve
// fixture_set.h; test test_artifact_fixtures hlida, ze soubory v Gitu odpovidaji dnesnimu kodu.
#include "fixture_set.h"

#include <ithaca/io/native_vfs.h>

#include <cstdio>
#include <filesystem>
#include <system_error>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fputs("usage: ithaca_make_artifact_fixtures <folder>\n", stderr);
        return 2;
    }
    const std::string folder = argv[1];
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    std::filesystem::create_directories(folder, ec);
    const ithaca::Status status = fixture_set::generate(ithaca::io::nativeVfs(), folder);
    if (!status.ok()) {
        std::fprintf(stderr, "error: %s\n", ithaca::errorText(status).c_str());
        return 1;
    }
    std::printf("fixtures written to %s\n", folder.c_str());
    return 0;
}
