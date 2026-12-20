// @component crypto
// @purpose   Implementace atomickych privatnich obalek (0600 / Windows DACL) a primitiv OS ulozist (Keychain, Linux keyring).
// @depends   -
// @thread    any
#include "platform_store_internal.h"

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <system_error>
#include <utility>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>

#  include <aclapi.h>
#else
#  include <cerrno>
#  include <fcntl.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

#if defined(__APPLE__)
#  include <CoreFoundation/CoreFoundation.h>
#  include <Security/Security.h>
#endif

#if defined(__linux__)
#  include <sys/syscall.h>
#  if __has_include(<linux/keyctl.h>)
#    include <linux/keyctl.h>
#  endif
#  ifndef KEY_SPEC_USER_KEYRING
#    define KEY_SPEC_USER_KEYRING (-4)
#  endif
#  ifndef KEYCTL_REVOKE
#    define KEYCTL_REVOKE 3
#  endif
#  ifndef KEYCTL_UNLINK
#    define KEYCTL_UNLINK 9
#  endif
#  ifndef KEYCTL_SEARCH
#    define KEYCTL_SEARCH 10
#  endif
#  ifndef KEYCTL_READ
#    define KEYCTL_READ 11
#  endif
#endif

namespace ithaca::crypto::detail {

namespace {

#if defined(_WIN32)

std::string winErrorText(DWORD code) { return "Windows error " + std::to_string(code); }

PSID currentUserSid(std::vector<uint8_t>& storage) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return nullptr;
    DWORD size = 0;
    (void)GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    storage.assign(size, 0);
    const BOOL ok = size != 0 && GetTokenInformation(token, TokenUser, storage.data(), size, &size);
    CloseHandle(token);
    if (!ok) return nullptr;
    return reinterpret_cast<TOKEN_USER*>(storage.data())->User.Sid;
}

#endif

#if defined(__APPLE__)

template <typename Ref>
class CfOwned {
public:
    explicit CfOwned(Ref ref = nullptr) noexcept : ref_(ref) {}
    ~CfOwned() {
        if (ref_ != nullptr) CFRelease(ref_);
    }
    CfOwned(CfOwned&& other) noexcept : ref_(std::exchange(other.ref_, nullptr)) {}
    CfOwned& operator=(CfOwned&& other) noexcept {
        if (this != &other) {
            if (ref_ != nullptr) CFRelease(ref_);
            ref_ = std::exchange(other.ref_, nullptr);
        }
        return *this;
    }
    CfOwned(const CfOwned&) = delete;
    CfOwned& operator=(const CfOwned&) = delete;

