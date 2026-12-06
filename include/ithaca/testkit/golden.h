// @component testkit
// @purpose   Golden testy: porovnani textoveho prepisu s ulozenym souborem a jeho pregenerovani.
// @depends   -
// @thread    any
//
// Golden soubor je textovy prepis volani stranky (RecordingUi::transcript()), ulozeny v repozitari
// vedle testu (tests/<vrstva>/golden/<jmeno>.txt). Test ho porovna s aktualnim prepisem:
//
//     const testkit::GoldenResult result = testkit::compareGolden(ITHACA_TEST_GOLDEN_DIR "/page.txt", ui.transcript());
//     CHECK_MESSAGE(result.ok, result.message);
//
// Zamerna zmena vzhledu stranky: spust testy s promennou prostredi ITHACA_GOLDEN_UPDATE=1, soubory
// se prepisi, a zmenu zkontroluj v `git diff` pred commitem.
#pragma once

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace ithaca::testkit {

// Vysledek porovnani s golden souborem.
struct GoldenResult {
    bool        ok = false;
    bool        updated = false;      // soubor byl prepsan (ITHACA_GOLDEN_UPDATE=1)
    std::string message;              // pri neshode: prvni rozdilny radek a navod, jak soubor obnovit
};

// true = testy maji golden soubory prepsat (promenna prostredi ITHACA_GOLDEN_UPDATE je "1").
// Vlakno: libovolne. Chybu nehlasi.
inline bool goldenUpdateRequested() {
    const char* value = std::getenv("ITHACA_GOLDEN_UPDATE");
    return value && value[0] == '1';
}

// Rozdeli text na radky (bez znaku konce radku; '\r' na konci radku zahodi).
// Vlakno: libovolne. Chybu nehlasi.
inline std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::string current;
    for (const char c : text) {
        if (c == '\n') {
            if (!current.empty() && current.back() == '\r') current.pop_back();
            lines.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) {
        if (current.back() == '\r') current.pop_back();
        lines.push_back(current);
    }
    return lines;
}

// Porovna `actual` s obsahem souboru `path`. Pri neshode vrati v `message` cislo prvniho rozdilneho
// radku, oba radky a navod. S `update` (vychozi: podle ITHACA_GOLDEN_UPDATE) soubor prepise a vrati
// ok. Vlakno: libovolne (I/O). Chyba: chybejici nebo nezapsatelny soubor = ok false + zprava.
inline GoldenResult compareGolden(const std::string& path, const std::string& actual, bool update = goldenUpdateRequested()) {
    GoldenResult result;
    if (update) {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << actual;
        out.flush();
        if (!out) {
            result.message = "golden: cannot write " + path;
            return result;
        }
        result.ok = true;
        result.updated = true;
        result.message = "golden: updated " + path;
        return result;
    }

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        result.message = "golden: missing file " + path + " (create it with ITHACA_GOLDEN_UPDATE=1)";
        return result;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    const std::vector<std::string> expected_lines = splitLines(buffer.str());
    const std::vector<std::string> actual_lines = splitLines(actual);

    const size_t common = expected_lines.size() < actual_lines.size() ? expected_lines.size() : actual_lines.size();
    for (size_t i = 0; i < common; ++i) {
        if (expected_lines[i] == actual_lines[i]) continue;
        result.message = "golden: " + path + " differs at line " + std::to_string(i + 1) + "\n  expected: " + expected_lines[i] +
                         "\n  actual:   " + actual_lines[i] + "\n  (intended change? rerun with ITHACA_GOLDEN_UPDATE=1 and review git diff)";
        return result;
    }
    if (expected_lines.size() != actual_lines.size()) {
        const bool longer = actual_lines.size() > expected_lines.size();
        const std::string& extra = longer ? actual_lines[common] : expected_lines[common];
        result.message = "golden: " + path + " has " + std::to_string(expected_lines.size()) + " lines, transcript has " +
                         std::to_string(actual_lines.size()) + "\n  first " + (longer ? "extra" : "missing") + " line: " + extra +
                         "\n  (intended change? rerun with ITHACA_GOLDEN_UPDATE=1 and review git diff)";
        return result;
    }
    result.ok = true;
    return result;
}

}  // namespace ithaca::testkit
