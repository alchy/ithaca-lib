// @component io
// @purpose   Soubor a slozka jen pro uzivatele procesu (POSIX 0600/0700, Windows chraneny ACL) s atomickym zapisem, vynucenim a kontrolou prav a vyhradni zamek souborem.
// @depends   util
// @thread    worker
#include <ithaca/io/private_file.h>

#include <ithaca/io/file_handle.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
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

// Odstrani koncova lomitka (krome samotneho korene), aby lstat / O_NOFOLLOW na POSIX nepreslo
// pres koncovy symlink.
std::string trimTrailingSlashes(const std::string& path) {
    std::string out = path;
    while (out.size() > 1 && (out.back() == '/' || out.back() == '\\')) {
#if defined(_WIN32)
        if (out.size() == 3 && out[1] == ':') break;   // "C:\"
#endif
        out.pop_back();
    }
    return out;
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

// Sestavi ACL obsahujici jediny povolujici zaznam GENERIC_ALL pro `user`. Pro slozky zapne i
// dedeni na vnorene soubory a podslozky.
bool buildUserOnlyAcl(PSID user, bool inheritable_children, std::vector<uint8_t>& acl_storage, PACL& out_acl) {
    const DWORD acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(user);
    acl_storage.assign(acl_size, 0);
    out_acl = reinterpret_cast<PACL>(acl_storage.data());
    if (!InitializeAcl(out_acl, acl_size, ACL_REVISION)) return false;
    const DWORD ace_flags = inheritable_children ? (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE) : 0;
    return AddAccessAllowedAceEx(out_acl, ACL_REVISION, ace_flags, GENERIC_ALL, user) != FALSE;
}

Status applyProtectedUserDacl(const std::wstring& wide_path, const std::string& display_path, bool inheritable_children) {
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    std::vector<uint8_t> acl_storage;
    PACL acl = nullptr;
    if (!buildUserOnlyAcl(user, inheritable_children, acl_storage, acl)) {
        return ioError("cannot build the access list: " + systemError(GetLastError()));
    }
    std::wstring mutable_path = wide_path;
    const DWORD status = SetNamedSecurityInfoW(
        mutable_path.data(), SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
        nullptr, nullptr, acl, nullptr);
    if (status != ERROR_SUCCESS) {
        return ioError("cannot apply private ACL on " + display_path + ": " + systemError(status));
    }
    return okStatus();
}

Result<bool> hasProtectedUserOnlyDacl(const std::wstring& wide_path, const std::string& display_path) {
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    PACL                 acl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const DWORD status = GetNamedSecurityInfoW(wide_path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &acl,
                                               nullptr, &descriptor);
    if (status != ERROR_SUCCESS) return ioError("cannot read the access list of " + display_path + ": " + systemError(status));
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD                       revision = 0;
    bool is_private = acl != nullptr && acl->AceCount > 0 && GetSecurityDescriptorControl(descriptor, &control, &revision) &&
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
}

#endif

}  // namespace

Status writePrivateFile(const std::string& path, std::span<const uint8_t> data) {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "private file path is empty");
    const std::string temp = path + ".tmp";
#if defined(_WIN32)
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    std::vector<uint8_t> acl_storage;
    PACL acl = nullptr;
    SECURITY_DESCRIPTOR descriptor;
    if (!buildUserOnlyAcl(user, false, acl_storage, acl) ||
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
    int open_flags = O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC;
#ifdef O_NOFOLLOW
    open_flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(temp.c_str(), open_flags, 0600);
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
    if (path.empty()) return makeError(ErrorCode::NotFound, "no such file: <empty>");
    const std::string clean = trimTrailingSlashes(path);
#if defined(_WIN32)
    std::error_code ec;
    const std::filesystem::path fs_path = util::u8path(clean);
    const std::filesystem::file_status st = std::filesystem::symlink_status(fs_path, ec);
    if (ec || st.type() == std::filesystem::file_type::not_found) {
        return makeError(ErrorCode::NotFound, "no such file: " + path);
    }
    if (st.type() == std::filesystem::file_type::symlink) return false;
    if (st.type() != std::filesystem::file_type::regular) {
        return makeError(ErrorCode::NotFound, "no such file: " + path);
    }
    return hasProtectedUserOnlyDacl(fs_path.wstring(), path);
#else
    struct stat info {};
    if (::lstat(clean.c_str(), &info) != 0) {
        const int code = errno;
        if (code == ENOENT || code == ENOTDIR) return makeError(ErrorCode::NotFound, "no such file: " + path);
        return ioError("cannot read the mode of " + path + ": " + std::strerror(code));
    }
    if (S_ISLNK(info.st_mode)) return false;
    if (!S_ISREG(info.st_mode)) return makeError(ErrorCode::NotFound, "no such file: " + path);
    return (info.st_mode & 077) == 0 && info.st_uid == ::geteuid();
#endif
}

