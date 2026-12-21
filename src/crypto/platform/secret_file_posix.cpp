// @component crypto_platform
// @purpose   Implementace secret_file (POSIX): kontrola soukrome slozky a souboru na otevrenem popisovaci, atomicky zapis (temp + fsync + link/rename + fsync slozky), smazani s prepisem nulami.
// @depends   crypto
// @thread    any
//
// Proc ne io::writePrivateFile / io::readPrivateFile: zapis tam ma pevne jmeno "<cil>.tmp" (dva soubezne
// zapisy si ho navzajem smazou), neumi zapis bez prepisu a nedela fsync slozky; cteni vraci pri odkazu
// nebo cizim vlastnikovi Io, kdezto smlouva uloziste chce VerificationFailed. Nova verejna funkce v io by
// pridala API, C ABI i Python bez potreby mimo crypto_platform.
#include "secret_file_posix.h"

#include <ithaca/crypto/random.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ithaca::crypto::platform::secret_file {

namespace {

// Popisovac zavreny pri zaniku (zavreni nema co hlasit: cteni nebo zapis uz probehl a overil se fsync).
class Fd {
public:
    explicit Fd(int fd = -1) noexcept : fd_(fd) {}
    ~Fd() {
        if (fd_ >= 0) ::close(fd_);
    }
    Fd(const Fd&)            = delete;
    Fd& operator=(const Fd&) = delete;
    int  get() const noexcept { return fd_; }
    int  release() noexcept {
        const int fd = fd_;
        fd_ = -1;
        return fd;
    }

private:
    int fd_;
};

std::string errnoText(int code) { return std::strerror(code); }

Error ioError(const std::string& what, int code) { return makeError(ErrorCode::Io, "secret file: " + what + ": " + errnoText(code)); }

// Odkaz v poslednim clanku s O_NOFOLLOW: Linux a macOS ELOOP, FreeBSD EMLINK.
bool isLinkErrno(int code) { return code == ELOOP || code == EMLINK; }

Status checkName(const std::string& name) {
    if (name.empty() || name.find('/') != std::string::npos || name == "." || name == "..") {
        return makeError(ErrorCode::InvalidArgument, "secret file: invalid file name");
    }
    return okStatus();
}

// Otevre slozku bez nasledovani odkazu a overi vlastnika a prava na popisovaci. Vraci popisovac
// (zavira volajici, typicky pres Fd).
Result<int> openPrivateDir(const std::string& dir) {
    if (dir.empty()) return makeError(ErrorCode::InvalidArgument, "secret file: empty directory");
    const int fd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        const int code = errno;
        if (code == ENOENT) return makeError(ErrorCode::NotFound, "secret file: directory does not exist: " + dir);
        if (isLinkErrno(code) || code == ENOTDIR) {
            return makeError(ErrorCode::VerificationFailed, "secret file: directory is a symlink or not a directory: " + dir);
        }
        return ioError("cannot open directory " + dir, code);
    }
    Fd          owned(fd);
    struct stat info {};
    if (::fstat(fd, &info) != 0) return ioError("cannot stat directory " + dir, errno);
    if (!S_ISDIR(info.st_mode)) return makeError(ErrorCode::VerificationFailed, "secret file: not a directory: " + dir);
    if (info.st_uid != ::geteuid()) return makeError(ErrorCode::VerificationFailed, "secret file: directory has another owner: " + dir);
    if ((info.st_mode & 077) != 0) return makeError(ErrorCode::VerificationFailed, "secret file: directory is not private (mode & 077): " + dir);
    return owned.release();
}

// Overi otevreny soubor: bezny, vlastnik = efektivni uzivatel, zadna prava pro skupinu a ostatni.
Status checkOpenedFile(int fd, const std::string& name, ErrorCode refuse) {
    struct stat info {};
    if (::fstat(fd, &info) != 0) return ioError("cannot stat " + name, errno);
    if (!S_ISREG(info.st_mode)) return makeError(refuse, "secret file: not a regular file: " + name);
    if (info.st_uid != ::geteuid()) return makeError(refuse, "secret file: file has another owner: " + name);
    if ((info.st_mode & 077) != 0) return makeError(refuse, "secret file: file is not private (mode & 077): " + name);
    return okStatus();
}

Status writeAll(int fd, ByteView data) {
    size_t offset = 0;
    while (offset < data.size()) {
        const ssize_t written = ::write(fd, data.data() + offset, data.size() - offset);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) return ioError("write failed", written < 0 ? errno : EIO);
        offset += static_cast<size_t>(written);
    }
    return okStatus();
}

Status syncDir(int dir_fd) {
    if (::fsync(dir_fd) != 0) return ioError("cannot sync directory", errno);
    return okStatus();
}

