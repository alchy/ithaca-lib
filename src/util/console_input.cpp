// @component util
// @purpose   Cteni standardniho vstupu v UTF-8: Windows konzole pres ReadConsoleW, jinak bajty beze zmeny.
// @depends   -
// @thread    main
#include <ithaca/util/console_input.h>

#include <algorithm>
#include <cstring>
#include <iostream>
#include <mutex>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <cerrno>
#  include <unistd.h>
#endif

namespace ithaca::util {

namespace {

// Prepise pamet nulami (volatile: zapis nejde vypustit) - vstup muze byt heslo.
void wipe(void* data, size_t size) noexcept {
    volatile unsigned char* bytes = static_cast<volatile unsigned char*>(data);
    for (size_t index = 0; index < size; ++index) bytes[index] = 0;
}

std::mutex g_mutex;   // stav cteni stdin je spolecny pro proces

#if defined(_WIN32)

// Prevedene bajty UTF-8, ktere se do posledniho volani nevesly, a nesparovany horni surrogat.
struct PendingInput {
    unsigned char bytes[64] = {};
    size_t        begin = 0;
    size_t        end = 0;
    wchar_t       high_surrogate = 0;
};
PendingInput g_pending;

bool stdinIsConsole(HANDLE input) noexcept {
    DWORD mode = 0;
    return input != nullptr && input != INVALID_HANDLE_VALUE && GetConsoleMode(input, &mode) != 0;
}

// Jeden znak UTF-16 (1-2 jednotky) do UTF-8; vraci pocet bajtu (0 = neplatny, nahradi se U+FFFD).
size_t encodeUtf8(const wchar_t* units, int count, unsigned char* out) noexcept {
    const int written = WideCharToMultiByte(CP_UTF8, 0, units, count, reinterpret_cast<char*>(out), 4, nullptr, nullptr);
    if (written > 0) return static_cast<size_t>(written);
    out[0] = 0xEF;   // U+FFFD
    out[1] = 0xBF;
    out[2] = 0xBD;
    return 3;
}

// Jedno ReadConsoleW: prevede vse do g_pending (bez mista ve vystupu). false = konec nebo chyba.
bool fillFromConsole(HANDLE input) noexcept {
    wchar_t units[16] = {};
    DWORD   got = 0;
    if (!ReadConsoleW(input, units, 16, &got, nullptr) || got == 0) {
        wipe(units, sizeof(units));
        return false;
    }
    size_t end = 0;
    for (DWORD index = 0; index < got; ++index) {
        const wchar_t unit = units[index];
        wchar_t       pair[2] = {unit, 0};
        int           count = 1;
        if (g_pending.high_surrogate != 0) {
            if (unit >= 0xDC00 && unit <= 0xDFFF) {
                pair[0] = g_pending.high_surrogate;
                pair[1] = unit;
                count = 2;
            } else {
                end += encodeUtf8(&g_pending.high_surrogate, 1, g_pending.bytes + end);   // osamely: U+FFFD
            }
            g_pending.high_surrogate = 0;
        }
        if (count == 1 && unit >= 0xD800 && unit <= 0xDBFF) {
            g_pending.high_surrogate = unit;   // druha polovina prijde (mozna az dalsim ctenim)
            continue;
        }
        end += encodeUtf8(pair, count, g_pending.bytes + end);
        wipe(pair, sizeof(pair));
    }
    wipe(units, sizeof(units));
    g_pending.begin = 0;
    g_pending.end = end;
    return true;
}

size_t readLocked(uint8_t* out, size_t capacity) noexcept {
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (!stdinIsConsole(input)) {
        DWORD got = 0;
        if (!ReadFile(input, out, static_cast<DWORD>(std::min<size_t>(capacity, 1u << 20)), &got, nullptr)) return 0;
        return got;
    }
    while (g_pending.begin == g_pending.end) {
        if (!fillFromConsole(input)) return 0;
    }
    // Jen cele znaky: znak UTF-8 se nerozdeli mezi volani (capacity >= 4).
    size_t taken = 0;
    while (g_pending.begin < g_pending.end) {
        const unsigned char lead = g_pending.bytes[g_pending.begin];
        const size_t length = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
        if (taken + length > capacity) break;
        std::memcpy(out + taken, g_pending.bytes + g_pending.begin, length);
        taken += length;
        g_pending.begin += length;
    }
    if (g_pending.begin == g_pending.end) wipe(g_pending.bytes, sizeof(g_pending.bytes));
    return taken;
}

#else

size_t readLocked(uint8_t* out, size_t capacity) noexcept {
    for (;;) {
        const ssize_t got = ::read(STDIN_FILENO, out, capacity);
        if (got < 0 && errno == EINTR) continue;
        return got > 0 ? static_cast<size_t>(got) : 0;
    }
}

#endif

}  // namespace

size_t readInput(uint8_t* out, size_t capacity) noexcept {
    if (out == nullptr || capacity < 4) return 0;
    const std::lock_guard<std::mutex> lock(g_mutex);
    return readLocked(out, capacity);
}

bool readInputLine(std::string& line, size_t max_bytes) noexcept {
    try {
        line.clear();
#if defined(_WIN32)
        if (stdinIsConsole(GetStdHandle(STD_INPUT_HANDLE))) {
            const std::lock_guard<std::mutex> lock(g_mutex);
            uint8_t chunk[16] = {};
            for (;;) {
                const size_t got = readLocked(chunk, sizeof(chunk));
                if (got == 0) {
                    wipe(chunk, sizeof(chunk));
                    wipe(line.data(), line.size());
                    line.clear();
                    return false;
                }
                for (size_t index = 0; index < got; ++index) {
                    const char byte = static_cast<char>(chunk[index]);
                    if (byte == '\n') {
                        wipe(chunk, sizeof(chunk));
                        if (!line.empty() && line.back() == '\r') line.pop_back();
                        if (!line.empty() && line.front() == '\x1a') {   // Ctrl+Z na zacatku = konec vstupu
                            wipe(line.data(), line.size());
                            line.clear();
                            return false;
                        }
                        return true;
                    }
                    if (line.size() <= max_bytes) line.push_back(byte);   // nejvys max_bytes + 1
                }
                wipe(chunk, sizeof(chunk));
            }
        }
#endif
        // Roura, soubor, jine systemy: std::cin (jako drive). Znaky nad max_bytes + 1 se zahodi.
        const std::lock_guard<std::mutex> lock(g_mutex);
        char byte = 0;
        bool any = false;
        while (std::cin.get(byte)) {
            any = true;
            if (byte == '\n') break;
            if (line.size() <= max_bytes) line.push_back(byte);
        }
        if (!any) return false;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return true;
    } catch (...) {
        wipe(line.data(), line.size());
        line.clear();
        return false;
    }
}

}  // namespace ithaca::util