Status enforcePrivateFile(const std::string& path) {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "private file path is empty");
    const std::string clean = trimTrailingSlashes(path);
#if defined(_WIN32)
    std::error_code ec;
    const std::filesystem::path fs_path = util::u8path(clean);
    const std::filesystem::file_status st = std::filesystem::symlink_status(fs_path, ec);
    if (ec || st.type() == std::filesystem::file_type::not_found) {
        return makeError(ErrorCode::NotFound, "no such file: " + path);
    }
    if (st.type() == std::filesystem::file_type::symlink) {
        return ioError("refusing to enforce permissions on symlink: " + path);
    }
    if (st.type() != std::filesystem::file_type::regular) {
        return makeError(ErrorCode::InvalidArgument, "not a regular file: " + path);
    }
    return applyProtectedUserDacl(fs_path.wstring(), path, false);
#else
    int open_flags = O_RDONLY | O_CLOEXEC;
#ifdef O_NOFOLLOW
    open_flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(clean.c_str(), open_flags);
    if (fd < 0) {
        const int code = errno;
        if (code == ENOENT || code == ENOTDIR) return makeError(ErrorCode::NotFound, "no such file: " + path);
        if (code == ELOOP) return ioError("refusing to enforce permissions on symlink: " + path);
        return ioError("cannot open " + path + ": " + std::strerror(code));
    }
    struct stat info {};
    if (::fstat(fd, &info) != 0) {
        const int code = errno;
        ::close(fd);
        return ioError("cannot stat " + path + ": " + std::strerror(code));
    }
    if (!S_ISREG(info.st_mode)) {
        ::close(fd);
        return makeError(ErrorCode::InvalidArgument, "not a regular file: " + path);
    }
    if (info.st_uid != ::geteuid()) {
        ::close(fd);
        return ioError("file is not owned by the current user: " + path);
    }
    if (::fchmod(fd, 0600) != 0) {
        const int code = errno;
        ::close(fd);
        return ioError("cannot set 0600 on " + path + ": " + std::strerror(code));
    }
    const bool stat_ok = ::fstat(fd, &info) == 0 && (info.st_mode & 077) == 0;
    ::close(fd);
    if (!stat_ok) return ioError("permissions check failed after chmod 0600 on " + path);
    return okStatus();
#endif
}

Status ensurePrivateDirectory(const std::string& path) {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "private directory path is empty");
    const std::string clean = trimTrailingSlashes(path);
    const std::filesystem::path fs_path = util::u8path(clean);
    std::error_code ec;
    const std::filesystem::path parent = fs_path.parent_path();
    if (!parent.empty() && !std::filesystem::exists(parent, ec)) {
        std::filesystem::create_directories(parent, ec);
        if (ec) return ioError("cannot create parent directories for " + path + ": " + ec.message());
    }
#if defined(_WIN32)
    const std::filesystem::file_status st = std::filesystem::symlink_status(fs_path, ec);
    if (!ec && st.type() == std::filesystem::file_type::symlink) {
        return ioError("refusing to use symlink as private directory: " + path);
    }
    if (!ec && st.type() != std::filesystem::file_type::not_found && st.type() != std::filesystem::file_type::directory) {
        return ioError("path exists and is not a directory: " + path);
    }
    const std::wstring wide = fs_path.wstring();
    if (st.type() == std::filesystem::file_type::not_found || ec) {
        std::vector<uint8_t> sid_storage;
        const PSID user = currentUserSid(sid_storage);
        if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
        std::vector<uint8_t> acl_storage;
        PACL acl = nullptr;
        SECURITY_DESCRIPTOR descriptor;
        if (!buildUserOnlyAcl(user, true, acl_storage, acl) ||
            !InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
            !SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) ||
            !SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
            return ioError("cannot build the directory access list: " + systemError(GetLastError()));
        }
        SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), &descriptor, FALSE};
        if (!CreateDirectoryW(wide.c_str(), &attributes)) {
            const DWORD err = GetLastError();
            if (err != ERROR_ALREADY_EXISTS) {
                return ioError("cannot create directory " + path + ": " + systemError(err));
            }
        }
    }
    return applyProtectedUserDacl(wide, path, true);
