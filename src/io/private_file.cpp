// @component io
// @purpose   Soubor a slozka jen pro uzivatele procesu (POSIX 0600/0700, Windows chraneny ACL): soukroma slozka, atomicky zapis, fail-closed cteni, prepsani se smazanim, kontrola prav a vyhradni zamek souborem.
// @depends   util, log
// @thread    worker
#include <algorithm>
#include <ithaca/io/private_file.h>

#include <ithaca/io/file_handle.h>
#include <ithaca/log/log.h>
#include <ithaca/util/utf8_path.h>

#include <cstring>
#include <filesystem>
#include <optional>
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

// Prepise bajty nulami (volatile: zapis nejde vypustit) - prectena data muzou byt tajemstvi.
void wipeBytes(std::vector<uint8_t>& bytes) noexcept {
    volatile uint8_t* data = bytes.data();
    for (size_t index = 0; index < bytes.size(); ++index) data[index] = 0;
}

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

// Smi soubor nebo slozka s vlastnikem `owner` patrit uzivateli procesu `user`? Uzivatel sam, nebo
// skupina Administrators (tak zaklada soubory spravce se zvysenymi pravy; prijima se v kazdem procesu -
// spravce ACL obejde tak jako tak). Cizi vlastnik muze ACL kdykoli zmenit (WRITE_DAC vlastnika).
bool ownerIsUser(PSID owner, PSID user) {
    if (owner == nullptr) return false;
    if (EqualSid(owner, user)) return true;
    std::vector<uint8_t> admins(SECURITY_MAX_SID_SIZE);
    DWORD                admins_size = static_cast<DWORD>(admins.size());
    return CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, admins.data(), &admins_size) && EqualSid(owner, admins.data());
}

// Je objekt (otevreny handle) soukromy: vlastnik je uzivatel (ownerIsUser), ACL je chraneny, jeho
// povolujici zaznamy patri jen uzivateli a aspon jeden tam je? Jedina kontrola ACL pro soubory i
// slozky (isPrivateFile, cteni soukromeho souboru, slozky). require_inherit (slozka): zaznam uzivatele se navic dedi
// do souboru i slozek (OI|CI, ne jen dedici) - jinak by nove soubory dostaly vychozi DACL z tokenu.
// Chyba cteni = Io s kodem systemu (ne tiche false).
Result<bool> handleHasUserOnlyAcl(HANDLE handle, const std::string& path, PSID user, bool require_inherit) {
    PACL                 acl = nullptr;
    PSID                 owner = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const DWORD status = GetSecurityInfo(handle, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner,
                                         nullptr, &acl, nullptr, &descriptor);
    if (status != ERROR_SUCCESS) return ioError("cannot read the access list of " + path + ": " + systemError(status));
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD                       revision = 0;
    if (acl != nullptr && !GetSecurityDescriptorControl(descriptor, &control, &revision)) {
        const DWORD code = GetLastError();
        LocalFree(descriptor);
        return ioError("cannot read the access list of " + path + ": " + systemError(code));
    }
    bool is_private = acl != nullptr && (control & SE_DACL_PROTECTED) != 0 && ownerIsUser(owner, user);
    bool inherits = !require_inherit;
    bool has_user = false;   // prazdny DACL (nikdo nema pristup) neni "soukromy soubor uzivatele"
    for (DWORD index = 0; is_private && index < acl->AceCount; ++index) {
        void* ace = nullptr;
        if (!GetAce(acl, index, &ace)) {
            const DWORD code = GetLastError();
            LocalFree(descriptor);
            return ioError("cannot read the access list of " + path + ": " + systemError(code));
        }
        const ACE_HEADER* header = static_cast<const ACE_HEADER*>(ace);
        if (header->AceType == ACCESS_DENIED_ACE_TYPE) continue;
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
            is_private = false;
            break;
        }
        const ACCESS_ALLOWED_ACE* allowed = static_cast<const ACCESS_ALLOWED_ACE*>(ace);
        is_private = EqualSid(const_cast<PSID>(static_cast<const void*>(&allowed->SidStart)), user) != 0;
        has_user = has_user || is_private;
        constexpr BYTE kInheritBoth = OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE;
        if (is_private && (header->AceFlags & kInheritBoth) == kInheritBoth && (header->AceFlags & INHERIT_ONLY_ACE) == 0) {
            inherits = true;
        }
    }
    LocalFree(descriptor);
    return is_private && has_user && inherits;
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
    // Handle bez FILE_FLAG_OPEN_REPARSE_POINT: jako drive se kontroluje cil odkazu (readPrivateFile
    // odkaz odmita sam).
    const std::wstring wide = util::u8path(path).wstring();
    const HANDLE       file = CreateFileW(wide.c_str(), READ_CONTROL, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (file == INVALID_HANDLE_VALUE) return ioError("cannot open " + path + ": " + systemError(GetLastError()));
    const Result<bool> is_private = handleHasUserOnlyAcl(file, path, user, false);
    CloseHandle(file);
    return is_private;
#else
    struct stat info {};
    if (::stat(path.c_str(), &info) != 0) return ioError("cannot read the mode of " + path + ": " + std::strerror(errno));
    return (info.st_mode & 077) == 0 && info.st_uid == ::geteuid();
#endif
}