// Jedinecny docasny soubor "<name>.tmp.<16 hex>" s obsahem `data`, zapsany na disk. Vraci jeho jmeno.
Result<std::string> writeTemp(int dir_fd, const std::string& name, ByteView data) {
    std::array<uint8_t, 8> nonce{};
    if (const Status random = randomBytes(nonce); !random.ok()) return random;
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string           temp = name + ".tmp.";
    for (const uint8_t byte : nonce) {
        temp.push_back(kDigits[byte >> 4]);
        temp.push_back(kDigits[byte & 0x0F]);
    }
    const int fd = ::openat(dir_fd, temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) return ioError("cannot create temporary file", errno);
    Status status = okStatus();
    {
        Fd owned(fd);
        if (::fchmod(fd, 0600) != 0) status = ioError("cannot set file mode", errno);   // umask jen ubira; presne 0600
        if (status.ok()) status = writeAll(fd, data);
        if (status.ok() && ::fsync(fd) != 0) status = ioError("cannot sync temporary file", errno);
    }
    if (!status.ok()) {
        ::unlinkat(dir_fd, temp.c_str(), 0);   // uklid; hlavni chyba ma prednost
        return status;
    }
    return temp;
}

}  // namespace

Status checkPrivateDirectory(const std::string& dir) {
    const Result<int> fd = openPrivateDir(dir);
    if (!fd.ok()) return fd.error();
    ::close(fd.value());
    return okStatus();
}

Result<bool> createExclusive(const std::string& dir, const std::string& name, ByteView data) {
    if (const Status valid = checkName(name); !valid.ok()) return valid;
    const Result<int> opened = openPrivateDir(dir);
    if (!opened.ok()) return opened.error();
    const Fd                  dir_fd(opened.value());
    const Result<std::string> temp = writeTemp(dir_fd.get(), name, data);
    if (!temp.ok()) return temp.error();
    // link() selze s EEXIST, kdyz cil uz je: zapis "jen kdyz chybi" bez okna mezi kontrolou a zapisem.
    const int linked = ::linkat(dir_fd.get(), temp.value().c_str(), dir_fd.get(), name.c_str(), 0);
    const int link_error = errno;
    const int removed = ::unlinkat(dir_fd.get(), temp.value().c_str(), 0);
    const int remove_error = errno;
    if (linked != 0) {
        if (link_error == EEXIST) {
            if (removed != 0) return ioError("cannot remove temporary file", remove_error);
            return false;
        }
        return ioError("cannot link file into place", link_error);
    }
    // Cil je zapsany a plati. Selhani uklidu docasneho jmena (druhy odkaz na tentyz obsah; uklidi ho
    // remove()) ani fsync slozky uz neni neuspech zapisu: volajici by jinak smazal, na co cil ukazuje.
    (void)removed;
    (void)remove_error;
    (void)syncDir(dir_fd.get());
    return true;
}

Status replace(const std::string& dir, const std::string& name, ByteView data) {
    if (const Status valid = checkName(name); !valid.ok()) return valid;
    const Result<int> opened = openPrivateDir(dir);
    if (!opened.ok()) return opened.error();
    const Fd                  dir_fd(opened.value());
    const Result<std::string> temp = writeTemp(dir_fd.get(), name, data);
    if (!temp.ok()) return temp.error();
    if (::renameat(dir_fd.get(), temp.value().c_str(), dir_fd.get(), name.c_str()) != 0) {
        const int code = errno;
        ::unlinkat(dir_fd.get(), temp.value().c_str(), 0);   // uklid; hlavni chyba ma prednost
        return ioError("cannot rename file into place", code);
    }
    // Po rename novy obsah plati; selhani fsync slozky uz neni neuspech zapisu (viz createExclusive).
    (void)syncDir(dir_fd.get());
    return okStatus();
}

Result<SecretBytes> read(const std::string& dir, const std::string& name, size_t max_bytes) {
    if (const Status valid = checkName(name); !valid.ok()) return valid;
    const Result<int> opened = openPrivateDir(dir);
    if (!opened.ok()) return opened.error();
    const Fd  dir_fd(opened.value());
    const int fd = ::openat(dir_fd.get(), name.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        const int code = errno;
        if (code == ENOENT) return makeError(ErrorCode::NotFound, "secret file: no such file: " + name);
        if (isLinkErrno(code)) return makeError(ErrorCode::VerificationFailed, "secret file: refusing symlink: " + name);
        return ioError("cannot open " + name, code);
    }
    const Fd file(fd);
    if (const Status checked = checkOpenedFile(fd, name, ErrorCode::VerificationFailed); !checked.ok()) return checked;
    // Cteni do SecretBytes o jeden bajt vetsiho nez mez: vetsi soubor (i ten, ktery behem cteni naroste) = Format.
    SecretBytes buffer(max_bytes + 1);
    size_t      total = 0;
    while (total < buffer.size()) {
        const ssize_t got = ::read(fd, buffer.data() + total, buffer.size() - total);
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) return ioError("cannot read " + name, errno);
        if (got == 0) break;
        total += static_cast<size_t>(got);
    }
    if (total > max_bytes) return makeError(ErrorCode::Format, "secret file: file is larger than expected: " + name);
    return SecretBytes(buffer.view().first(total));   // buffer se pri zaniku vynuluje
}

