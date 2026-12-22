// @component ap_profile
// @purpose   Udaje o pocitaci pro profil a device_info: jmeno pocitace, ucet OS a verze OS (Windows, POSIX).
// @depends   -
// @thread    any
#include <ithaca/ap/profile/profile.h>

#include <cstdlib>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <pwd.h>
#  include <sys/utsname.h>
#  include <unistd.h>
#endif

namespace ithaca::ap::profile {

namespace {

#if defined(_WIN32)

// UTF-16 -> UTF-8 (nezavisle na kodove strance procesu).
std::string toUtf8(const wchar_t* text, int length) {
    if (length <= 0) return std::string();
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, length, nullptr, 0, nullptr, nullptr);
    if (size <= 0) return std::string();
    std::string utf8(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, length, utf8.data(), size, nullptr, nullptr);
    return utf8;
}

#else

std::string environmentOr(const char* name, const char* fallback) {
    const char* value = std::getenv(name);   // NOLINT(concurrency-mt-unsafe) - cte se pri otevirani profilu
    return value != nullptr && value[0] != '\0' ? std::string(value) : std::string(fallback);
}

#endif

}  // namespace

#if defined(_WIN32)

// Siroke API a prevod do UTF-8: getenv by vratil text v kodove strance procesu (bez manifestu ne UTF-8).
std::string hostName() {
    wchar_t name[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD   size = MAX_COMPUTERNAME_LENGTH + 1;
    if (!GetComputerNameW(name, &size) || size == 0) return "unknown";
    const std::string utf8 = toUtf8(name, static_cast<int>(size));
    return utf8.empty() ? std::string("unknown") : utf8;
}

std::string osAccountName() {
    wchar_t name[257] = {};   // UNLEN + 1
    DWORD   size = 257;
    if (!GetUserNameW(name, &size) || size <= 1) return "unknown";
    const std::string utf8 = toUtf8(name, static_cast<int>(size - 1));   // size vcetne koncove nuly
    return utf8.empty() ? std::string("unknown") : utf8;
}

std::string osVersion() {
    // RtlGetVersion vraci skutecnou verzi bez ohledu na manifest programu.
    using RtlGetVersionFunction = LONG(WINAPI*)(OSVERSIONINFOW*);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto get_version =
        ntdll != nullptr ? reinterpret_cast<RtlGetVersionFunction>(reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlGetVersion")))
                         : nullptr;
    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    if (get_version == nullptr || get_version(&info) != 0) return "Windows";
    return "Windows " + std::to_string(info.dwMajorVersion) + "." + std::to_string(info.dwMinorVersion) + "." +
           std::to_string(info.dwBuildNumber);
}

#else

std::string hostName() {
    char name[256] = {};
    if (::gethostname(name, sizeof(name) - 1) != 0 || name[0] == '\0') return "unknown";
    return name;
}

std::string osAccountName() {
    const struct passwd* entry = ::getpwuid(::geteuid());   // NOLINT(concurrency-mt-unsafe)
    if (entry != nullptr && entry->pw_name != nullptr && entry->pw_name[0] != '\0') return entry->pw_name;
    return environmentOr("USER", "unknown");
}

std::string osVersion() {
    struct utsname info {};
    if (::uname(&info) != 0) return "unknown";
    return std::string(info.sysname) + " " + info.release;
}

#endif

}  // namespace ithaca::ap::profile
