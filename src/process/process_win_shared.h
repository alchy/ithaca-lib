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

// Jak dlouho cekat na ukonceni uspaneho ditete, ktere neslo zaradit do Job Objectu (nikdy nevisi).
inline constexpr DWORD kTerminateWaitMs = 5000;

// Seznam handlu, ktere smi dite zdedit (PROC_THREAD_ATTRIBUTE_HANDLE_LIST). Pouziti: prepare(), pak
// STARTUPINFOEXW::lpAttributeList = list() a CreateProcessW s EXTENDED_STARTUPINFO_PRESENT; objekt
// musi zit do navratu CreateProcessW. Handly musi byt dedicne, bez duplicit a jine nez nullptr.
class InheritedHandleList {
public:
    InheritedHandleList() = default;
    InheritedHandleList(const InheritedHandleList&) = delete;
    InheritedHandleList& operator=(const InheritedHandleList&) = delete;
    ~InheritedHandleList() {
        if (ready_) DeleteProcThreadAttributeList(list());
    }

    // false = chyba (text v error). handles se kopiruji (atribut odkazuje na vlastni kopii).
    bool prepare(const HANDLE* handles, DWORD count, std::string& error) {
        handles_.assign(handles, handles + count);
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        memory_.resize(size);
        if (!InitializeProcThreadAttributeList(list(), 1, 0, &size)) {
            error = "Windows error " + std::to_string(GetLastError());
            return false;
        }
        ready_ = true;
        if (!UpdateProcThreadAttribute(list(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles_.data(),
                                       handles_.size() * sizeof(HANDLE), nullptr, nullptr)) {
            error = "Windows error " + std::to_string(GetLastError());
            return false;
        }
        return true;
    }
    LPPROC_THREAD_ATTRIBUTE_LIST list() { return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(memory_.data()); }

private:
    std::vector<unsigned char> memory_;
    std::vector<HANDLE>        handles_;
    bool                       ready_ = false;
};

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

// Blok prostredi (UTF-16, polozky oddelene nulou, na konci dve nuly): prostredi rodice + zmeny.
inline std::wstring buildEnvironmentBlock(const std::vector<std::pair<std::string, std::string>>& overrides) {
    std::vector<std::pair<std::wstring, std::wstring>> entries;
    if (wchar_t* block = GetEnvironmentStringsW()) {
        for (const wchar_t* entry = block; *entry != L'\0'; entry += wcslen(entry) + 1) {
            const std::wstring text(entry);
            const size_t equals = text.find(L'=', 1);      // jmena typu "=C:" zacinaji rovnitkem
            if (equals == std::wstring::npos) continue;
            entries.emplace_back(text.substr(0, equals), text.substr(equals + 1));
        }
        FreeEnvironmentStringsW(block);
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
