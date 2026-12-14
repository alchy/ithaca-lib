// @component process-tests
// @purpose   Test PtyProcess se skutecnym shellem: vstup a vystup, velikost a jeji zmena, navratovy kod, ukonceni.
// @depends   process, core
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/process/pty_process.h>

#include <chrono>
#include <string>

using namespace ithaca;

namespace {

struct Screen final : process::IByteSink {
    std::string text;
    void onStdoutBytes(std::span<const uint8_t> data) override { text.append(reinterpret_cast<const char*>(data.data()), data.size()); }
    void onStderrBytes(std::span<const uint8_t> data) override { onStdoutBytes(data); }
};

process::PtySpec shell() {
    process::PtySpec spec;
#if defined(_WIN32)
    spec.args = {"cmd.exe", "/d"};
#else
    spec.args = {"/bin/sh"};
#endif
    spec.env = {{"APSSH_PTY", "hodnota"}};
    spec.size = {100, 30};
    return spec;
}

#if defined(_WIN32)
const std::string kEnter = "\r";
const std::string kEcho = "echo apssh-%APSSH_PTY%\r";
#else
const std::string kEnter = "\n";
const std::string kEcho = "echo apssh-$APSSH_PTY\n";
#endif

void type(process::PtyProcess& terminal, const std::string& text) {
    size_t at = 0;
    while (at < text.size()) {
        Result<size_t> written =
            terminal.writeSome(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()) + at, text.size() - at));
        REQUIRE(written.ok());
        at += written.value();
    }
}

// Cte, dokud se text neobjevi (nejdele 15 s).
bool waitFor(process::PtyProcess& terminal, Screen& screen, const std::string& wanted) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (screen.text.find(wanted) == std::string::npos) {
        if (std::chrono::steady_clock::now() > deadline || !terminal.pump(&screen, 20)) break;
    }
    return screen.text.find(wanted) != std::string::npos;
}

bool finishes(process::PtyProcess& terminal, Screen& screen) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (terminal.pump(&screen, 20)) {
        if (std::chrono::steady_clock::now() > deadline) return false;
    }
    return true;
}

}  // namespace

TEST_CASE("prikaz do terminalu, vystup zpet a navratovy kod") {
    process::PtyProcess terminal;
    Screen              screen;
    REQUIRE(terminal.start(shell()).ok());
    type(terminal, kEcho);
    CHECK(waitFor(terminal, screen, "apssh-hodnota"));
    type(terminal, "exit 7" + kEnter);
    REQUIRE(finishes(terminal, screen));
    CHECK(terminal.exitCode() == 7);
}

TEST_CASE("velikost terminalu a jeji zmena") {
    process::PtyProcess terminal;
    Screen              screen;
    REQUIRE(terminal.start(shell()).ok());
#if defined(_WIN32)
    const std::string ask = "powershell -NoProfile -Command \"'size=' + [Console]::WindowWidth + 'x' + [Console]::WindowHeight\"\r";
    const std::string first = "size=100x30";
    const std::string second = "size=132x43";
#else
    const std::string ask = "stty size\n";
    const std::string first = "30 100";
    const std::string second = "43 132";
#endif
    type(terminal, ask);
    CHECK(waitFor(terminal, screen, first));
    REQUIRE(terminal.resize({132, 43}).ok());
    screen.text.clear();
    type(terminal, ask);
    CHECK(waitFor(terminal, screen, second));
    terminal.terminate();
    CHECK(finishes(terminal, screen));
}

TEST_CASE("ukonceni beziciho shellu a chyby") {
    Screen              screen;
    process::PtyProcess missing;
    CHECK_FALSE(missing.writeSome({}).ok());
    process::PtySpec nothing;
    nothing.args = {"neexistujici-program-apssh"};
    CHECK_FALSE(missing.start(nothing).ok());

    process::PtyProcess running;
    REQUIRE(running.start(shell()).ok());
    CHECK_FALSE(running.start(shell()).ok());
    running.terminate();
    CHECK(finishes(running, screen));
    CHECK_FALSE(running.pump(&screen, 0));
}
