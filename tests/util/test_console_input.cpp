// @component util-tests
// @purpose   Test cteni vstupu: na Windows text psany do vlastni skryte konzole (WriteConsoleInputW) prijde v UTF-8.
// @depends   util
#include <doctest.h>

#include <ithaca/util/console_input.h>

#include <cstdint>
#include <string>

#if defined(_WIN32)
#  include <windows.h>

#  include <vector>
#endif

using namespace ithaca;

TEST_CASE("readInput: neplatny cil nebo prilis mala kapacita vraci 0 a nic necte") {
    uint8_t buffer[3] = {};
    CHECK(util::readInput(nullptr, 16) == 0);
    CHECK(util::readInput(buffer, sizeof(buffer)) == 0);
}

#if defined(_WIN32)

namespace {

// "Žluťoučký kůň 😀" (emoji = par surrogatu) v UTF-16 a v UTF-8.
const wchar_t* kTyped = L"\u017Dlu\u0165ou\u010Dk\u00FD k\u016F\u0148 \U0001F600";
const char*    kUtf8 = "\xC5\xBDlu\xC5\xA5ou\xC4\x8Dk\xC3\xBD k\xC5\xAF\xC5\x88 \xF0\x9F\x98\x80";

// Vlastni skryta konzole jako stdin po dobu testu; destruktor vrati puvodni stdin a konzoli uvolni.
class OwnConsole {
public:
    OwnConsole() {
        FreeConsole();
        if (!AllocConsole()) return;
        if (const HWND window = GetConsoleWindow()) ShowWindow(window, SW_HIDE);
        input_ = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, 0, nullptr);
        if (input_ == INVALID_HANDLE_VALUE) return;
        previous_ = GetStdHandle(STD_INPUT_HANDLE);
        SetStdHandle(STD_INPUT_HANDLE, input_);
        ok_ = true;
    }
    ~OwnConsole() {
        if (ok_) SetStdHandle(STD_INPUT_HANDLE, previous_);
        if (input_ != INVALID_HANDLE_VALUE) CloseHandle(input_);
        FreeConsole();
    }
    OwnConsole(const OwnConsole&) = delete;
    OwnConsole& operator=(const OwnConsole&) = delete;

    bool ok() const { return ok_; }
    bool setMode(DWORD mode) const { return SetConsoleMode(input_, mode) != 0; }

    // Napise text jako stisky klaves (jednotky UTF-16 po jedne, Enter jako '\r').
    bool type(const std::wstring& text) const {
        std::vector<INPUT_RECORD> records;
        for (const wchar_t unit : text) {
            INPUT_RECORD record = {};
            record.EventType = KEY_EVENT;
            record.Event.KeyEvent.bKeyDown = TRUE;
            record.Event.KeyEvent.wRepeatCount = 1;
            record.Event.KeyEvent.wVirtualKeyCode = unit == L'\r' ? VK_RETURN : 0;
            record.Event.KeyEvent.uChar.UnicodeChar = unit;
            records.push_back(record);
        }
        DWORD written = 0;
        return WriteConsoleInputW(input_, records.data(), static_cast<DWORD>(records.size()), &written) != 0 &&
               written == records.size();
    }

private:
    HANDLE input_ = INVALID_HANDLE_VALUE;
    HANDLE previous_ = nullptr;
    bool   ok_ = false;
};

}  // namespace

TEST_CASE("readInputLine: radek z konzole prijde v UTF-8 i se znaky mimo ASCII a s emoji") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT));
    REQUIRE(console.type(std::wstring(kTyped) + L"\r"));

    std::string line;
    REQUIRE(util::readInputLine(line, 256));
    CHECK(line == kUtf8);
}

TEST_CASE("readInputLine: delsi radek se orizne na max_bytes + 1 bajtu, zbytek radku se zahodi") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT));
    REQUIRE(console.type(L"abcdefghij\rdalsi\r"));

    std::string line;
    line.reserve(6);
    const char* storage = line.data();
    REQUIRE(util::readInputLine(line, 4));
    CHECK(line == "abcde");
    CHECK(line.data() == storage);   // bez realokace
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == "dalsi");
}

TEST_CASE("readInput: bez radkoveho rezimu prijdou klavesy hned; znak se nerozdeli mezi volani") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(0));
    REQUIRE(console.type(L"a\U0001F600\u017E"));

    std::string got;
    uint8_t     chunk[4] = {};
    while (got.size() < 7) {
        const size_t size = util::readInput(chunk, 4);
        REQUIRE(size > 0);
        got.append(reinterpret_cast<const char*>(chunk), size);
    }
    CHECK(got == "a\xF0\x9F\x98\x80\xC5\xBE");
}

#endif
