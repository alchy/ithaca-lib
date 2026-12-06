// @component util
// @purpose   Dotazy na fyzickou pamet pocitace pro macOS a Windows.
// @depends   -
// @thread    any
#include <ithaca/util/sysinfo.h>

#include <cstddef>

#if defined(__APPLE__)
#  include <mach/mach.h>
#  include <sys/sysctl.h>
#elif defined(_WIN32)
#  include <windows.h>
#endif

namespace ithaca::util {

uint64_t systemTotalRamBytes() noexcept {
#if defined(__APPLE__)
    uint64_t memory = 0;
    size_t length = sizeof(memory);
    if (sysctlbyname("hw.memsize", &memory, &length, nullptr, 0) == 0) return memory;
    return 0;
#elif defined(_WIN32)
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) return static_cast<uint64_t>(status.ullTotalPhys);
    return 0;
#else
    return 0;   // neznama platforma
#endif
}

uint64_t systemAvailableRamBytes() noexcept {
#if defined(__APPLE__)
    vm_statistics64_data_t stats;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_size_t page_size = 0;
    const mach_port_t host = mach_host_self();
    if (host_page_size(host, &page_size) != KERN_SUCCESS) return 0;
    if (host_statistics64(host, HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&stats), &count) != KERN_SUCCESS) {
        return 0;
    }
    const uint64_t pages = static_cast<uint64_t>(stats.free_count) + stats.inactive_count + stats.purgeable_count;
    return pages * static_cast<uint64_t>(page_size);
#elif defined(_WIN32)
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) return static_cast<uint64_t>(status.ullAvailPhys);
    return 0;
#else
    return 0;   // neznama platforma
#endif
}

}  // namespace ithaca::util
