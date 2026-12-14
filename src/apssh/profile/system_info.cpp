// @component apssh_profile
// @purpose   Udaje o pocitaci pro profil a device_info: jmeno pocitace, ucet OS a verze OS (Windows, POSIX).
// @depends   -
// @thread    any
#include <ithaca/apssh/profile/profile.h>

#include <cstdlib>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <pwd.h>
#  include <sys/utsname.h>
#  include <unistd.h>
#endif

namespace ithaca::apssh::profile {

namespace {

std::string environmentOr(const char* name, const char* fallback) {
    const char* value = std::getenv(name);   // NOLINT(concurrency-mt-unsafe) - cte se pri otevirani profilu
    return value != nullptr && value[0] != '\0' ? std::string(value) : std::string(fallback);
}

}  // namespace

#if defined(_WIN32)

std::string hostName() { return environmentOr("COMPUTERNAME", "unknown"); }

std::string osAccountName() { return environmentOr("USERNAME", "unknown"); }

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

}  // namespace ithaca::apssh::profile
