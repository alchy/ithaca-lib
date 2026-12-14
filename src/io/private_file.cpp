// @component io
// @purpose   Soubor jen pro uzivatele procesu (POSIX 0600, Windows chraneny ACL) s atomickym zapisem, kontrola prav a vyhradni zamek souborem.
// @depends   util
// @thread    worker
#include <algorithm>
#include <ithaca/io/private_file.h>

#include <ithaca/io/file_handle.h>
#include <ithaca/util/utf8_path.h>

#include <filesystem>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#  include <windows.h>

#  include <aclapi.h>
#else
#  include <cerrno>
#  include <cstring>
#  include <fcntl.h>
#  include <sys/file.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace ithaca::io {

namespace {

Error ioError(const std::string& text) { return makeError(ErrorCode::Io, text); }

void removeQuietly(const std::string& path) {
    std::error_code ec;
    std::filesystem::remove(util::u8path(path), ec);
}

#if defined(_WIN32)

std::string systemError(DWORD code) { return "Windows error " + std::to_string(code); }

// SID uzivatele procesu (v bufferu `storage`); nullptr pri chybe.
PSID currentUserSid(std::vector<uint8_t>& storage) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return nullptr;
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    storage.assign(size, 0);
    const BOOL ok = size != 0 && GetTokenInformation(token, TokenUser, storage.data(), size, &size);
    CloseHandle(token);
    if (!ok) return nullptr;
    return reinterpret_cast<TOKEN_USER*>(storage.data())->User.Sid;
}

#endif

}  // namespace

Status writePrivateFile(const std::string& path, std::span<const uint8_t> data) {
    const std::string temp = path + ".tmp";
#if defined(_WIN32)
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    // Chraneny ACL s jedinym zaznamem: plny pristup pro uzivatele procesu.
    const DWORD acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(user);
    std::vector<uint8_t> acl_storage(acl_size, 0);
    const PACL acl = reinterpret_cast<PACL>(acl_storage.data());
    SECURITY_DESCRIPTOR descriptor;
    if (!InitializeAcl(acl, acl_size, ACL_REVISION) || !AddAccessAllowedAce(acl, ACL_REVISION, GENERIC_ALL, user) ||
        !InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) ||
        !SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
        return ioError("cannot build the access list: " + systemError(GetLastError()));
    }
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), &descriptor, FALSE};
    const std::wstring wide = util::u8path(temp).wstring();
    DeleteFileW(wide.c_str());   // zbytek po padu: CREATE_NEW chce, aby prava urcil tento zapis
    const HANDLE file = CreateFileW(wide.c_str(), GENERIC_WRITE, 0, &attributes, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return ioError("cannot create " + temp + ": " + systemError(GetLastError()));
    bool   ok = true;
    size_t offset = 0;
    while (ok && offset < data.size()) {
        const DWORD part = static_cast<DWORD>(std::min<size_t>(data.size() - offset, 1u << 20));
        DWORD       written = 0;
        ok = WriteFile(file, data.data() + offset, part, &written, nullptr) && written == part;
        offset += part;
    }
    ok = ok && FlushFileBuffers(file);
    const DWORD write_error = GetLastError();
    CloseHandle(file);
    if (!ok) {
        removeQuietly(temp);
        return ioError("cannot write " + temp + ": " + systemError(write_error));
    }
#else
    ::unlink(temp.c_str());   // zbytek po padu: O_EXCL chce, aby prava urcil tento zapis
    const int fd = ::open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) return ioError("cannot create " + temp + ": " + std::strerror(errno));
    bool   ok = ::fchmod(fd, 0600) == 0;   // umask prava jen ubira; pro jistotu presne 0600
    size_t offset = 0;
    while (ok && offset < data.size()) {
        const ssize_t written = ::write(fd, data.data() + offset, data.size() - offset);
        if (written < 0 && errno == EINTR) continue;
        ok = written > 0;
        if (ok) offset += static_cast<size_t>(written);
    }
    ok = ok && ::fsync(fd) == 0;
    const int write_error = errno;
    ::close(fd);
    if (!ok) {
        removeQuietly(temp);
        return ioError("cannot write " + temp + ": " + std::strerror(write_error));
    }
#endif
    std::string why;
    if (!replaceFile(temp, path, &why)) {
        removeQuietly(temp);
        return ioError("cannot replace " + path + " (" + why + ")");
    }
    return okStatus();
}

Result<bool> isPrivateFile(const std::string& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(util::u8path(path), ec)) return makeError(ErrorCode::NotFound, "no such file: " + path);
#if defined(_WIN32)
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    PACL                 acl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const std::wstring   wide = util::u8path(path).wstring();
    const DWORD status = GetNamedSecurityInfoW(wide.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &acl,
                                               nullptr, &descriptor);
    if (status != ERROR_SUCCESS) return ioError("cannot read the access list of " + path + ": " + systemError(status));
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD                       revision = 0;
    bool is_private = acl != nullptr && GetSecurityDescriptorControl(descriptor, &control, &revision) &&
                      (control & SE_DACL_PROTECTED) != 0;
    for (DWORD index = 0; is_private && index < acl->AceCount; ++index) {
        void* ace = nullptr;
        if (!GetAce(acl, index, &ace)) {
            is_private = false;
            break;
        }
        const ACE_HEADER* header = static_cast<const ACE_HEADER*>(ace);
        if (header->AceType == ACCESS_DENIED_ACE_TYPE) continue;
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
            is_private = false;
            break;
        }
        const ACCESS_ALLOWED_ACE* allowed = static_cast<const ACCESS_ALLOWED_ACE*>(ace);
        is_private = EqualSid(const_cast<PSID>(static_cast<const void*>(&allowed->SidStart)), user) != 0;
    }
    LocalFree(descriptor);
    return is_private;
#else
    struct stat info {};
    if (::stat(path.c_str(), &info) != 0) return ioError("cannot read the mode of " + path + ": " + std::strerror(errno));
    return (info.st_mode & 077) == 0 && info.st_uid == ::geteuid();
#endif
}

Result<std::unique_ptr<FileLock>> FileLock::acquire(const std::string& path) {
    std::unique_ptr<FileLock> lock(new FileLock());
    lock->path_ = path;
#if defined(_WIN32)
    // Vyhradni otevreni (zadne sdileni): druhe otevreni skonci chybou sdileni, dokud handle zije.
    const HANDLE handle = CreateFileW(util::u8path(path).wstring().c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        if (code == ERROR_SHARING_VIOLATION || code == ERROR_LOCK_VIOLATION) {
            return makeError(ErrorCode::Busy, "lock is held by another process: " + path);
        }
        return ioError("cannot create the lock file " + path + ": " + systemError(code));
    }
    lock->handle_ = handle;
#else
    const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) return ioError("cannot create the lock file " + path + ": " + std::strerror(errno));
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        const int code = errno;
        ::close(fd);
        if (code == EWOULDBLOCK) return makeError(ErrorCode::Busy, "lock is held by another process: " + path);
        return ioError("cannot lock " + path + ": " + std::strerror(code));
    }
    lock->fd_ = fd;
#endif
    return lock;
}

FileLock::~FileLock() {
#if defined(_WIN32)
    if (handle_ != nullptr) CloseHandle(static_cast<HANDLE>(handle_));
#else
    if (fd_ >= 0) ::close(fd_);   // zavreni zamek uvolni
#endif
}

}  // namespace ithaca::io
