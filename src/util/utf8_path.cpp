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
            // user32 se nacte az tady: ithaca_core ho jinak nepotrebuje (programy bez GUI ho nenactou).
            const HMODULE user32 = LoadLibraryW(L"user32.dll");
            using MessageBoxFunction = int(WINAPI*)(HWND, LPCWSTR, LPCWSTR, UINT);
            const auto message_box = user32 != nullptr ? reinterpret_cast<MessageBoxFunction>(
                                                             reinterpret_cast<void*>(GetProcAddress(user32, "MessageBoxW")))
                                                       : nullptr;
            const int     length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
            std::wstring  wide(static_cast<size_t>(length > 0 ? length : 0), L'\0');
            if (length > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
            if (message_box != nullptr) message_box(nullptr, wide.c_str(), L"Startup error", MB_OK | MB_ICONERROR);
            if (user32 != nullptr) FreeLibrary(user32);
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
    // Bez konzole vraci GetConsoleOutputCP 0: nic se nemeni. Stranka vstupu (SetConsoleCP) se
    // zamerne nemeni: conhost s 65001 vraci pro znaky mimo ASCII nulove bajty; vstup cte
    // readInput / readInputLine (console_input.h) po UTF-16.
    const UINT output = GetConsoleOutputCP();
    if (output != 0 && output != CP_UTF8 && SetConsoleOutputCP(CP_UTF8)) output_ = output;
#endif
}

ConsoleUtf8::~ConsoleUtf8() {
#if defined(_WIN32)
    if (output_ != 0) SetConsoleOutputCP(output_);
#endif
}

}  // namespace ithaca::util
