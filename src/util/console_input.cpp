// @component util
// @purpose   Cteni standardniho vstupu v UTF-8: Windows konzole pres ReadConsoleW, jinak bajty beze zmeny.
// @depends   -
// @thread    any (stdin cte naraz jedno vlakno; g_mutex)
//
// Chyby cteni se nelogujou: util nema zavislost na logu a volajici je stejne hlasi jako konec vstupu.
#include <ithaca/util/console_input.h>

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

std::mutex g_mutex;   // chrani stav cteni stdin (g_pending); vsechny funkce *Locked se volaji s nim

#if defined(_WIN32)

// Jednotek UTF-16 na jedno ReadConsoleW. V radkovem rezimu conhost radek delsi nez buffer potichu
// orizne (vrati kUnitsPerRead - 2 znaku + "\r\n"): buffer proto vetsi nez jakykoli rozumny radek a
// radek, ktery ho zaplnil, se hlasi jako prilis dlouhy (viz readConsoleLineLocked).
constexpr DWORD kUnitsPerRead = 16384;

// Bajty UTF-8 z posledniho ReadConsoleW, ktere si volajici jeste nevzal, a nesparovany horni
// surrogat (jeho dvojice prijde dalsim ctenim). Kazda jednotka dava nejvys 3 bajty (+3 za
// osamely surrogat z minula).
struct PendingInput {
    unsigned char bytes[kUnitsPerRead * 3 + 8] = {};
    size_t        begin = 0;
    size_t        end = 0;
    wchar_t       high_surrogate = 0;
    bool          skip_lf = false;   // radek skoncil samotnym '\r': nasledujici '\n' k nemu patri
    bool          full = false;      // posledni ReadConsoleW zaplnil cely buffer (radek mohl byt oriznut)
};
PendingInput g_pending;

bool stdinIsConsole(HANDLE input) noexcept {
    DWORD mode = 0;
    return input != nullptr && input != INVALID_HANDLE_VALUE && GetConsoleMode(input, &mode) != 0;
}

// Jeden znak UTF-16 (1-2 jednotky) do UTF-8; vraci pocet bajtu. Neplatny (osamely surrogat) = U+FFFD.
size_t encodeUtf8(const wchar_t* units, int count, unsigned char* out) noexcept {
    const int written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, units, count, reinterpret_cast<char*>(out), 4,
                                            nullptr, nullptr);
    if (written > 0) return static_cast<size_t>(written);
    out[0] = 0xEF;
    out[1] = 0xBF;
    out[2] = 0xBD;
    return 3;
}

// Jedno ReadConsoleW do g_pending (vola se jen, kdyz je g_pending prazdny). false = konec nebo chyba.
bool fillFromConsoleLocked(HANDLE input) noexcept {
    static wchar_t units[kUnitsPerRead];
    DWORD          got = 0;
    if (!ReadConsoleW(input, units, kUnitsPerRead, &got, nullptr) || got == 0) {
        g_pending.high_surrogate = 0;
        g_pending.full = false;
        return false;
    }
    // Podpis oriznuti conhostem v radkovem rezimu: plny buffer zakonceny "\r\n" (vlozeny text v
    // rezimu shellu buffer take zaplni, ale radek tim neoriznul).
    g_pending.full = got == kUnitsPerRead && units[got - 2] == L'\r' && units[got - 1] == L'\n';
    size_t end = 0;
    for (DWORD index = 0; index < got; ++index) {
        const wchar_t unit = units[index];
        if (g_pending.high_surrogate != 0) {
            const wchar_t high = g_pending.high_surrogate;
            g_pending.high_surrogate = 0;
            if (unit >= 0xDC00 && unit <= 0xDFFF) {
                const wchar_t pair[2] = {high, unit};
                end += encodeUtf8(pair, 2, g_pending.bytes + end);
                continue;
            }
            end += encodeUtf8(&high, 1, g_pending.bytes + end);   // osamely: U+FFFD
        }
        if (unit >= 0xD800 && unit <= 0xDBFF) {
            g_pending.high_surrogate = unit;   // druha polovina prijde (mozna az dalsim ctenim)
            continue;
        }
        end += encodeUtf8(&unit, 1, g_pending.bytes + end);
    }
    wipe(units, got * sizeof(wchar_t));
    g_pending.begin = 0;
    g_pending.end = end;
    return true;
}

// Delka znaku UTF-8 podle prvniho bajtu (bajty vyrobil WideCharToMultiByte, jsou platne).
size_t charLength(unsigned char lead) noexcept {
    return lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
}

void dropTakenLocked() noexcept {
    if (g_pending.begin == g_pending.end) {
        wipe(g_pending.bytes, g_pending.end);
        g_pending.begin = g_pending.end = 0;
    }
}

#endif