// --- Cteni soukromeho souboru a prepsani se smazanim (doplnky) ------------------------------------

namespace {

constexpr size_t kShredChunkSize = 64 * 1024;

#if defined(_WIN32)

// Otevreny soubor pro cteni nebo prepis; zavre se s objektem.
struct WindowsFile {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~WindowsFile() {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    }
};

// Je ACL otevreneho souboru chraneny a povoluje pristup jen uzivateli procesu? (stejna pravidla
// jako isPrivateFile, ale nad handle - bez zameny souboru mezi kontrolou a ctenim)
Result<bool> handleIsPrivate(HANDLE file, const std::string& path) {
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) return ioError("cannot read the user of the process: " + systemError(GetLastError()));
    return handleHasUserOnlyAcl(file, path, user, false);
}

// Bezny soubor na disku, ne odkaz (reparse point) ani slozka.
Status checkRegularHandle(HANDLE file, const std::string& path) {
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(file, &info)) {
        return ioError("cannot read the attributes of " + path + ": " + systemError(GetLastError()));
    }
    if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        return ioError("refusing a symbolic link or reparse point: " + path);
    }
    if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 || GetFileType(file) != FILE_TYPE_DISK) {
        return ioError("not a regular file: " + path);
    }
    return okStatus();
}

Error openError(DWORD code, const std::string& path) {
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return makeError(ErrorCode::NotFound, "no such file: " + path);
    return ioError("cannot open " + path + ": " + systemError(code));
}

#else

// Otevreny popisovac; zavre se s objektem.
struct FileDescriptor {
    int fd = -1;
    ~FileDescriptor() {
        if (fd >= 0) ::close(fd);
    }
};

Error openError(int code, const std::string& path) {
    if (code == ENOENT) return makeError(ErrorCode::NotFound, "no such file: " + path);
    // ELOOP (Linux, macOS) a EMLINK (FreeBSD) = posledni clanek cesty je symbolicky odkaz.
    if (code == ELOOP || code == EMLINK) return ioError("refusing a symbolic link: " + path);
    return ioError("cannot open " + path + ": " + std::strerror(code));
}

#endif

// Otevre soukromy soubor ke cteni a vrati jeho velikost; vse ostatni je chyba (fail-closed).
#if defined(_WIN32)
Result<uint64_t> openPrivateForRead(const std::string& path, WindowsFile& file) {
    file.handle = CreateFileW(util::u8path(path).wstring().c_str(), GENERIC_READ | READ_CONTROL, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file.handle == INVALID_HANDLE_VALUE) return openError(GetLastError(), path);
    const Status regular = checkRegularHandle(file.handle, path);
    if (!regular.ok()) return regular;
    const Result<bool> is_private = handleIsPrivate(file.handle, path);
    if (!is_private.ok()) return is_private.error();
    if (!is_private.value()) return ioError("file is accessible to other users: " + path);
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file.handle, &size)) return ioError("cannot read the size of " + path + ": " + systemError(GetLastError()));
    return static_cast<uint64_t>(size.QuadPart);
}

