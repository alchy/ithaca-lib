// @component util
// @purpose   Overeni, ze proces pracuje s uzkymi retezci v UTF-8 (Windows: manifest), hlaska pri selhani a konzole v UTF-8.
// @depends   -
// @thread    any
#include <ithaca/util/utf8_path.h>

#include <cstdio>
#include <string>

#if defined(_WIN32)
#  include <windows.h>
#endif

namespace ithaca::util {

bool processIsUtf8() noexcept {
#if defined(_WIN32)
    return GetACP() == 65001u;   // 65001 = kodova stranka UTF-8
#else
    return true;
#endif
}

bool requireProcessUtf8(std::string_view program, bool gui) noexcept {
    if (processIsUtf8()) return true;
#if defined(_WIN32)
    try {
        const std::string text = std::string(program) +
                                 ": the process code page is not UTF-8 (the program manifest is missing, or Windows is older "
                                 "than Windows 10 version 1903)";
        std::fprintf(stderr, "%s\n", text.c_str());
        if (gui) {
            // Text je ASCII (jmeno programu volajici zadava jako ASCII): prevod znak po znaku staci.
            const std::wstring wide(text.begin(), text.end());
            MessageBoxW(nullptr, wide.c_str(), L"Startup error", MB_OK | MB_ICONERROR);
        }
    } catch (...) {
        std::fputs("the process code page is not UTF-8\n", stderr);
    }
#else
    (void)program;
    (void)gui;
#endif
    return false;
}

ConsoleUtf8::ConsoleUtf8() noexcept {
#if defined(_WIN32)
    // Bez konzole vraci GetConsoleCP / GetConsoleOutputCP 0: nic se nemeni.
    const UINT input = GetConsoleCP();
    const UINT output = GetConsoleOutputCP();
    if (input != 0 && input != CP_UTF8 && SetConsoleCP(CP_UTF8)) input_ = input;
    if (output != 0 && output != CP_UTF8 && SetConsoleOutputCP(CP_UTF8)) output_ = output;
#endif
}

ConsoleUtf8::~ConsoleUtf8() {
#if defined(_WIN32)
    if (input_ != 0) SetConsoleCP(input_);
    if (output_ != 0) SetConsoleOutputCP(output_);
#endif
}

}  // namespace ithaca::util
