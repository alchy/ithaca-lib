// @component testkit-tests
// @purpose   Test golden pomocniku: shoda, prvni rozdilny radek, chybejici soubor a pregenerovani.
// @depends   testkit
#include <doctest.h>

#include <ithaca/testkit/golden.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace ithaca;

namespace {

// Docasna slozka testu ve slozce sestaveni (smaze se na zacatku kazdeho behu).
std::filesystem::path tempDir() {
    const std::filesystem::path dir = ITHACA_TEST_TEMP_DIR;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}  // namespace

TEST_CASE("golden: shodny prepis projde, rozdil ukaze prvni rozdilny radek") {
    const std::filesystem::path path = tempDir() / "page.txt";
    { std::ofstream(path, std::ios::binary) << "panel a\n  button a/ok\n  text \"x\"\n"; }

    CHECK(testkit::compareGolden(path.string(), "panel a\n  button a/ok\n  text \"x\"\n", false).ok);

    const testkit::GoldenResult changed = testkit::compareGolden(path.string(), "panel a\n  button a/cancel\n  text \"x\"\n", false);
    CHECK_FALSE(changed.ok);
    CHECK(changed.message.find("line 2") != std::string::npos);
    CHECK(changed.message.find("button a/ok") != std::string::npos);
    CHECK(changed.message.find("button a/cancel") != std::string::npos);
    CHECK(changed.message.find("ITHACA_GOLDEN_UPDATE=1") != std::string::npos);   // navod je soucast zpravy
}

TEST_CASE("golden: delsi a kratsi prepis, konce radku Windows") {
    const std::filesystem::path path = tempDir() / "page.txt";
    { std::ofstream(path, std::ios::binary) << "a\r\nb\r\n"; }

    CHECK(testkit::compareGolden(path.string(), "a\nb\n", false).ok);              // \r\n se nepocita jako rozdil

    const testkit::GoldenResult longer = testkit::compareGolden(path.string(), "a\nb\nc\n", false);
    CHECK_FALSE(longer.ok);
    CHECK(longer.message.find("extra line: c") != std::string::npos);

    const testkit::GoldenResult shorter = testkit::compareGolden(path.string(), "a\n", false);
    CHECK_FALSE(shorter.ok);
    CHECK(shorter.message.find("missing line: b") != std::string::npos);
}

TEST_CASE("golden: chybejici soubor je chyba, pregenerovani ho vytvori") {
    const std::filesystem::path path = tempDir() / "new_page.txt";

    const testkit::GoldenResult missing = testkit::compareGolden(path.string(), "x\n", false);
    CHECK_FALSE(missing.ok);
    CHECK(missing.message.find("missing file") != std::string::npos);
    CHECK_FALSE(std::filesystem::exists(path));       // bez priznaku se nic nezapisuje

    const testkit::GoldenResult updated = testkit::compareGolden(path.string(), "x\ny\n", true);
    CHECK(updated.ok);
    CHECK(updated.updated);
    CHECK(readFile(path) == "x\ny\n");
    CHECK(testkit::compareGolden(path.string(), "x\ny\n", false).ok);

    // Nezapsatelna cesta: chyba hodnotou, zadna vyjimka.
    const testkit::GoldenResult bad = testkit::compareGolden((tempDir() / "no-such-dir" / "x.txt").string(), "x\n", true);
    CHECK_FALSE(bad.ok);
    CHECK(bad.message.find("cannot write") != std::string::npos);
}

TEST_CASE("golden: splitLines") {
    CHECK(testkit::splitLines("").empty());
    CHECK(testkit::splitLines("a").size() == 1);
    CHECK(testkit::splitLines("a\n").size() == 1);
    CHECK(testkit::splitLines("a\n\nb").size() == 3);
    CHECK(testkit::splitLines("a\r\n")[0] == "a");
}