// Precte az buffer.size() bajtu; vraci pocet. Chyba: Io.
Result<size_t> readUpTo(WindowsFile& file, std::span<uint8_t> buffer, const std::string& path) {
    size_t total = 0;
    while (total < buffer.size()) {
        const DWORD part = static_cast<DWORD>(std::min<size_t>(buffer.size() - total, 1u << 20));
        DWORD       read = 0;
        if (!ReadFile(file.handle, buffer.data() + total, part, &read, nullptr)) {
            return ioError("cannot read " + path + ": " + systemError(GetLastError()));
        }
        if (read == 0) break;
        total += read;
    }
    return total;
}
#else
Result<uint64_t> openPrivateForRead(const std::string& path, FileDescriptor& file) {
    file.fd = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (file.fd < 0) return openError(errno, path);
    struct stat info {};
    if (::fstat(file.fd, &info) != 0) return ioError("cannot read the mode of " + path + ": " + std::strerror(errno));
    if (!S_ISREG(info.st_mode)) return ioError("not a regular file: " + path);
    if (info.st_uid != ::geteuid()) return ioError("file is owned by another user: " + path);
    if ((info.st_mode & 077) != 0) return ioError("file is accessible to other users: " + path);
    return static_cast<uint64_t>(info.st_size);
}

Result<size_t> readUpTo(FileDescriptor& file, std::span<uint8_t> buffer, const std::string& path) {
    size_t total = 0;
    while (total < buffer.size()) {
        const ssize_t read = ::read(file.fd, buffer.data() + total, buffer.size() - total);
        if (read < 0 && errno == EINTR) continue;
        if (read < 0) return ioError("cannot read " + path + ": " + std::strerror(errno));
        if (read == 0) break;
        total += static_cast<size_t>(read);
    }
    return total;
}
#endif

// Po precteni `limit` bajtu: je v souboru jeste neco? (soubor narostl behem cteni)
template <typename File>
Result<bool> hasMoreData(File& file, const std::string& path) {
    uint8_t probe[1] = {0};
    const Result<size_t> extra = readUpTo(file, probe, path);
    probe[0] = 0;
    if (!extra.ok()) return extra.error();
    return extra.value() != 0;
}

Error tooLarge(const std::string& path, size_t limit) {
    return makeError(ErrorCode::Format, "file is larger than " + std::to_string(limit) + " bytes: " + path);
}

Result<size_t> readIntoUnlogged(const std::string& path, std::span<uint8_t> buffer) {
#if defined(_WIN32)
    WindowsFile file;
#else
    FileDescriptor file;
#endif
    const Result<uint64_t> size = openPrivateForRead(path, file);
    if (!size.ok()) return size.error();
    if (size.value() > buffer.size()) return tooLarge(path, buffer.size());
    const Result<size_t> read = readUpTo(file, buffer, path);
    if (!read.ok()) return read.error();
    if (read.value() == buffer.size()) {
        const Result<bool> more = hasMoreData(file, path);
        if (!more.ok()) return more.error();
        if (more.value()) return tooLarge(path, buffer.size());
    }
    return read.value();
}

Result<std::vector<uint8_t>> readUnlogged(const std::string& path, size_t max_size) {
#if defined(_WIN32)
    WindowsFile file;
#else
    FileDescriptor file;
#endif
    const Result<uint64_t> size = openPrivateForRead(path, file);
    if (!size.ok()) return size.error();
    if (size.value() > max_size) return tooLarge(path, max_size);
    std::vector<uint8_t> data(static_cast<size_t>(size.value()));
    const Result<size_t> read = readUpTo(file, data, path);
    if (!read.ok()) {
        wipeBytes(data);
        return read.error();
    }
    // Soubor, ktery behem cteni narostl, se odmitne (velikost se cetla pred ctenim). Prectena
    // data muzou byt tajemstvi - na chybove ceste se nuluji.
    const Result<bool> more = hasMoreData(file, path);
    if (!more.ok() || more.value()) {
        wipeBytes(data);
        if (!more.ok()) return more.error();
        return ioError("file changed while reading: " + path);
    }
    data.resize(read.value());
    return data;
}