#else
    if (::mkdir(clean.c_str(), 0700) != 0 && errno != EEXIST) {
        return ioError("cannot create directory " + path + ": " + std::strerror(errno));
    }
    int open_flags = O_RDONLY | O_CLOEXEC;
#ifdef O_DIRECTORY
    open_flags |= O_DIRECTORY;
#endif
#ifdef O_NOFOLLOW
    open_flags |= O_NOFOLLOW;
#endif
    const int dir_fd = ::open(clean.c_str(), open_flags);
    if (dir_fd < 0) {
        const int code = errno;
        if (code == ELOOP) return ioError("refusing to use symlink as private directory: " + path);
        if (code == ENOTDIR) return ioError("path exists and is not a directory: " + path);
        return ioError("cannot open directory " + path + ": " + std::strerror(code));
    }
    struct stat info {};
    if (::fstat(dir_fd, &info) != 0) {
        const int code = errno;
        ::close(dir_fd);
        return ioError("cannot stat directory " + path + ": " + std::strerror(code));
    }
    if (!S_ISDIR(info.st_mode)) {
        ::close(dir_fd);
        return ioError("path exists and is not a directory: " + path);
    }
    if (info.st_uid != ::geteuid()) {
        ::close(dir_fd);
        return ioError("directory is not owned by the current user: " + path);
    }
    if (::fchmod(dir_fd, 0700) != 0) {
        const int code = errno;
        ::close(dir_fd);
        return ioError("cannot set 0700 on directory " + path + ": " + std::strerror(code));
    }
    const bool stat_ok = ::fstat(dir_fd, &info) == 0 && (info.st_mode & 077) == 0;
    ::close(dir_fd);
    if (!stat_ok) return ioError("permissions check failed after chmod 0700 on " + path);
    return okStatus();
#endif
}

Result<bool> isPrivateDirectory(const std::string& path) {
    if (path.empty()) return makeError(ErrorCode::NotFound, "no such directory: <empty>");
    const std::string clean = trimTrailingSlashes(path);
#if defined(_WIN32)
    std::error_code ec;
    const std::filesystem::path fs_path = util::u8path(clean);
    const std::filesystem::file_status st = std::filesystem::symlink_status(fs_path, ec);
    if (ec || st.type() == std::filesystem::file_type::not_found) {
        return makeError(ErrorCode::NotFound, "no such directory: " + path);
    }
    if (st.type() == std::filesystem::file_type::symlink) return false;
    if (st.type() != std::filesystem::file_type::directory) {
        return makeError(ErrorCode::NotFound, "no such directory: " + path);
    }
    return hasProtectedUserOnlyDacl(fs_path.wstring(), path);
#else
    struct stat info {};
    if (::lstat(clean.c_str(), &info) != 0) {
        const int code = errno;
        if (code == ENOENT || code == ENOTDIR) return makeError(ErrorCode::NotFound, "no such directory: " + path);
        return ioError("cannot read the mode of " + path + ": " + std::strerror(code));
    }
    if (S_ISLNK(info.st_mode)) return false;
    if (!S_ISDIR(info.st_mode)) return makeError(ErrorCode::NotFound, "no such directory: " + path);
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
    int open_flags = O_RDWR | O_CREAT | O_CLOEXEC;
#ifdef O_NOFOLLOW
    open_flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(path.c_str(), open_flags, 0600);
    if (fd < 0) return ioError("cannot create the lock file " + path + ": " + std::strerror(errno));
    (void)::fchmod(fd, 0600);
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
