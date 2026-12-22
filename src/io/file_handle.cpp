// @component io
// @purpose   Nativni IFileHandle (POSIX pread, Windows ReadFile s pozici) a atomicka zamena souboru.
// @depends   util
// @thread    worker
//
// Prevzato z ithaca-legacy sdk/io/file_handle.cpp BEZ sifrovani (DecryptingFileHandle se neprenasi).
#include <ithaca/io/file_handle.h>

#include <ithaca/util/utf8_path.h>

#include <cstring>
#include <vector>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <cerrno>
#  include <fcntl.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace ithaca::io {

namespace {

#if defined(_WIN32)

// Text systemove chyby Windows (anglicky, bez koncoveho konce radku).
std::string lastErrorText(DWORD code) {
    char buffer[256] = {};
    FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code,
                   MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), buffer, sizeof buffer, nullptr);
    std::string text(buffer);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
    return text.empty() ? ("error " + std::to_string(code)) : text;
}

// ReadFile se synchronnim handle a strukturou OVERLAPPED: kazde cteni nese vlastni absolutni
// pozici, sdileny ukazatel souboru se nikdy necte.
class Win32FileHandle final : public IFileHandle {
public:
    Win32FileHandle(HANDLE handle, uint64_t size) : handle_(handle), size_(size) {}
    ~Win32FileHandle() override { CloseHandle(handle_); }

    bool readAt(uint64_t offset, void* buffer, size_t n) const override {
        uint8_t* out = static_cast<uint8_t*>(buffer);
        while (n > 0) {
            OVERLAPPED overlapped{};
            overlapped.Offset = static_cast<DWORD>(offset & 0xFFFFFFFFu);
            overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32);
            const DWORD chunk = (n > 0x40000000u) ? 0x40000000u : static_cast<DWORD>(n);
            DWORD got = 0;
            if (!ReadFile(handle_, out, chunk, &got, &overlapped) || got == 0) return false;
            out += got;
            offset += got;
            n -= got;
        }
        return true;
    }
    uint64_t size() const override { return size_; }

private:
    HANDLE   handle_;
    uint64_t size_;
};

#else

class PosixFileHandle final : public IFileHandle {
public:
    PosixFileHandle(int fd, uint64_t size) : fd_(fd), size_(size) {}
    ~PosixFileHandle() override { ::close(fd_); }

    bool readAt(uint64_t offset, void* buffer, size_t n) const override {
        uint8_t* out = static_cast<uint8_t*>(buffer);
        while (n > 0) {
            const ssize_t got = ::pread(fd_, out, n, static_cast<off_t>(offset));
            if (got < 0 && errno == EINTR) continue;   // preruseno signalem - opakuj
            if (got <= 0) return false;                // 0 = konec souboru driv nez n bajtu, <0 = chyba
            out += got;
            offset += static_cast<uint64_t>(got);
            n -= static_cast<size_t>(got);
        }
        return true;
    }
    uint64_t size() const override { return size_; }

private:
    int      fd_;
    uint64_t size_;
};

#endif

void setError(std::string* err, const std::string& text) {
    if (err) *err = text;
}

}  // namespace

std::shared_ptr<IFileHandle> openFileHandle(const std::string& path, std::string* err) {
#if defined(_WIN32)
    // FILE_SHARE_DELETE: soubor jde nahradit (replaceFile), i kdyz ho prave cteme.
    const std::wstring wide = util::u8path(path).wstring();
    HANDLE handle = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        setError(err, "cannot open " + path + " (" + lastErrorText(GetLastError()) + ")");
        return nullptr;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(handle, &size)) {
        setError(err, "cannot get size of " + path + " (" + lastErrorText(GetLastError()) + ")");
        CloseHandle(handle);
        return nullptr;
    }
    return std::make_shared<Win32FileHandle>(handle, static_cast<uint64_t>(size.QuadPart));