    Ref  get() const noexcept { return ref_; }
    Ref* out() noexcept { return &ref_; }
    explicit operator bool() const noexcept { return ref_ != nullptr; }

private:
    Ref ref_ = nullptr;
};

CfOwned<CFStringRef> makeCfString(std::string_view text) {
    return CfOwned<CFStringRef>(
        CFStringCreateWithBytes(kCFAllocatorDefault,
                                reinterpret_cast<const UInt8*>(text.data()),
                                static_cast<CFIndex>(text.size()),
                                kCFStringEncodingUTF8,
                                false));
}

CfOwned<CFMutableDictionaryRef> makeGenericPasswordBaseQuery(CFStringRef service, CFStringRef account) {
    CfOwned<CFMutableDictionaryRef> dict(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    if (!dict) return dict;
    CFDictionarySetValue(dict.get(), kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(dict.get(), kSecAttrService, service);
    CFDictionarySetValue(dict.get(), kSecAttrAccount, account);
    return dict;
}

std::mutex& macosKeychainMutex() {
    static std::mutex mutex;
    return mutex;
}

#endif

}  // namespace

std::filesystem::path fsPathFromUtf8(std::string_view utf8) {
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string utf8FromFsPath(const std::filesystem::path& path) {
    const std::u8string u8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::string toHexLower(ByteView bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const uint8_t b : bytes) {
        out.push_back(kDigits[b >> 4]);
        out.push_back(kDigits[b & 0x0Fu]);
    }
    return out;
}

Result<std::string> computeSlotIdHex(std::string_view domain,
                                     std::string_view service,
                                     std::string_view account) {
    std::vector<uint8_t> material;
    material.reserve(domain.size() + service.size() + account.size() + 2);
    material.insert(material.end(), domain.begin(), domain.end());
    material.push_back(0);
    material.insert(material.end(), service.begin(), service.end());
    material.push_back(0);
    material.insert(material.end(), account.begin(), account.end());
    Result<Sha256Digest> digest = sha256(material);
    if (!digest.ok()) return digest.error();
    return toHexLower(digest.value());
}

Status writePrivateEnvelopeAtomic(const std::filesystem::path& target, ByteView data) {
    const std::filesystem::path parent = target.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            return makeError(ErrorCode::Io,
                             "cannot create metadata directory " + utf8FromFsPath(parent) + ": " + ec.message());
        }
    }

    std::array<uint8_t, 6> suffix_bytes{};
    if (const Status st = randomBytes(suffix_bytes); !st.ok()) return st;
    const std::filesystem::path temp =
        fsPathFromUtf8(utf8FromFsPath(target) + ".tmp." + toHexLower(suffix_bytes));

#if defined(_WIN32)
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) {
        return makeError(ErrorCode::Io, "cannot read current process user SID: " + winErrorText(GetLastError()));
    }
    const DWORD acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + GetLengthSid(user);
    std::vector<uint8_t> acl_storage(acl_size, 0);
    const PACL acl = reinterpret_cast<PACL>(acl_storage.data());
    SECURITY_DESCRIPTOR descriptor{};
    if (!InitializeAcl(acl, acl_size, ACL_REVISION) ||
        !AddAccessAllowedAce(acl, ACL_REVISION, GENERIC_ALL, user) ||
        !InitializeSecurityDescriptor(&descriptor, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorDacl(&descriptor, TRUE, acl, FALSE) ||
        !SetSecurityDescriptorControl(&descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
        return makeError(ErrorCode::Io, "cannot construct user-only DACL: " + winErrorText(GetLastError()));
    }
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), &descriptor, FALSE};
    const std::wstring wide_temp = temp.wstring();
    (void)DeleteFileW(wide_temp.c_str());
    const HANDLE handle = CreateFileW(wide_temp.c_str(), GENERIC_WRITE, 0, &attributes, CREATE_NEW,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return makeError(ErrorCode::Io,
                         "cannot create " + utf8FromFsPath(temp) + ": " + winErrorText(GetLastError()));
    }
    bool   ok = true;
    size_t offset = 0;
    while (ok && offset < data.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - offset, 1u << 20));
        DWORD written = 0;
        ok = WriteFile(handle, data.data() + offset, chunk, &written, nullptr) != 0 && written == chunk;
        offset += chunk;
    }
    ok = ok && FlushFileBuffers(handle) != 0;
    const DWORD write_err = GetLastError();
    CloseHandle(handle);
    if (!ok) {
        (void)DeleteFileW(wide_temp.c_str());
        return makeError(ErrorCode::Io,
                         "cannot write " + utf8FromFsPath(temp) + ": " + winErrorText(write_err));
    }
    const std::wstring wide_target = target.wstring();
    if (!MoveFileExW(wide_temp.c_str(), wide_target.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const DWORD move_err = GetLastError();
        (void)DeleteFileW(wide_temp.c_str());
        return makeError(ErrorCode::Io,
                         "cannot replace " + utf8FromFsPath(target) + ": " + winErrorText(move_err));
    }
    return okStatus();
#else
    const std::string temp_native = temp.string();
    const std::string target_native = target.string();
    (void)::unlink(temp_native.c_str());
    const int fd = ::open(temp_native.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) {
        return makeError(ErrorCode::Io,
                         "cannot create " + utf8FromFsPath(temp) + ": " + std::strerror(errno));
    }
    bool   ok = ::fchmod(fd, 0600) == 0;
    size_t offset = 0;
    while (ok && offset < data.size()) {
        const ssize_t written = ::write(fd, data.data() + offset, data.size() - offset);
        if (written < 0 && errno == EINTR) continue;
        ok = written > 0;
        if (ok) offset += static_cast<size_t>(written);
    }
    ok = ok && ::fsync(fd) == 0;
    const int write_err = errno;
    (void)::close(fd);
    if (!ok) {
        (void)::unlink(temp_native.c_str());
        return makeError(ErrorCode::Io,
                         "cannot write " + utf8FromFsPath(temp) + ": " + std::strerror(write_err));
    }
    if (::rename(temp_native.c_str(), target_native.c_str()) != 0) {
        const int rename_err = errno;
        (void)::unlink(temp_native.c_str());
        return makeError(ErrorCode::Io,
                         "cannot replace " + utf8FromFsPath(target) + ": " + std::strerror(rename_err));
    }
    return okStatus();
#endif
}