// Kus stdin do `out` (capacity >= 4). 0 = konec vstupu nebo chyba.
size_t readLocked(uint8_t* out, size_t capacity) noexcept {
#if defined(_WIN32)
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (!stdinIsConsole(input)) {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(capacity < (1u << 20) ? capacity : (1u << 20));
        if (!ReadFile(input, out, want, &got, nullptr)) return 0;
        return got;
    }
    for (;;) {
        while (g_pending.begin == g_pending.end) {
            if (!fillFromConsoleLocked(input)) return 0;
        }
        // '\n' patrici k "\r\n" radku, ktery uz precetl readInputLine (rozdelene mezi dve cteni).
        if (!g_pending.skip_lf) break;
        g_pending.skip_lf = false;
        if (g_pending.bytes[g_pending.begin] != '\n') break;
        ++g_pending.begin;
        dropTakenLocked();
    }
    // Jen cele znaky: znak UTF-8 se nerozdeli mezi volani (capacity >= 4).
    size_t taken = 0;
    while (g_pending.begin < g_pending.end) {
        const size_t length = charLength(g_pending.bytes[g_pending.begin]);
        if (taken + length > capacity) break;
        std::memcpy(out + taken, g_pending.bytes + g_pending.begin, length);
        taken += length;
        g_pending.begin += length;
    }
    dropTakenLocked();
    return taken;
#else
    for (;;) {
        const ssize_t got = ::read(STDIN_FILENO, out, capacity);
        if (got < 0 && errno == EINTR) continue;
        return got > 0 ? static_cast<size_t>(got) : 0;
    }
#endif
}

#if defined(_WIN32)

// Radek z konzole: bere z g_pending jen po konec radku, zbytek tam necha pro dalsi cteni.
// Konec radku je "\r\n", "\n" i samotne "\r" (konzole bez ENABLE_LINE_INPUT posle na Enter jen '\r').
// Selhani cteni (i uprostred radku, napr. preruseni Ctrl+C) = false: rozepsane heslo neplati.
// Radek z cteni, ktere zaplnilo cely buffer, mohl conhost oriznout: hlasi se jako prilis dlouhy
// (line.size() == max_bytes + 1), i kdyz prisly bajty by se do max_bytes vesly.
bool readConsoleLineLocked(HANDLE input, std::string& line, size_t max_bytes) {
    bool overflow = false;
    for (;;) {
        while (g_pending.begin == g_pending.end) {
            if (!fillFromConsoleLocked(input)) return false;
            overflow = overflow || g_pending.full;
        }
        while (g_pending.begin < g_pending.end) {
            const char byte = static_cast<char>(g_pending.bytes[g_pending.begin]);
            ++g_pending.begin;
            if (g_pending.skip_lf) {
                g_pending.skip_lf = false;
                if (byte == '\n') continue;
            }
            if (byte == '\n' || byte == '\r') {
                // '\n' k "\r\n" se vezme hned; kdyz jeste neprisel (radek rozdeleny mezi cteni),
                // zahodi ho az dalsi cteni (readInputLine i readInput).
                if (byte == '\r' && g_pending.begin < g_pending.end && g_pending.bytes[g_pending.begin] == '\n') {
                    ++g_pending.begin;
                } else if (byte == '\r' && g_pending.begin == g_pending.end) {
                    // Jen v radkovem rezimu: bez nej Enter dava samotne '\r' a '\n' je skutecna klavesa.
                    DWORD mode = 0;
                    g_pending.skip_lf = GetConsoleMode(input, &mode) != 0 && (mode & ENABLE_LINE_INPUT) != 0;
                }
                wipe(g_pending.bytes, g_pending.begin);   // prectena cast (radek muze byt heslo)
                dropTakenLocked();
                if (overflow && line.size() <= max_bytes && max_bytes < kUnitsPerRead * 3) line.resize(max_bytes + 1, '\0');
                return true;
            }
            if (line.size() <= max_bytes) line.push_back(byte);   // nejvys max_bytes + 1
        }
        dropTakenLocked();
    }
}

#endif

}  // namespace

bool inputBuffered() noexcept {
#if defined(_WIN32)
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_pending.begin != g_pending.end || g_pending.high_surrogate != 0;
#else
    return false;
#endif
}

size_t readInput(uint8_t* out, size_t capacity) noexcept {
    if (out == nullptr || capacity < 4) return 0;
    const std::lock_guard<std::mutex> lock(g_mutex);
    return readLocked(out, capacity);
}

bool readInputLine(std::string& line, size_t max_bytes) noexcept {
    try {
        const std::lock_guard<std::mutex> lock(g_mutex);
        line.clear();
        bool got_line = false;
#if defined(_WIN32)
        const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        if (stdinIsConsole(input)) {
            got_line = readConsoleLineLocked(input, line, max_bytes);
            // Ctrl+Z na zacatku radku = konec vstupu (jako std::cin v textovem rezimu).
            if (got_line && !line.empty() && line.front() == '\x1a') got_line = false;
        } else
#endif
        {
            // Roura, soubor, jine systemy: std::cin jako drive (jeho vnitrni mezipamet se nenuluje).
            char byte = 0;
            while (std::cin.get(byte)) {
                got_line = true;
                if (byte == '\n') break;
                if (line.size() <= max_bytes) line.push_back(byte);
            }
            if (!line.empty() && line.back() == '\r') line.pop_back();
        }
        if (!got_line) {
            wipe(line.data(), line.size());
            line.clear();
        }
        return got_line;
    } catch (...) {
        wipe(line.data(), line.size());
        line.clear();
        return false;
    }
}

}  // namespace ithaca::util
