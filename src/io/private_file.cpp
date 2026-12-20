// @component io
// @purpose   Soubor a slozka jen pro uzivatele procesu (POSIX 0600/0700, Windows chraneny ACL): atomicky zapis, kontrola prav, soukroma slozka a vyhradni zamek souborem.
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

// ---- Soukroma slozka (doplnek S19 bod 19) ------------------------------------------------------

namespace {

// Bez koncovych oddelovacu (krome korene), aby lstat a O_NOFOLLOW posuzovaly samotnou slozku,
// ne cil koncoveho symlinku ("odkaz/" by symlink nasledovalo).
std::string withoutTrailingSeparators(const std::string& path) {
    std::string out = path;
    while (out.size() > 1 && (out.back() == '/' || out.back() == '\\')) {
#if defined(_WIN32)
        if (out.size() == 3 && out[1] == ':') break;   // "C:\" je koren disku
#endif
        out.pop_back();
    }
    return out;
}

#if defined(_WIN32)

// ACL s jedinym zaznamem: plny pristup jen pro uzivatele procesu, dedeny do vnorenych souboru a
// slozek. FILE_ALL_ACCESS misto GENERIC_ALL: zaznam nese uz namapovana prava, AccessCheck ho bere primo.
Status buildUserOnlyDirectoryAcl(std::vector<uint8_t>& sid_storage, std::vector<uint8_t>& acl_storage, PACL& acl) {
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    const DWORD acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(user);
    acl_storage.assign(acl_size, 0);
    acl = reinterpret_cast<PACL>(acl_storage.data());
    if (!InitializeAcl(acl, acl_size, ACL_REVISION) ||
        !AddAccessAllowedAceEx(acl, ACL_REVISION, OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE, FILE_ALL_ACCESS, user)) {
        return ioError("cannot build the access list: " + systemError(GetLastError()));
    }
    return okStatus();
}

// Stejna kontrola jako v isPrivateFile (tam zustava beze zmeny - doplnek jen pridava).
Result<bool> hasUserOnlyProtectedAcl(const std::wstring& wide, const std::string& path) {
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    PACL                 acl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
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
}

#endif

}  // namespace

Status ensurePrivateDirectory(const std::string& path) {
    if (path.empty()) return makeError(ErrorCode::InvalidArgument, "private directory path is empty");
    const std::string           clean = withoutTrailingSeparators(path);
    const std::filesystem::path fs_path = util::u8path(clean);
    std::error_code             ec;
    const std::filesystem::path parent = fs_path.parent_path();
    if (!parent.empty() && parent != fs_path) {
        std::filesystem::create_directories(parent, ec);
        if (ec) return ioError("cannot create the parent directories of " + path + ": " + ec.message());
    }
#if defined(_WIN32)
    const std::filesystem::file_status st = std::filesystem::symlink_status(fs_path, ec);
    if (ec && ec != std::errc::no_such_file_or_directory) {
        return ioError("cannot read the type of " + path + ": " + ec.message());
    }
    const std::filesystem::file_type type = ec ? std::filesystem::file_type::not_found : st.type();
    const std::wstring               wide = fs_path.wstring();
    std::vector<uint8_t>             sid_storage;
    std::vector<uint8_t>             acl_storage;
    PACL                             acl = nullptr;
    if (const Status built = buildUserOnlyDirectoryAcl(sid_storage, acl_storage, acl); !built.ok()) return built;
    if (type == std::filesystem::file_type::not_found) {
        // Nova slozka vznika rovnou s chranenym ACL (zadna chvile s pravy zdedenymi z nadrazene slozky).
        SECURITY_DESCRIPTOR descriptor;
        if (!InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
            !SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) ||
            !SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
            return ioError("cannot build the security descriptor: " + systemError(GetLastError()));
        }
        SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), &descriptor, FALSE};
        if (!CreateDirectoryW(wide.c_str(), &attributes)) {
            const DWORD code = GetLastError();
            if (code != ERROR_ALREADY_EXISTS) return ioError("cannot create the directory " + path + ": " + systemError(code));
        }
        const std::filesystem::file_status created = std::filesystem::symlink_status(fs_path, ec);
        if (ec || created.type() != std::filesystem::file_type::directory) {
            return ioError("path is not a directory: " + path);
        }
    } else if (type != std::filesystem::file_type::directory) {
        // symlink, junction, soubor: soukromou slozku z nich nedelame
        return ioError("path is not a directory (or is a link): " + path);
    }
    // Prava se meni pres popisovac otevreny bez nasledovani reparse pointu (junction, symlink): mezi
    // kontrolou typu a zmenou ACL nikdo nepodstrci jinou slozku (obdoba O_NOFOLLOW na POSIX).
    const HANDLE handle = CreateFileW(wide.c_str(), READ_CONTROL | WRITE_DAC, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return ioError("cannot open the directory " + path + ": " + systemError(GetLastError()));
    Status                     result = okStatus();
    BY_HANDLE_FILE_INFORMATION info{};
    PSID                       owner = nullptr;
    PSECURITY_DESCRIPTOR       owner_descriptor = nullptr;
    if (!GetFileInformationByHandle(handle, &info)) {
        result = ioError("cannot read the type of " + path + ": " + systemError(GetLastError()));
    } else if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 || (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        result = ioError("path is not a directory (or is a link): " + path);
    } else if (const DWORD read = GetSecurityInfo(handle, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr, nullptr,
                                                  &owner_descriptor);
               read != ERROR_SUCCESS) {
        result = ioError("cannot read the owner of " + path + ": " + systemError(read));
    } else {
        // Vlastnik musi byt uzivatel procesu; u spravce se zvysenymi pravy zaklada Windows slozky se
        // skupinou Administrators jako vlastnikem - i ta se prijme (clen skupiny je tentyz uzivatel).
        std::vector<uint8_t> admins(SECURITY_MAX_SID_SIZE);
        DWORD                admins_size = static_cast<DWORD>(admins.size());
        const bool is_admins = CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, admins.data(), &admins_size) &&
                               EqualSid(owner, admins.data());
        if (!EqualSid(owner, reinterpret_cast<TOKEN_USER*>(sid_storage.data())->User.Sid) && !is_admins) {
            result = ioError("directory belongs to another user: " + path);
        } else if (const DWORD set = SetSecurityInfo(handle, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                                                     nullptr, nullptr, acl, nullptr);
                   set != ERROR_SUCCESS) {
            result = ioError("cannot set the access list of " + path + ": " + systemError(set));
        }
    }
    if (owner_descriptor != nullptr) LocalFree(owner_descriptor);
    CloseHandle(handle);
    return result;