Result<std::vector<uint8_t>> readPrivateEnvelopeChecked(const std::filesystem::path& target,
                                                        size_t                       max_bytes) {
#if defined(_WIN32)
    std::error_code ec;
    if (!std::filesystem::exists(target, ec)) {
        return makeError(ErrorCode::NotFound, "envelope file not found: " + utf8FromFsPath(target));
    }
    if (std::filesystem::is_symlink(target, ec) || !std::filesystem::is_regular_file(target, ec)) {
        return makeError(ErrorCode::VerificationFailed,
                         "envelope file is not a regular file: " + utf8FromFsPath(target));
    }
    std::vector<uint8_t> sid_storage;
    const PSID user = currentUserSid(sid_storage);
    if (user == nullptr) {
        return makeError(ErrorCode::Io, "cannot read current process user SID: " + winErrorText(GetLastError()));
    }
    PACL                 acl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const std::wstring   wide = target.wstring();
    const DWORD acl_st = GetNamedSecurityInfoW(wide.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION,
                                               nullptr, nullptr, &acl, nullptr, &descriptor);
    if (acl_st != ERROR_SUCCESS) {
        return makeError(ErrorCode::Io,
                         "cannot read DACL of " + utf8FromFsPath(target) + ": " + winErrorText(acl_st));
    }
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD                       revision = 0;
    bool is_private = acl != nullptr && GetSecurityDescriptorControl(descriptor, &control, &revision) != 0 &&
                      (control & SE_DACL_PROTECTED) != 0;
    for (DWORD i = 0; is_private && i < acl->AceCount; ++i) {
        void* ace = nullptr;
        if (!GetAce(acl, i, &ace)) {
            is_private = false;
            break;
        }
        const auto* header = static_cast<const ACE_HEADER*>(ace);
        if (header->AceType == ACCESS_DENIED_ACE_TYPE) continue;
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
            is_private = false;
            break;
        }
        const auto* allowed = static_cast<const ACCESS_ALLOWED_ACE*>(ace);
        is_private = EqualSid(const_cast<PSID>(static_cast<const void*>(&allowed->SidStart)), user) != 0;
    }
    LocalFree(descriptor);
    if (!is_private) {
        return makeError(ErrorCode::VerificationFailed,
                         "envelope file permissions are not private: " + utf8FromFsPath(target));
    }

    const HANDLE handle = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return makeError(ErrorCode::Io,
                         "cannot open " + utf8FromFsPath(target) + ": " + winErrorText(GetLastError()));
    }
    LARGE_INTEGER file_size{};
    if (!GetFileSizeEx(handle, &file_size) || file_size.QuadPart < 0) {
        const DWORD sz_err = GetLastError();
        CloseHandle(handle);
        return makeError(ErrorCode::Io,
                         "cannot stat " + utf8FromFsPath(target) + ": " + winErrorText(sz_err));
    }
    if (static_cast<uint64_t>(file_size.QuadPart) > max_bytes) {
        CloseHandle(handle);
        return makeError(ErrorCode::Format, "envelope file exceeds maximum allowed size");
    }
    std::vector<uint8_t> out(static_cast<size_t>(file_size.QuadPart));
    size_t offset = 0;
    while (offset < out.size()) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(out.size() - offset, 1u << 20));
        DWORD got = 0;
        if (!ReadFile(handle, out.data() + offset, chunk, &got, nullptr) || got == 0) {
            const DWORD rd_err = GetLastError();
            CloseHandle(handle);
            return makeError(ErrorCode::Io,
                             "cannot read " + utf8FromFsPath(target) + ": " + winErrorText(rd_err));
        }
        offset += got;
    }
    CloseHandle(handle);
    return out;