#else
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        setError(err, "cannot open " + path + " (" + std::strerror(errno) + ")");
        return nullptr;
    }
    struct stat info{};
    if (::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)) {
        setError(err, "not a regular file: " + path);
        ::close(fd);
        return nullptr;
    }
    return std::make_shared<PosixFileHandle>(fd, static_cast<uint64_t>(info.st_size));
#endif
}

bool replaceFile(const std::string& from, const std::string& to, std::string* err) {
#if defined(_WIN32)
    const std::wstring wide_from = util::u8path(from).wstring();
    const std::wstring wide_to = util::u8path(to).wstring();
    // Cil muze mit prave otevreny ctenar BEZ FILE_SHARE_DELETE (jiny program, Python open()):
    // nahrazeni pak kratce selze odepretim pristupu. Zkousi se znovu, nejdele pul sekundy
    // (stejne jako zapisovatel v Pythonu, python/ithaca_artifact/store.py).
    constexpr int kAttempts = 50;
    DWORD last_error = ERROR_SUCCESS;
    for (int attempt = 0; attempt < kAttempts; ++attempt) {
        if (attempt > 0) Sleep(10);
        // 1) POSIX semantika: nahradi i otevreny cil (ma-li FILE_SHARE_DELETE). Windows 10 1607+, NTFS.
        //    GENERIC_WRITE kvuli FlushFileBuffers po prejmenovani (zapis prejmenovani na disk, jako
        //    MOVEFILE_WRITE_THROUGH ve vetvi 2).
        HANDLE handle = CreateFileW(wide_from.c_str(), DELETE | SYNCHRONIZE | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle != INVALID_HANDLE_VALUE) {
            const size_t bytes = sizeof(FILE_RENAME_INFO) + wide_to.size() * sizeof(wchar_t);
            std::vector<uint8_t> buffer(bytes, 0);
            auto* info = reinterpret_cast<FILE_RENAME_INFO*>(buffer.data());
            info->Flags = 0x1 | 0x2;   // FILE_RENAME_FLAG_REPLACE_IF_EXISTS | FILE_RENAME_FLAG_POSIX_SEMANTICS
            info->RootDirectory = nullptr;
            info->FileNameLength = static_cast<DWORD>(wide_to.size() * sizeof(wchar_t));
            std::memcpy(info->FileName, wide_to.data(), wide_to.size() * sizeof(wchar_t));
            constexpr auto kFileRenameInfoEx = static_cast<FILE_INFO_BY_HANDLE_CLASS>(22);
            const BOOL ok = SetFileInformationByHandle(handle, kFileRenameInfoEx, info, static_cast<DWORD>(bytes));
            // Prejmenovani musi byt na disku drive, nez volajici ohlasi uspech (po vypadku proudu jinak
            // muze zustat stary obsah). Selhani zapisu = chyba: cil uz ma novy obsah, ale bez zaruky.
            const BOOL flushed = ok && FlushFileBuffers(handle);
            const DWORD flush_error = ok && !flushed ? GetLastError() : ERROR_SUCCESS;
            CloseHandle(handle);
            if (flushed) return true;
            if (ok) {
                setError(err, "replaced, but cannot flush the rename to disk (" + lastErrorText(flush_error) + ")");
                return false;
            }
        }
        // 2) Klasicke nahrazeni (starsi Windows, FAT) - selze, kdyz je cil otevreny.
        if (MoveFileExW(wide_from.c_str(), wide_to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        last_error = GetLastError();
        // Jina chyba nez "nekdo ma cil otevreny" se cekanim nespravi.
        if (last_error != ERROR_ACCESS_DENIED && last_error != ERROR_SHARING_VIOLATION) break;
    }
    setError(err, lastErrorText(last_error));
    return false;
#else
    if (::rename(from.c_str(), to.c_str()) == 0) return true;
    setError(err, std::strerror(errno));
    return false;
#endif
}

}  // namespace ithaca::io
