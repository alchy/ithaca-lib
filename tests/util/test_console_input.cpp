// @component util-tests
// @purpose   Test cteni vstupu: na Windows text psany do vlastni skryte konzole (WriteConsoleInputW) prijde v UTF-8.
// @depends   util
#include <doctest.h>

#include <ithaca/util/console_input.h>

#include <cstdint>
#include <string>

#if defined(_WIN32)
#  include <windows.h>

#  include <chrono>
#  include <cstdlib>
#  include <future>
#  include <vector>
#endif

using namespace ithaca;

TEST_CASE("readInput: neplatny cil nebo prilis mala kapacita vraci 0 a nic necte") {
    uint8_t buffer[3] = {};
    CHECK(util::readInput(nullptr, 16) == 0);
    CHECK(util::readInput(buffer, sizeof(buffer)) == 0);
}

TEST_CASE("inputBuffered: bez precteneho vstupu konzole nic neceka") {
    CHECK_FALSE(util::inputBuffered());   // roura, soubor, jine systemy: vzdy false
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
// Rezim vstupu vzdaleneho shellu (TerminalMode::raw v CLI): bez radkoveho vstupu, s VT.
constexpr DWORD kShellMode = ENABLE_VIRTUAL_TERMINAL_INPUT;

// Spusti cteni s mezi 5 s: kdyz visi, probudi ho stisky Enter a test selze (misto zaseknuti ctest).
// Po vyprseni zustanou v procesove mezipameti cteni zbytky: nasledujici testy uz neplati. Kdyz
// ani probouzeni nepomuze, proces skonci (abort), at ctest nevisi.
template <typename Read>
bool readGuarded(const OwnConsole& console, Read read) {
    std::future<void> done = std::async(std::launch::async, read);
    if (done.wait_for(std::chrono::seconds(5)) == std::future_status::ready) {
        done.get();
        return true;
    }
    for (int attempt = 0; done.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready; ++attempt) {
        if (attempt == 50) std::abort();
        console.type(L"\r");
    }
    done.get();
    return false;
}

bool lineGuarded(const OwnConsole& console, std::string& line, size_t max_bytes, bool& got) {
    return readGuarded(console, [&] { got = util::readInputLine(line, max_bytes); });
}

// Cte readInput, dokud neprijde aspon `want` bajtu (po kusech nejvys `chunk_size`).
bool inputGuarded(const OwnConsole& console, std::string& got, size_t want, size_t chunk_size = 16) {
    return readGuarded(console, [&] {
        uint8_t chunk[16] = {};
        while (got.size() < want) {
            const size_t size = util::readInput(chunk, chunk_size);
            if (size == 0 || size > chunk_size) return;
            got.append(reinterpret_cast<const char*>(chunk), size);
        }
    });
}

}  // namespace

TEST_CASE("readInputLine: radek z konzole prijde v UTF-8 i se znaky mimo ASCII a s emoji") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(std::wstring(kTyped) + L"\r"));

    std::string line;
    bool        got = false;
    REQUIRE(lineGuarded(console, line, 256, got));
    REQUIRE(got);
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
    bool        got = false;
    REQUIRE(lineGuarded(console, line, 64, got));
    REQUIRE(got);
    CHECK(line == std::string(65, 'x'));
    CHECK(line.data() == storage);
    REQUIRE(lineGuarded(console, line, 64, got));
    REQUIRE(got);
    CHECK(line == "dalsi");
}

TEST_CASE("readInputLine: radek delsi nez 1022 znaku prijde cely, delsi nez max_bytes se pozna") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));

    std::string line;
    line.reserve(4096 + 2);
    bool got = false;
    REQUIRE(console.type(std::wstring(1500, L'a') + L"\r"));
    REQUIRE(lineGuarded(console, line, 4096, got));
    REQUIRE(got);
    CHECK(line == std::string(1500, 'a'));

    REQUIRE(console.type(std::wstring(5000, L'b') + L"\r"));
    REQUIRE(lineGuarded(console, line, 4096, got));
    REQUIRE(got);
    CHECK(line.size() == 4097);   // volajici radek odmitne
}

TEST_CASE("readInputLine: Ctrl+Z na zacatku radku je konec vstupu") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(L"\x1a\r"));

    std::string line = "stare";
    bool        got = true;
    REQUIRE(lineGuarded(console, line, 64, got));
    CHECK_FALSE(got);
    CHECK(line.empty());
}