#else
    const std::string native = target.string();
    struct stat linfo {};
    if (::lstat(native.c_str(), &linfo) != 0) {
        if (errno == ENOENT) {
            return makeError(ErrorCode::NotFound, "envelope file not found: " + utf8FromFsPath(target));
        }
        return makeError(ErrorCode::Io,
                         "cannot stat " + utf8FromFsPath(target) + ": " + std::strerror(errno));
    }
    if (!S_ISREG(linfo.st_mode)) {
        return makeError(ErrorCode::VerificationFailed,
                         "envelope path is not a regular file: " + utf8FromFsPath(target));
    }
    if ((linfo.st_mode & 0077) != 0) {
        return makeError(ErrorCode::VerificationFailed,
                         "envelope file permissions are not private (expected 0600): " + utf8FromFsPath(target));
    }

    int open_flags = O_RDONLY | O_CLOEXEC;
#  ifdef O_NOFOLLOW
    open_flags |= O_NOFOLLOW;
#  endif
    const int fd = ::open(native.c_str(), open_flags);
    if (fd < 0) {
        if (errno == ELOOP) {
            return makeError(ErrorCode::VerificationFailed,
                             "envelope path is a symlink: " + utf8FromFsPath(target));
        }
        return makeError(ErrorCode::Io,
                         "cannot open " + utf8FromFsPath(target) + ": " + std::strerror(errno));
    }
    struct stat finfo {};
    if (::fstat(fd, &finfo) != 0 || !S_ISREG(finfo.st_mode) || (finfo.st_mode & 0077) != 0) {
        (void)::close(fd);
        return makeError(ErrorCode::VerificationFailed,
                         "envelope file failed post-open permission check: " + utf8FromFsPath(target));
    }
    if (finfo.st_size < 0 || static_cast<uint64_t>(finfo.st_size) > max_bytes) {
        (void)::close(fd);
        return makeError(ErrorCode::Format, "envelope file exceeds maximum allowed size");
    }

    std::vector<uint8_t> out(static_cast<size_t>(finfo.st_size));
    size_t offset = 0;
    while (offset < out.size()) {
        const ssize_t got = ::read(fd, out.data() + offset, out.size() - offset);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) {
            const int rd_err = errno;
            (void)::close(fd);
            return makeError(ErrorCode::Io,
                             "cannot read " + utf8FromFsPath(target) + ": " + std::strerror(rd_err));
        }
        offset += static_cast<size_t>(got);
    }
    (void)::close(fd);
    return out;
#endif
}

Status scrubAndRemoveFile(const std::filesystem::path& target) {
    std::error_code ec;
    if (!std::filesystem::exists(target, ec) && !std::filesystem::is_symlink(target, ec)) {
        return okStatus();
    }

#if defined(_WIN32)
    if (std::filesystem::is_regular_file(target, ec)) {
        const std::wstring wide = target.wstring();
        const HANDLE handle = CreateFileW(wide.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER sz{};
            if (GetFileSizeEx(handle, &sz) && sz.QuadPart > 0 && sz.QuadPart <= 65536) {
                std::vector<uint8_t> zeros(static_cast<size_t>(sz.QuadPart), 0);
                DWORD written = 0;
                (void)WriteFile(handle, zeros.data(), static_cast<DWORD>(zeros.size()), &written, nullptr);
                (void)FlushFileBuffers(handle);
            }
            CloseHandle(handle);
        }
    }
#else
    if (std::filesystem::is_regular_file(target, ec) && !std::filesystem::is_symlink(target, ec)) {
        int open_flags = O_WRONLY | O_CLOEXEC;
#  ifdef O_NOFOLLOW
        open_flags |= O_NOFOLLOW;
#  endif
        const int fd = ::open(target.string().c_str(), open_flags);
        if (fd >= 0) {
            struct stat st {};
            if (::fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= 65536) {
                std::vector<uint8_t> zeros(static_cast<size_t>(st.st_size), 0);
                (void)::write(fd, zeros.data(), zeros.size());
                (void)::fsync(fd);
            }
            (void)::close(fd);
        }
    }
#endif

    std::filesystem::remove(target, ec);
    if (ec && std::filesystem::exists(target, ec)) {
        return makeError(ErrorCode::Io,
                         "cannot delete envelope file " + utf8FromFsPath(target) + ": " + ec.message());
    }
    return okStatus();
}