#else
    if (::mkdir(clean.c_str(), 0700) != 0 && errno != EEXIST) {
        return ioError("cannot create the directory " + path + ": " + std::strerror(errno));
    }
    // Prava se meni pres popisovac otevreny bez nasledovani symlinku: nikdo nam mezi kontrolou a
    // chmod nepodstrci jinou slozku.
    const int fd = ::open(clean.c_str(), O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW);
    if (fd < 0) {
        const int code = errno;
        if (code == ELOOP) return ioError("path is a symlink, not a directory: " + path);
        if (code == ENOTDIR) return ioError("path is not a directory: " + path);
        return ioError("cannot open the directory " + path + ": " + std::strerror(code));
    }
    struct stat info {};
    Status      result = okStatus();
    if (::fstat(fd, &info) != 0) {
        result = ioError("cannot read the mode of " + path + ": " + std::strerror(errno));
    } else if (!S_ISDIR(info.st_mode)) {
        result = ioError("path is not a directory: " + path);
    } else if (info.st_uid != ::geteuid()) {
        result = ioError("directory belongs to another user: " + path);
    } else if ((info.st_mode & 07777) != 0700 && ::fchmod(fd, 0700) != 0) {
        result = ioError("cannot set the mode 0700 on " + path + ": " + std::strerror(errno));
    }
    ::close(fd);
    return result;
#endif
}

Result<bool> isPrivateDirectory(const std::string& path) {
    if (path.empty()) return makeError(ErrorCode::NotFound, "no such directory: (empty path)");
    const std::string clean = withoutTrailingSeparators(path);
#if defined(_WIN32)
    std::error_code                    ec;
    const std::filesystem::path        fs_path = util::u8path(clean);
    const std::filesystem::file_status st = std::filesystem::symlink_status(fs_path, ec);
    if (ec || st.type() == std::filesystem::file_type::not_found) return makeError(ErrorCode::NotFound, "no such directory: " + path);
    if (st.type() == std::filesystem::file_type::symlink) return false;   // kazdy odkaz (i na soubor nebo visici)
    if (st.type() != std::filesystem::file_type::directory) return makeError(ErrorCode::NotFound, "no such directory: " + path);
    return hasUserOnlyProtectedAcl(fs_path.wstring(), path);
#else
    struct stat info {};
    if (::lstat(clean.c_str(), &info) != 0) {
        const int code = errno;
        if (code == ENOENT || code == ENOTDIR) return makeError(ErrorCode::NotFound, "no such directory: " + path);
        return ioError("cannot read the mode of " + path + ": " + std::strerror(code));
    }
    if (S_ISLNK(info.st_mode)) return false;   // kazdy odkaz (i na soubor nebo visici) neni soukroma slozka
    if (!S_ISDIR(info.st_mode)) return makeError(ErrorCode::NotFound, "no such directory: " + path);
    return (info.st_mode & 077) == 0 && info.st_uid == ::geteuid();
#endif
}

}  // namespace ithaca::io
