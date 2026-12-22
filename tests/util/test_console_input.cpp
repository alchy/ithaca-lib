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

// "Zlutoucky kun" s diakritikou + emoji U+1F600 (par surrogatu): v UTF-16 a v UTF-8.
const wchar_t* kTyped = L"\u017Dlu\u0165ou\u010Dk\u00FD k\u016F\u0148 \U0001F600";
const char*    kUtf8 = "\xC5\xBDlu\xC5\xA5ou\xC4\x8Dk\xC3\xBD k\xC5\xAF\xC5\x88 \xF0\x9F\x98\x80";

// Vlastni skryta konzole jako stdin po dobu testu. Puvodni std handly se ulozi pred FreeConsole
// a destruktor je vrati (AllocConsole muze prepsat i stdout/stderr).
class OwnConsole {
public:
    OwnConsole() {
        for (int index = 0; index < 3; ++index) saved_[index] = GetStdHandle(kStd[index]);
        FreeConsole();
        if (!AllocConsole()) return;
        if (const HWND window = GetConsoleWindow()) ShowWindow(window, SW_HIDE);
        input_ = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, 0, nullptr);
        if (input_ == INVALID_HANDLE_VALUE) return;
        SetStdHandle(STD_INPUT_HANDLE, input_);
        ok_ = true;
    }
    ~OwnConsole() {
        if (input_ != INVALID_HANDLE_VALUE) CloseHandle(input_);
        FreeConsole();
        for (int index = 0; index < 3; ++index) SetStdHandle(kStd[index], saved_[index]);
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
    static constexpr DWORD kStd[3] = {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    HANDLE                 saved_[3] = {};
    HANDLE                 input_ = INVALID_HANDLE_VALUE;
    bool                   ok_ = false;
};

// Stav cteni (mezipamet prevedeneho vstupu) je spolecny pro proces: test, ktery selze se
// zbytkem v mezipameti, ho preda dalsimu testu.
constexpr DWORD kLineMode = ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT;

}  // namespace

TEST_CASE("readInputLine: radek z konzole prijde v UTF-8 i se znaky mimo ASCII a s emoji") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(std::wstring(kTyped) + L"\r"));

    std::string line;
    REQUIRE(util::readInputLine(line, 256));
    CHECK(line == kUtf8);
}

TEST_CASE("readInputLine: delsi radek se orizne na max_bytes + 1 bajtu bez realokace, dalsi radek zustane") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(std::wstring(100, L'x') + L"\rdalsi\r"));

    std::string line;
    line.reserve(66);   // mimo SSO: kontrola adresy neco dokazuje
    const char* storage = line.data();
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == std::string(65, 'x'));
    CHECK(line.data() == storage);
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == "dalsi");
}

TEST_CASE("readInputLine: Ctrl+Z na zacatku radku je konec vstupu") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(L"\x1a\r"));

    std::string line = "stare";
    CHECK_FALSE(util::readInputLine(line, 64));
    CHECK(line.empty());
}

TEST_CASE("readInputLine: bez radkoveho rezimu konci radek samotnym Enter ('\\r')") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(0));
    REQUIRE(console.type(L"ab\rcd\r"));

    std::string line;
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == "ab");
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == "cd");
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
        REQUIRE(size <= 4);
        got.append(reinterpret_cast<const char*>(chunk), size);
    }
    CHECK(got == "a\xF0\x9F\x98\x80\xC5\xBE");
}

TEST_CASE("readInput po readInputLine: konec radku hesla neprijde do vstupu shellu") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(L"pw\r"));
    std::string line;
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == "pw");

    REQUIRE(console.setMode(0));
    REQUIRE(console.type(L"x"));
    uint8_t      chunk[16] = {};
    const size_t size = util::readInput(chunk, sizeof(chunk));
    CHECK(std::string(reinterpret_cast<const char*>(chunk), size) == "x");
}

TEST_CASE("readInput po readInputLine: CRLF rozdeleny mezi dve cteni konzole") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(std::wstring(1023, L'x') + L"\r"));   // 1023 + '\r' = cele prvni cteni
    std::string line;
    REQUIRE(util::readInputLine(line, 2048));
    CHECK(line == std::string(1023, 'x'));

    REQUIRE(console.setMode(0));
    REQUIRE(console.type(L"y"));
    uint8_t      chunk[16] = {};
    const size_t size = util::readInput(chunk, sizeof(chunk));
    CHECK(std::string(reinterpret_cast<const char*>(chunk), size) == "y");
}

TEST_CASE("readInput po readInputLine bez radkoveho rezimu: '\\n' jako prvni klavesa projde") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(0));
    REQUIRE(console.type(L"ab\r"));
    std::string line;
    REQUIRE(util::readInputLine(line, 64));
    CHECK(line == "ab");

    REQUIRE(console.type(L"\nz"));
    std::string got;
    uint8_t     chunk[16] = {};
    while (got.size() < 2) {
        const size_t size = util::readInput(chunk, sizeof(chunk));
        REQUIRE(size > 0);
        got.append(reinterpret_cast<const char*>(chunk), size);
    }
    CHECK(got == "\nz");
}

TEST_CASE("readInput: osamely surrogat se nahradi znakem U+FFFD") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(0));
    std::wstring typed;
    typed.push_back(static_cast<wchar_t>(0xD83D));   // horni polovina bez dolni
    typed.push_back(L'b');
    REQUIRE(console.type(typed));

    std::string got;
    uint8_t     chunk[16] = {};
    while (got.size() < 4) {
        const size_t size = util::readInput(chunk, sizeof(chunk));
        REQUIRE(size > 0);
        got.append(reinterpret_cast<const char*>(chunk), size);
    }
    CHECK(got == "\xEF\xBF\xBD" "b");
}

#endif