#if defined(__APPLE__)

Status macosKeychainStoreGenericPassword(std::string_view service,
                                         std::string_view account,
                                         ByteView         secret) {
    const CfOwned<CFStringRef> cf_service = makeCfString(service);
    const CfOwned<CFStringRef> cf_account = makeCfString(account);
    const CfOwned<CFDataRef>   cf_data(
        CFDataCreate(kCFAllocatorDefault, secret.data(), static_cast<CFIndex>(secret.size())));
    if (!cf_service || !cf_account || !cf_data) {
        return makeError(ErrorCode::Internal, "macos_keychain: out of memory constructing CF types");
    }

    const std::lock_guard<std::mutex> lock(macosKeychainMutex());

    CfOwned<CFMutableDictionaryRef> add_attrs =
        makeGenericPasswordBaseQuery(cf_service.get(), cf_account.get());
    if (!add_attrs) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");
    CFDictionarySetValue(add_attrs.get(), kSecAttrAccessible, kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly);
    CFDictionarySetValue(add_attrs.get(), kSecValueData, cf_data.get());

    OSStatus status = SecItemAdd(add_attrs.get(), nullptr);
    if (status == errSecDuplicateItem) {
        const CfOwned<CFMutableDictionaryRef> query =
            makeGenericPasswordBaseQuery(cf_service.get(), cf_account.get());
        CfOwned<CFMutableDictionaryRef> update(
            CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                      &kCFTypeDictionaryKeyCallBacks,
                                      &kCFTypeDictionaryValueCallBacks));
        if (!query || !update) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");
        CFDictionarySetValue(update.get(), kSecValueData, cf_data.get());
        status = SecItemUpdate(query.get(), update.get());
    }
    if (status != errSecSuccess) {
        return makeError(ErrorCode::Device,
                         "macos_keychain: SecItemAdd/Update failed (OSStatus " +
                             std::to_string(static_cast<long>(status)) + ")");
    }
    return okStatus();
}

Result<SecretBytes> macosKeychainLoadGenericPassword(std::string_view service,
                                                     std::string_view account) {
    const CfOwned<CFStringRef> cf_service = makeCfString(service);
    const CfOwned<CFStringRef> cf_account = makeCfString(account);
    if (!cf_service || !cf_account) {
        return makeError(ErrorCode::Internal, "macos_keychain: out of memory constructing CF query");
    }

    const std::lock_guard<std::mutex> lock(macosKeychainMutex());

    CfOwned<CFMutableDictionaryRef> query =
        makeGenericPasswordBaseQuery(cf_service.get(), cf_account.get());
    if (!query) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");
    CFDictionarySetValue(query.get(), kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query.get(), kSecMatchLimit, kSecMatchLimitOne);

    CFTypeRef result_ref = nullptr;
    const OSStatus status = SecItemCopyMatching(query.get(), &result_ref);
    const CfOwned<CFTypeRef> owned_result(result_ref);
    if (status == errSecItemNotFound) {
        return makeError(ErrorCode::NotFound, "macos_keychain: secret not found");
    }
    if (status != errSecSuccess) {
        return makeError(ErrorCode::Device,
                         "macos_keychain: SecItemCopyMatching failed (OSStatus " +
                             std::to_string(static_cast<long>(status)) + ")");
    }
    if (!owned_result || CFGetTypeID(owned_result.get()) != CFDataGetTypeID()) {
        return makeError(ErrorCode::Format, "macos_keychain: returned item is not CFData");
    }
    const auto data_ref = static_cast<CFDataRef>(owned_result.get());
    const CFIndex length = CFDataGetLength(data_ref);
    if (length <= 0 || length > 65536) {
        return makeError(ErrorCode::Format, "macos_keychain: invalid secret data length");
    }
    return SecretBytes(ByteView(CFDataGetBytePtr(data_ref), static_cast<size_t>(length)));
}

