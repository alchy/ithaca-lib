// @component process
// @purpose   Vnitrni pomocne funkce pro Windows spolecne pro Process a PtyProcess (UTF-16, uvozeni argumentu, prostredi, chyby).
// @depends   -
// @thread    any
#pragma once

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include <windows.h>

namespace ithaca::process::win {

using Clock = std::chrono::steady_clock;

inline int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}

inline std::wstring widen(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
    return wide;
}

inline std::string narrow(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), length, nullptr, nullptr);
    return utf8;
}

// Uvozeni jednoho argumentu podle pravidel CommandLineToArgvW (zpetna lomitka pred uvozovkou se zdvoji).
inline void appendQuoted(std::wstring& command_line, const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        command_line += argument;
        return;
    }
    command_line.push_back(L'"');
    size_t backslashes = 0;
    for (wchar_t c : argument) {
        if (c == L'\\') {
            ++backslashes;
        } else if (c == L'"') {
            command_line.append(backslashes * 2 + 1, L'\\');
            command_line.push_back(L'"');
            backslashes = 0;
        } else {
            command_line.append(backslashes, L'\\');
            command_line.push_back(c);
            backslashes = 0;
        }
    }
    command_line.append(backslashes * 2, L'\\');
    command_line.push_back(L'"');
}

// Blok prostredi (UTF-16, polozky oddelene nulou, na konci dve nuly): prostredi rodice (nebo
// minimalni bezpecny zaklad OS pri clear_environment == true) + zmeny.
inline std::wstring buildEnvironmentBlock(const std::vector<std::pair<std::string, std::string>>& overrides,
                                          bool clear_environment = false) {
    std::vector<std::pair<std::wstring, std::wstring>> entries;
    std::wstring system_root = L"C:\\Windows";
    if (wchar_t* block = GetEnvironmentStringsW()) {
        static constexpr const wchar_t* kSafeKeys[] = {
            L"SystemRoot",
            L"SystemDrive",
            L"WINDIR",
            L"COMSPEC",
            L"PATHEXT",
            L"TEMP",
            L"TMP",
            L"USERPROFILE",
            L"APPDATA",
            L"LOCALAPPDATA",
            L"HOMEDRIVE",
            L"HOMEPATH",
            L"USERNAME",
            L"USERDOMAIN",
            L"COMPUTERNAME",
            L"NUMBER_OF_PROCESSORS",
            L"PROCESSOR_ARCHITECTURE",
        };
        for (const wchar_t* entry = block; *entry != L'\0'; entry += wcslen(entry) + 1) {
            const std::wstring text(entry);
            const size_t equals = text.find(L'=', 1);      // jmena typu "=C:" zacinaji rovnitkem
            if (equals == std::wstring::npos) continue;
            const std::wstring key = text.substr(0, equals);
            const std::wstring val = text.substr(equals + 1);
            if (_wcsicmp(key.c_str(), L"SystemRoot") == 0 && !val.empty()) {
                system_root = val;
            }
            if (clear_environment) {
                bool allowed = false;
                for (const wchar_t* safe : kSafeKeys) {
                    if (_wcsicmp(key.c_str(), safe) == 0) {
                        allowed = true;
                        break;
                    }
                }
                if (!allowed) continue;
            }
            entries.emplace_back(key, val);
        }
        FreeEnvironmentStringsW(block);
    }
    if (clear_environment) {
        entries.emplace_back(L"PATH", system_root + L"\\System32;" + system_root);
    }
    for (const auto& [name, value] : overrides) {
        const std::wstring wide_name = widen(name);
        bool replaced = false;
        for (auto& entry : entries) {
            if (_wcsicmp(entry.first.c_str(), wide_name.c_str()) == 0) {   // jmena promennych nerozlisuji velikost
                entry.second = widen(value);
                replaced = true;
            }
        }
        if (!replaced) entries.emplace_back(wide_name, widen(value));
    }
    std::wstring block;
    for (const auto& entry : entries) {
        block += entry.first;
        block.push_back(L'=');
        block += entry.second;
        block.push_back(L'\0');
    }
    block.push_back(L'\0');
    return block;
}

inline void closeHandle(HANDLE& handle) {
    if (handle != nullptr && handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    handle = nullptr;
}

inline std::string lastErrorText() {
    const DWORD code = GetLastError();
    wchar_t buffer[512] = {};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, buffer, 511, nullptr);
    std::string text = narrow(buffer);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
    return text + " (" + std::to_string(code) + ")";
}

}  // namespace ithaca::process::win