namespace {

// Smaze jmeno `name` ve slozce `dir_fd` s prepisem nulami (jen vlastni bezny soubor s jedinym odkazem;
// soubor s vice odkazy se jen odpoji, aby se nevynuloval obsah pod jinym jmenem). Neexistuje = OK.
Status shredAt(int dir_fd, const std::string& name) {
    const int fd = ::openat(dir_fd, name.c_str(), O_WRONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        const int code = errno;
        if (code == ENOENT) return okStatus();
        if (isLinkErrno(code)) return makeError(ErrorCode::Io, "secret file: refusing to delete a symlink: " + name);
        if (code != EACCES) return ioError("cannot open " + name + " for deletion", code);
        // Soubor bez prava zapisu: bez prepisu, ale jen vlastni bezny soubor (fstatat bez nasledovani odkazu).
        struct stat info {};
        if (::fstatat(dir_fd, name.c_str(), &info, AT_SYMLINK_NOFOLLOW) != 0) return ioError("cannot stat " + name, errno);
        if (!S_ISREG(info.st_mode) || info.st_uid != ::geteuid()) {
            return makeError(ErrorCode::Io, "secret file: refusing to delete a foreign or special file: " + name);
        }
        if (::unlinkat(dir_fd, name.c_str(), 0) != 0) return ioError("cannot delete " + name, errno);
        if (const Status synced = syncDir(dir_fd); !synced.ok()) return synced;
        return makeError(ErrorCode::Io, "secret file: deleted without overwrite (file was read-only): " + name);
    }
    Status overwrite = okStatus();
    {
        const Fd    file(fd);
        struct stat info {};
        if (::fstat(fd, &info) != 0) return ioError("cannot stat " + name, errno);
        // Cizi nebo zvlastni soubor se nemaze; volna prava vlastniho souboru mazani neblokuji.
        if (!S_ISREG(info.st_mode) || info.st_uid != ::geteuid()) {
            return makeError(ErrorCode::Io, "secret file: refusing to delete a foreign or special file: " + name);
        }
        const std::vector<uint8_t> zeros(4096, 0);
        off_t                      left = info.st_nlink == 1 ? info.st_size : 0;
        while (overwrite.ok() && left > 0) {
            const size_t part = static_cast<size_t>(std::min<off_t>(left, static_cast<off_t>(zeros.size())));
            overwrite = writeAll(fd, ByteView(zeros.data(), part));
            left -= static_cast<off_t>(part);
        }
        if (overwrite.ok() && ::fsync(fd) != 0) overwrite = ioError("cannot sync overwritten file", errno);
    }
    if (::unlinkat(dir_fd, name.c_str(), 0) != 0) {
        const Error removed = ioError("cannot delete " + name, errno);
        if (!overwrite.ok()) return makeError(ErrorCode::Io, overwrite.message + "; " + removed.message);
        return removed;
    }
    if (const Status synced = syncDir(dir_fd); !synced.ok()) return synced;
    return overwrite;
}

// Docasne soubory "<name>.tmp.*" po padu mezi zapisem a link/rename (mohou nest tajemstvi).
Status shredStaleTemps(int dir_fd, const std::string& name) {
    const int listing_fd = ::dup(dir_fd);
    if (listing_fd < 0) return ioError("cannot list directory", errno);
    DIR* listing = ::fdopendir(listing_fd);
    if (listing == nullptr) {
        const int code = errno;
        ::close(listing_fd);
        return ioError("cannot list directory", code);
    }
    const std::string        prefix = name + ".tmp.";
    std::vector<std::string> stale;
    while (const dirent* entry = ::readdir(listing)) {
        const std::string entry_name(entry->d_name);
        if (entry_name.size() == prefix.size() + 16 && entry_name.compare(0, prefix.size(), prefix) == 0) stale.push_back(entry_name);
    }
    ::closedir(listing);
    Status result = okStatus();
    for (const std::string& temp : stale) {
        const Status removed = shredAt(dir_fd, temp);
        if (result.ok() && !removed.ok()) result = removed;
    }
    return result;
}

}  // namespace

Status remove(const std::string& dir, const std::string& name) {
    if (const Status valid = checkName(name); !valid.ok()) return valid;
    const Result<int> opened = openPrivateDir(dir);
    if (!opened.ok()) {
        if (opened.error().code == ErrorCode::NotFound) return okStatus();   // neni slozka = neni ani soubor
        return opened.error();
    }
    const Fd     dir_fd(opened.value());
    const Status main = shredAt(dir_fd.get(), name);
    const Status temps = shredStaleTemps(dir_fd.get(), name);
    return main.ok() ? temps : main;
}

}  // namespace ithaca::crypto::platform::secret_file