TEST_CASE("readInputLine: bez radkoveho rezimu konci radek samotnym Enter ('\\r')") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kShellMode));
    REQUIRE(console.type(L"ab\rcd\r"));

    std::string line;
    bool        got = false;
    REQUIRE(lineGuarded(console, line, 64, got));
    REQUIRE(got);
    CHECK(line == "ab");
    REQUIRE(lineGuarded(console, line, 64, got));
    REQUIRE(got);
    CHECK(line == "cd");
}

TEST_CASE("readInput: bez radkoveho rezimu prijdou klavesy hned; znak se nerozdeli mezi volani") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kShellMode));
    REQUIRE(console.type(L"a\U0001F600\u017E"));

    std::string got;
    REQUIRE(inputGuarded(console, got, 7, 4));
    CHECK(got == "a\xF0\x9F\x98\x80\xC5\xBE");
}

TEST_CASE("inputBuffered: zbytek posledniho ReadConsoleW = true (handle konzole uz nesignalizuje), po vybrani false") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kShellMode));
    REQUIRE(console.type(L"abcdefgh"));
    std::string got;
    REQUIRE(inputGuarded(console, got, 4, 4));   // jedno ReadConsoleW vezme vse, volajici si vzal 4 B
    CHECK(got == "abcd");
    CHECK(util::inputBuffered());
    CHECK(WaitForSingleObject(GetStdHandle(STD_INPUT_HANDLE), 0) == WAIT_TIMEOUT);   // zbytek uz jen v mezipameti
    got.clear();
    REQUIRE(inputGuarded(console, got, 4, 4));
    CHECK(got == "efgh");
    CHECK_FALSE(util::inputBuffered());
}

TEST_CASE("inputBuffered: samotny horni surrogat na konci cteni = true, po dolni polovine false") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kShellMode));
    std::wstring typed;
    typed.push_back(L'a');
    typed.push_back(static_cast<wchar_t>(0xD83D));   // horni polovina U+1F600, dolni prijde pozdeji
    REQUIRE(console.type(typed));
    std::string got;
    REQUIRE(inputGuarded(console, got, 1, 4));
    CHECK(got == "a");
    CHECK(util::inputBuffered());   // ceka na dvojici: v mezipameti, ne v konzoli

    std::wstring low;
    low.push_back(static_cast<wchar_t>(0xDE00));
    REQUIRE(console.type(low));
    got.clear();
    REQUIRE(inputGuarded(console, got, 4, 4));
    CHECK(got == "\xF0\x9F\x98\x80");   // dvojice se spoji pres dve cteni
    CHECK_FALSE(util::inputBuffered());
}

TEST_CASE("readInput po readInputLine: konec radku hesla neprijde do vstupu shellu") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kLineMode));
    REQUIRE(console.type(L"pw\r"));
    std::string line;
    bool        got_line = false;
    REQUIRE(lineGuarded(console, line, 64, got_line));
    REQUIRE(got_line);
    CHECK(line == "pw");

    REQUIRE(console.setMode(kShellMode));
    REQUIRE(console.type(L"x"));
    std::string got;
    REQUIRE(inputGuarded(console, got, 1));
    CHECK(got == "x");
}

TEST_CASE("readInput po readInputLine v rezimu shellu: '\\n' jako prvni klavesa projde") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kShellMode));   // s VT konzole samotne LF propusti (rezim 0 ho zahodi)
    REQUIRE(console.type(L"ab\r"));
    std::string line;
    bool        got_line = false;
    REQUIRE(lineGuarded(console, line, 64, got_line));
    REQUIRE(got_line);
    CHECK(line == "ab");

    REQUIRE(console.type(L"\nz"));
    std::string got;
    REQUIRE(inputGuarded(console, got, 2));
    CHECK(got == "\nz");
}

TEST_CASE("readInput: osamely surrogat se nahradi znakem U+FFFD") {
    const OwnConsole console;
    REQUIRE(console.ok());
    REQUIRE(console.setMode(kShellMode));
    std::wstring typed;
    typed.push_back(static_cast<wchar_t>(0xD83D));   // horni polovina bez dolni
    typed.push_back(L'b');
    REQUIRE(console.type(typed));

    std::string got;
    REQUIRE(inputGuarded(console, got, 4));
    CHECK(got == "\xEF\xBF\xBD" "b");
}

#endif