#if defined(_WIN32)
// Smazani jmena souboru. Na NTFS s POSIX semantikou: jmeno zmizi hned, i kdyz soubor jeste nekdo drzi
// otevreny se sdilenim pro mazani (zamek profilu) - slozka pak jde smazat. Souborovy system bez
// podpory (FAT, nektere synchronizovane slozky): klasicke smazani, jmeno zmizi az se zavrenim
// posledniho handle; selze pak az mazani slozky (definovana chyba, nic neceka). false = chyba v `code`.
bool deleteName(const std::wstring& wide, DWORD& code) {
    struct DispositionInfoEx {
        ULONG Flags;
    };
    constexpr ULONG kDispositionDelete = 0x1;            // FILE_DISPOSITION_FLAG_DELETE
    constexpr ULONG kDispositionPosixSemantics = 0x2;    // FILE_DISPOSITION_FLAG_POSIX_SEMANTICS
    const auto kDispositionInfoEx = static_cast<FILE_INFO_BY_HANDLE_CLASS>(21);   // FileDispositionInfoEx (Windows 10 1607+)
    const HANDLE handle = CreateFileW(wide.c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                      OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        code = GetLastError();
        return false;
    }
    DispositionInfoEx posix{kDispositionDelete | kDispositionPosixSemantics};
    bool deleted = SetFileInformationByHandle(handle, kDispositionInfoEx, &posix, sizeof(posix)) != 0;
    if (!deleted) {
        code = GetLastError();
        if (code == ERROR_INVALID_PARAMETER || code == ERROR_NOT_SUPPORTED || code == ERROR_INVALID_FUNCTION) {
            FILE_DISPOSITION_INFO legacy{};
            legacy.DeleteFile = TRUE;
            deleted = SetFileInformationByHandle(handle, FileDispositionInfo, &legacy, sizeof(legacy)) != 0;
            if (!deleted) code = GetLastError();
        }
    }
    CloseHandle(handle);
    return deleted;
}

// Velikost souboru bez otevreni handle (GetFileAttributesExW, zaznam souboru); nullopt = nejde zjistit.
std::optional<uint64_t> sizeByPath(const std::wstring& wide) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(wide.c_str(), GetFileExInfoStandard, &data)) return std::nullopt;
    return (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
}
#endif

