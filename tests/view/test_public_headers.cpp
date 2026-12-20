// @component view-tests
// @purpose   Test verejnych hlavicek view, hooks, testkit, render, gui a view3d: zadne vlozeni ImGui, SDL, OpenGL ani jineho ciziho kodu.
// @depends   -
#include <doctest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

// Vsechny radky #include ze souboru (bez mezer na zacatku).
std::vector<std::string> includeLines(const std::filesystem::path& path) {
    std::vector<std::string> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        size_t start = 0;
        while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) ++start;
        if (line.compare(start, 1, "#") != 0) continue;
        if (line.find("include") == std::string::npos) continue;
        out.push_back(line.substr(start));
    }
    return out;
}

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}  // namespace

TEST_CASE("verejne hlavicky view, hooks, testkit, render, gui a view3d nevkladaji cizi knihovny") {
    // Aplikace nesmi videt ImGui, SDL ani OpenGL - a kontrakty se musi prelozit i s vypnutym GUI.
    const std::vector<std::string> forbidden = {"imgui", "sdl", "opengl", "gl/", "glad", "gl3", "miniaudio", "rtmidi", "stb_", "nlohmann"};
    const std::filesystem::path root = ITHACA_TEST_INCLUDE_DIR;
    int checked = 0;
    for (const char* layer : {"view", "hooks", "testkit", "render", "gui", "view3d"}) {
        const std::filesystem::path dir = root / layer;
        REQUIRE_MESSAGE(std::filesystem::is_directory(dir), dir.string());
        for (const auto& entry : std::filesystem::directory_iterator(dir)) {
            if (entry.path().extension() != ".h") continue;
            ++checked;
            for (const std::string& line : includeLines(entry.path())) {
                const std::string low = lower(line);
                for (const std::string& word : forbidden) {
                    CHECK_MESSAGE(low.find(word) == std::string::npos, (entry.path().string() + ": " + line));
                }
            }
        }
    }
    CHECK(checked >= 15);   // hlavicky se opravdu nasly (pojistka proti spatne ceste)
}

TEST_CASE("view a hooks nevkladaji vyssi vrstvy") {
    // view smi vkladat jen view, hooks a core/result.h; hooks jen hooks a core/result.h.
    const std::filesystem::path root = ITHACA_TEST_INCLUDE_DIR;
    for (const auto& entry : std::filesystem::directory_iterator(root / "view")) {
        for (const std::string& line : includeLines(entry.path())) {
            if (line.find("<ithaca/") == std::string::npos) continue;
            const bool allowed = line.find("<ithaca/view/") != std::string::npos ||
                                 line.find("<ithaca/hooks/") != std::string::npos ||
                                 line.find("<ithaca/core/result.h>") != std::string::npos;
            CHECK_MESSAGE(allowed, (entry.path().string() + ": " + line));
        }
    }
    for (const auto& entry : std::filesystem::directory_iterator(root / "hooks")) {
        for (const std::string& line : includeLines(entry.path())) {
            if (line.find("<ithaca/") == std::string::npos) continue;
            const bool allowed = line.find("<ithaca/hooks/") != std::string::npos || line.find("<ithaca/core/result.h>") != std::string::npos;
            CHECK_MESSAGE(allowed, (entry.path().string() + ": " + line));
        }
    }
}