Status macosKeychainDeleteGenericPassword(std::string_view service,
                                          std::string_view account) {
    const CfOwned<CFStringRef> cf_service = makeCfString(service);
    const CfOwned<CFStringRef> cf_account = makeCfString(account);
    if (!cf_service || !cf_account) {
        return makeError(ErrorCode::Internal, "macos_keychain: out of memory constructing CF query");
    }

    const std::lock_guard<std::mutex> lock(macosKeychainMutex());

    const CfOwned<CFMutableDictionaryRef> query =
        makeGenericPasswordBaseQuery(cf_service.get(), cf_account.get());
    if (!query) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");

    for (int attempt = 0; attempt < 8; ++attempt) {
        const OSStatus status = SecItemDelete(query.get());
        if (status == errSecItemNotFound) return okStatus();
        if (status != errSecSuccess) {
            return makeError(ErrorCode::Device,
                             "macos_keychain: SecItemDelete failed (OSStatus " +
                                 std::to_string(static_cast<long>(status)) + ")");
        }
    }
    return okStatus();
}

#endif

#if defined(__linux__)

Status linuxKeyringStoreUserKey(std::string_view description, ByteView secret) {
    const std::string desc(description);
    const long serial = ::syscall(SYS_add_key, "user", desc.c_str(), secret.data(), secret.size(),
                                  KEY_SPEC_USER_KEYRING);
    if (serial < 0) {
        const int err = errno;
        if (err == ENOSYS || err == EPERM || err == EACCES) {
            return makeError(ErrorCode::Unsupported,
                             "linux_keyring: kernel user keyring syscall blocked (" +
                                 std::string(std::strerror(err)) + ")");
        }
        return makeError(ErrorCode::Device,
                         "linux_keyring: SYS_add_key failed (" + std::string(std::strerror(err)) + ")");
    }
    return okStatus();
}

Result<SecretBytes> linuxKeyringLoadUserKey(std::string_view description) {
    const std::string desc(description);
    const long serial = ::syscall(SYS_keyctl, KEYCTL_SEARCH, KEY_SPEC_USER_KEYRING, "user",
                                  desc.c_str(), 0);
    if (serial < 0) {
        const int err = errno;
        if (err == ENOKEY) {
            return makeError(ErrorCode::NotFound, "linux_keyring: key not found in user keyring");
        }
        if (err == ENOSYS || err == EPERM || err == EACCES) {
            return makeError(ErrorCode::Unsupported,
                             "linux_keyring: kernel user keyring syscall blocked (" +
                                 std::string(std::strerror(err)) + ")");
        }
        return makeError(ErrorCode::Device,
                         "linux_keyring: KEYCTL_SEARCH failed (" + std::string(std::strerror(err)) + ")");
    }
    const long needed = ::syscall(SYS_keyctl, KEYCTL_READ, static_cast<int>(serial), nullptr, 0);
    if (needed <= 0 || needed > 65536) {
        return makeError(ErrorCode::Format, "linux_keyring: invalid key payload size");
    }
    SecretBytes out(static_cast<size_t>(needed));
    const long got = ::syscall(SYS_keyctl, KEYCTL_READ, static_cast<int>(serial),
                               reinterpret_cast<char*>(out.data()), out.size());
    if (got != needed) {
        return makeError(ErrorCode::Device, "linux_keyring: KEYCTL_READ returned truncated payload");
    }
    return out;
}

Status linuxKeyringDeleteUserKey(std::string_view description) {
    const std::string desc(description);
    const long serial = ::syscall(SYS_keyctl, KEYCTL_SEARCH, KEY_SPEC_USER_KEYRING, "user",
                                  desc.c_str(), 0);
    if (serial < 0) {
        const int err = errno;
        if (err == ENOKEY) return okStatus();
        if (err == ENOSYS || err == EPERM || err == EACCES) {
            return makeError(ErrorCode::Unsupported,
                             "linux_keyring: kernel user keyring syscall blocked (" +
                                 std::string(std::strerror(err)) + ")");
        }
        return makeError(ErrorCode::Device,
                         "linux_keyring: KEYCTL_SEARCH failed (" + std::string(std::strerror(err)) + ")");
    }
    (void)::syscall(SYS_keyctl, KEYCTL_UNLINK, static_cast<int>(serial), KEY_SPEC_USER_KEYRING);
    (void)::syscall(SYS_keyctl, KEYCTL_REVOKE, static_cast<int>(serial));
    return okStatus();
}

#endif

}  // namespace ithaca::crypto::detail