Status shredUnlogged(const std::string& path) {
    const std::vector<uint8_t> zeros(kShredChunkSize, 0);
    std::string overwrite_error;
#if defined(_WIN32)
    const std::wstring wide = util::u8path(path).wstring();
    {
        WindowsFile file;
        file.handle = CreateFileW(wide.c_str(), GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_WRITE_THROUGH, nullptr);
        if (file.handle == INVALID_HANDLE_VALUE) {
            const DWORD code = GetLastError();
            const Error error = openError(code, path);
            if (error.code == ErrorCode::NotFound) return error;
            // Soubor existuje, ale nejde otevrit k zapisu: smaze se jen bezny soubor, odkaz ne.
            const DWORD attributes = GetFileAttributesW(wide.c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
                (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                return error;
            }
            // Prazdny soubor (napr. drzeny zamek) nema co prepsat: jen se smaze.
            const std::optional<uint64_t> size = sizeByPath(wide);
            if (!size.has_value() || *size != 0) overwrite_error = error.message;
        } else {
            const Status regular = checkRegularHandle(file.handle, path);
            if (!regular.ok()) return regular;   // odkaz ani slozka se nemazou
            LARGE_INTEGER size{};
            bool          ok = GetFileSizeEx(file.handle, &size) != 0;
            uint64_t      remaining = ok ? static_cast<uint64_t>(size.QuadPart) : 0;
            while (ok && remaining > 0) {
                const DWORD part = static_cast<DWORD>(std::min<uint64_t>(remaining, zeros.size()));
                DWORD       written = 0;
                ok = WriteFile(file.handle, zeros.data(), part, &written, nullptr) && written == part;
                remaining -= part;
            }
            ok = ok && FlushFileBuffers(file.handle);
            if (!ok) overwrite_error = "cannot overwrite " + path + ": " + systemError(GetLastError());
        }
    }
    DWORD delete_code = 0;
    if (!deleteName(wide, delete_code)) {
        const std::string delete_error = "cannot delete " + path + ": " + systemError(delete_code);
        return ioError(overwrite_error.empty() ? delete_error : overwrite_error + "; " + delete_error);
    }
#else
    struct stat opened {};
    bool        have_identity = false;
    {
        FileDescriptor file;
        file.fd = ::open(path.c_str(), O_WRONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        if (file.fd < 0) {
            const int   code = errno;
            const Error error = openError(code, path);
            if (error.code == ErrorCode::NotFound || code == ELOOP || code == EMLINK) return error;
            // Soubor existuje, ale nejde otevrit k zapisu: smaze se jen bezny soubor, odkaz ne.
            struct stat link_info {};
            if (::lstat(path.c_str(), &link_info) != 0 || !S_ISREG(link_info.st_mode)) return error;
            overwrite_error = error.message;
        } else {
            if (::fstat(file.fd, &opened) != 0) return ioError("cannot read the mode of " + path + ": " + std::strerror(errno));
            if (!S_ISREG(opened.st_mode)) return ioError("not a regular file: " + path);
            have_identity = true;
            bool  ok = true;
            off_t remaining = opened.st_size;
            while (ok && remaining > 0) {
                const size_t  part = static_cast<size_t>(std::min<off_t>(remaining, static_cast<off_t>(zeros.size())));
                const ssize_t written = ::write(file.fd, zeros.data(), part);
                if (written < 0 && errno == EINTR) continue;
                ok = written > 0;
                if (ok) remaining -= written;
            }
            ok = ok && ::fsync(file.fd) == 0;
            if (!ok) overwrite_error = "cannot overwrite " + path + ": " + std::strerror(errno);
        }
    }
    // Maze se jen tentyz soubor, ktery byl prepsan (cestu mezitim nikdo nezamenil).
    if (have_identity) {
        struct stat current {};
        if (::lstat(path.c_str(), &current) != 0 || current.st_dev != opened.st_dev || current.st_ino != opened.st_ino) {
            const std::string changed = "file was replaced before delete, not deleted: " + path;
            return ioError(overwrite_error.empty() ? changed : overwrite_error + "; " + changed);
        }
    }
    if (::unlink(path.c_str()) != 0) {
        const std::string delete_error = "cannot delete " + path + ": " + std::strerror(errno);
        return ioError(overwrite_error.empty() ? delete_error : overwrite_error + "; " + delete_error);
    }
#endif
    if (!overwrite_error.empty()) return ioError(overwrite_error + " (file deleted without overwrite)");
    return okStatus();
}

// Odmitnuty soubor (prava, odkaz, velikost) je nestandardni stav: zapise se do logu jako
// varovani, chybejici soubor jen jako ladici zprava (bezny pripad "klic jeste neni"). Log nese
// cestu a duvod, nikdy obsah souboru.
void logReadFailure(const Error& error) {
    if (error.code == ErrorCode::NotFound) {
        LOG_DEBUG("io.private_file", "private file not found: %s", error.message.c_str());
    } else {
        LOG_WARN("io.private_file", "private file rejected: %s", errorText(error).c_str());
    }
}

}  // namespace

Result<size_t> readPrivateFileInto(const std::string& path, std::span<uint8_t> buffer) {
    Result<size_t> read = readIntoUnlogged(path, buffer);
    if (!read.ok()) logReadFailure(read.error());
    return read;
}

Result<std::vector<uint8_t>> readPrivateFile(const std::string& path, size_t max_size) {
    Result<std::vector<uint8_t>> read = readUnlogged(path, max_size);
    if (!read.ok()) logReadFailure(read.error());
    return read;
}

Status shredFile(const std::string& path) {
    const Status status = shredUnlogged(path);
    if (status.ok()) {
        LOG_DEBUG("io.private_file", "file shredded: %s", path.c_str());
    } else if (status.code == ErrorCode::NotFound) {
        LOG_DEBUG("io.private_file", "file to shred not found: %s", path.c_str());
    } else {
        LOG_WARN("io.private_file", "shred failed: %s", errorText(status).c_str());
    }
    return status;
}

Result<std::unique_ptr<FileLock>> FileLock::acquire(const std::string& path) {
    std::unique_ptr<FileLock> lock(new FileLock());
    lock->path_ = path;
#if defined(_WIN32)
    // Vyhradni otevreni: sdileni jen pro mazani. Druhe otevreni (cteni / zapis) skonci chybou sdileni,
    // dokud handle zije; soubor zamku ale jde smazat (shredFile s POSIX semantikou), takze slozku
    // profilu jde smazat i se drzenym zamkem - stejne jako na POSIX (wipe, kanon S06 bod 7K).
    const HANDLE handle = CreateFileW(util::u8path(path).wstring().c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_DELETE,
                                      nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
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

// ACL jen pro uzivatele procesu, bez dedeni: pro soubory pri zprisnovani existujici slozky (stejna
// prava jako writePrivateFile).
Status buildUserOnlyFileAcl(PSID user, std::vector<uint8_t>& acl_storage, PACL& acl) {
    const DWORD acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(user);
    acl_storage.assign(acl_size, 0);
    acl = reinterpret_cast<PACL>(acl_storage.data());
    if (!InitializeAcl(acl, acl_size, ACL_REVISION) || !AddAccessAllowedAce(acl, ACL_REVISION, FILE_ALL_ACCESS, user)) {
        return ioError("cannot build the access list: " + systemError(GetLastError()));
    }
    return okStatus();
}

// Zavre handle se zanikem objektu (i pri vyjimce).
struct ScopedHandle {
    HANDLE handle = INVALID_HANDLE_VALUE;
    ~ScopedHandle() {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    }
};

// Nastavi chraneny DACL primo na objekt (SetKernelObjectSecurity): BEZ automatickeho sireni
// dedicnych zaznamu do potomku podle jmen (to dela SetSecurityInfo). Potomky resi pruchod
// tightenChildren pres popisovace. 0 = uspech, jinak kod chyby Windows.
DWORD setProtectedDacl(HANDLE handle, PACL acl) {
    SECURITY_DESCRIPTOR descriptor;
    if (!InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) ||
        !SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED) ||
        !SetKernelObjectSecurity(handle, DACL_SECURITY_INFORMATION, &descriptor)) {
        const DWORD code = GetLastError();
        return code == ERROR_SUCCESS ? ERROR_INVALID_FUNCTION : code;
    }
    return ERROR_SUCCESS;
}

// Cesta potomka pro hlasku; jmeno z disku muze byt neplatne UTF-16 (osamely surrogate) - pak
// nahradni text misto vyjimky.
std::string childPathOf(const std::string& path, const std::wstring& name) noexcept {
    try {
        return path + "\\" + util::u8str(std::filesystem::path(name));
    } catch (...) {
        try {
            return path + "\\<name not representable in UTF-8>";
        } catch (...) {
            return std::string();
        }
    }
}

// Je objekt s id `id` stale ve slozce `dir`? Novy vypis pres vlastni handle te same slozky (at se
// nerozbije rozpracovany vypis volajiciho). Slozka se otevre podle sveho id (FileIdInfo +
// OpenFileById), ne podle jmena: ReOpenFile na handle slozky selhava s ERROR_ACCESS_DENIED.
// 0 = vypis probehl (vysledek v `listed`), jinak kod chyby.
DWORD entryStillListed(HANDLE dir, const FILE_ID_128& id, bool& listed) {
    listed = false;
    FILE_ID_INFO own{};
    if (!GetFileInformationByHandleEx(dir, FileIdInfo, &own, sizeof(own))) return GetLastError();
    FILE_ID_DESCRIPTOR descriptor{};
    descriptor.dwSize = sizeof(descriptor);
    // Id ze sve vlastni FileIdInfo se otevira jako ExtendedFileIdType (overeno na NTFS); u potomku z
    // vypisu se uzke id otevira jako FileIdType (viz tightenChildren) - jiny zdroj id.
    descriptor.Type = ExtendedFileIdType;
    descriptor.ExtendedFileId = own.FileId;
    ScopedHandle fresh;
    fresh.handle = OpenFileById(dir, &descriptor, FILE_LIST_DIRECTORY | SYNCHRONIZE,
                                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT);
    if (fresh.handle == INVALID_HANDLE_VALUE) return GetLastError();
    std::vector<uint8_t> buffer(64 * 1024);
    bool                 first = true;
    for (;;) {
        const FILE_INFO_BY_HANDLE_CLASS kind = first ? FileIdExtdDirectoryRestartInfo : FileIdExtdDirectoryInfo;
        first = false;
        if (!GetFileInformationByHandleEx(fresh.handle, kind, buffer.data(), static_cast<DWORD>(buffer.size()))) {
            const DWORD code = GetLastError();
            return code == ERROR_NO_MORE_FILES ? ERROR_SUCCESS : code;
        }
        size_t offset = 0;
        for (;;) {
            const auto* entry = reinterpret_cast<const FILE_ID_EXTD_DIR_INFO*>(buffer.data() + offset);
            if (std::memcmp(entry->FileId.Identifier, id.Identifier, sizeof(id.Identifier)) == 0) {
                listed = true;
                return ERROR_SUCCESS;
            }
            if (entry->NextEntryOffset == 0) break;
            offset += entry->NextEntryOffset;
        }
    }
}

// Zprisni vse pod slozkou `dir` (otevreny handle s FILE_LIST_DIRECTORY): obsah se vypise pres tento
// handle a kazdy potomek se otevre podle sveho id (OpenFileById; id plati pro cely svazek, takze
// objekt presunuty mezi vypisem a otevrenim se otevre tam, kde je - kontroly nize jsou proto pres
// otevreny handle) bez nasledovani reparse pointu. Kazdy dostane chraneny ACL jen pro uzivatele
// (slozky dedici dir_acl, soubory file_acl) - jako by ho zalozil writePrivateFile. ACL se nastavuje
// bez sireni podle jmen (setProtectedDacl).
// FAIL-CLOSED: odkaz nebo jiny reparse point, soubor s vice jmeny (hardlink) nebo cizi vlastnik = Io
// (volajici slozku samotnou zprisni az po uspechu - opakovani potomky projde znovu). Potomek, ktery
// mezi vypisem a otevrenim zmizel (novy vypis ho uz nema - entryStillListed), se preskoci. Soubor zalozeny
// behem pruchodu, kdy slozka jeste ma stary ACL, zdedi stara prava a pozdejsi volani ho neprojdou.
Status tightenChildren(HANDLE dir, const std::string& path, PSID user, PACL dir_acl, PACL file_acl, int depth) {
    if (depth > 64) return ioError("directory tree is too deep: " + path);
    std::vector<uint8_t> buffer(64 * 1024);
    bool                 first = true;
    for (;;) {
        // Rozsirene (128bitove) id: plati i na ReFS, kde 64bitove id nemusi jit otevrit.
        const FILE_INFO_BY_HANDLE_CLASS kind = first ? FileIdExtdDirectoryRestartInfo : FileIdExtdDirectoryInfo;
        first = false;
        if (!GetFileInformationByHandleEx(dir, kind, buffer.data(), static_cast<DWORD>(buffer.size()))) {
            const DWORD code = GetLastError();
            if (code == ERROR_NO_MORE_FILES) return okStatus();
            return ioError("cannot list " + path + ": " + systemError(code));
        }
        size_t offset = 0;
        for (;;) {
            const auto* entry = reinterpret_cast<const FILE_ID_EXTD_DIR_INFO*>(buffer.data() + offset);
            const std::wstring name(entry->FileName, entry->FileNameLength / sizeof(wchar_t));
            if (name != L"." && name != L"..") {
                const std::string child_path = childPathOf(path, name);
                const bool        listed_dir = (entry->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                // Id, ktere se vejde do 64 bitu (NTFS), se otevira jako FileIdType: ExtendedFileIdType by
                // NTFS mohl cist jako object id. Sirsi id (ReFS) jako ExtendedFileIdType.
                uint64_t low = 0;
                bool     narrow = true;
                for (size_t index = 0; index < sizeof(entry->FileId.Identifier); ++index) {
                    if (index < 8) {
                        low |= static_cast<uint64_t>(entry->FileId.Identifier[index]) << (8 * index);
                    } else if (entry->FileId.Identifier[index] != 0) {
                        narrow = false;
                    }
                }
                FILE_ID_DESCRIPTOR id{};
                id.dwSize = sizeof(id);
                if (narrow) {
                    id.Type = FileIdType;
                    id.FileId.QuadPart = static_cast<LONGLONG>(low);
                } else {
                    id.Type = ExtendedFileIdType;
                    id.ExtendedFileId = entry->FileId;
                }
                const DWORD  access = READ_CONTROL | WRITE_DAC | FILE_READ_ATTRIBUTES | (listed_dir ? FILE_LIST_DIRECTORY : 0);
                ScopedHandle opened;
                opened.handle = OpenFileById(dir, &id, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT);
                if (opened.handle == INVALID_HANDLE_VALUE) {
                    const DWORD code = GetLastError();
                    // Zmizel mezi vypisem a otevrenim (napr. .tmp soubezneho zapisu): neni co zprisnit.
                    // NTFS pak vraci "nenalezeno" nebo "neplatny parametr" (smazany zaznam MFT). Preskoci
                    // se jen, kdyz ho ani novy vypis slozky uz nema - jinak (i "tento druh id nejde") = Io,
                    // at se potomci tise nepreskoci.
                    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_INVALID_PARAMETER) {
                        bool        listed = true;
                        const DWORD relist = entryStillListed(dir, entry->FileId, listed);
                        if (relist != ERROR_SUCCESS) return ioError("cannot list " + path + ": " + systemError(relist));
                        if (!listed) {
                            if (entry->NextEntryOffset == 0) break;
                            offset += entry->NextEntryOffset;
                            continue;
                        }
                    }
                    return ioError("cannot open " + child_path + ": " + systemError(code));
                }
                const HANDLE child = opened.handle;
                Status                     result = okStatus();
                BY_HANDLE_FILE_INFORMATION info{};
                PSID                       owner = nullptr;
                PSECURITY_DESCRIPTOR       owner_descriptor = nullptr;
                const bool                 have_info = GetFileInformationByHandle(child, &info) != 0;
                const bool                 child_dir = have_info && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                if (!have_info) {
                    result = ioError("cannot read the type of " + child_path + ": " + systemError(GetLastError()));
                } else if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 || child_dir != listed_dir) {
                    result = ioError("private directory contains a link or reparse point: " + child_path);
                } else if (!child_dir && info.nNumberOfLinks > 1) {
                    result = ioError("private directory contains a file with several names: " + child_path);
                } else if (const DWORD read = GetSecurityInfo(child, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr,
                                                              nullptr, nullptr, &owner_descriptor);
                           read != ERROR_SUCCESS) {
                    result = ioError("cannot read the owner of " + child_path + ": " + systemError(read));
                } else if (!ownerIsUser(owner, user)) {
                    result = ioError("private directory contains an object of another user: " + child_path);
                } else {
                    if (child_dir) result = tightenChildren(child, child_path, user, dir_acl, file_acl, depth + 1);
                    if (result.ok()) {
                        const DWORD set = setProtectedDacl(child, child_dir ? dir_acl : file_acl);
                        if (set != ERROR_SUCCESS) result = ioError("cannot set the access list of " + child_path + ": " + systemError(set));
                    }
                }
                if (owner_descriptor != nullptr) LocalFree(owner_descriptor);
                if (!result.ok()) return result;
            }
            if (entry->NextEntryOffset == 0) break;
            offset += entry->NextEntryOffset;
        }
    }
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
    const HANDLE handle = CreateFileW(wide.c_str(), READ_CONTROL | WRITE_DAC | FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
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
        // skupinou Administrators jako vlastnikem - i ta se prijme (ownerIsUser).
        const PSID           user = reinterpret_cast<TOKEN_USER*>(sid_storage.data())->User.Sid;
        const Result<bool>   already = ownerIsUser(owner, user) ? handleHasUserOnlyAcl(handle, path, user, true) : Result<bool>(false);
        std::vector<uint8_t> file_acl_storage;
        PACL                 file_acl = nullptr;
        if (!ownerIsUser(owner, user)) {
            result = ioError("directory belongs to another user: " + path);
        } else if (!already.ok()) {
            result = already.error();
        } else if (already.value()) {
            // Uz soukroma: ACL se neprepisuje (idempotentni, zadny zapis pri kazdem otevreni). Potomky
            // s vlastnim ACL v ni muze zalozit jen tentyz uzivatel (nebo spravce) - neprochazi se.
        } else if (Status built_file = buildUserOnlyFileAcl(user, file_acl_storage, file_acl); !built_file.ok()) {
            result = built_file;
        } else if (Status children = tightenChildren(handle, path, user, acl, file_acl, 0); !children.ok()) {
            result = children;   // slozka sama zustava nezprisnena: dalsi volani projde potomky znovu
        } else if (const DWORD set = setProtectedDacl(handle, acl); set != ERROR_SUCCESS) {
            result = ioError("cannot set the access list of " + path + ": " + systemError(set));
        }
    }
    if (owner_descriptor != nullptr) LocalFree(owner_descriptor);
    // Vysledek zavreni se nehlasi: handle jen cetl a menil ACL, zmena uz je zapsana (setProtectedDacl).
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
    // Vysledek zavreni se nehlasi: popisovac je jen pro cteni a fchmod uz probehl, nic se neztrati.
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
    if (st.type() == std::filesystem::file_type::not_found) return makeError(ErrorCode::NotFound, "no such directory: " + path);
    if (ec) return ioError("cannot read the type of " + path + ": " + ec.message());
    if (st.type() == std::filesystem::file_type::regular) return makeError(ErrorCode::NotFound, "no such directory: " + path);
    if (st.type() != std::filesystem::file_type::directory) return false;   // odkaz nebo jiny typ
    // Junction a jine body reparse: rozhoduje atribut, ne typ z STL (ten junction muze hlasit jako slozku).
    const DWORD attributes = GetFileAttributesW(fs_path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) return ioError("cannot read the attributes of " + path + ": " + systemError(GetLastError()));
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return false;
    // ACL se cte z popisovace otevreneho bez nasledovani reparse pointu.
    const HANDLE handle = CreateFileW(fs_path.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return ioError("cannot open the directory " + path + ": " + systemError(GetLastError()));
    std::vector<uint8_t> sid_storage;
    const PSID           user = currentUserSid(sid_storage);
    const Result<bool>   result = user == nullptr
                                      ? Result<bool>(ioError("cannot read the user of the process: " + systemError(GetLastError())))
                                      : handleHasUserOnlyAcl(handle, path, user, true);
    CloseHandle(handle);
    return result;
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
