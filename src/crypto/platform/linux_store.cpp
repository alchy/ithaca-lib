// @component crypto_platform
// @purpose   Implementace linux_store: zaznamy souboru a ukazatele tajemstvi, klice zarizeni v Secret Service nebo v souboru profilu, volba uloziste jen pri zakladani.
// @depends   io, crypto
// @thread    any
//
// Doplnek add/linux-keys. Soubezny pristup: zapis tajemstvi "jen kdyz chybi" je atomicky (link bez
// prepisu); dva soubezni zakladatele v trezoru zalozi kazdy svou polozku (nahodne ithaca-item), vyhraje
// ten, jehoz ukazatel se zapise, porazeny svou polozku smaze. Klice zarizeni zaklada PlatformDeviceKeys
// pod zamkem profilu.
#include "linux_store.h"

#include "secret_file_posix.h"

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/random.h>
#include <ithaca/io/private_file.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

namespace ithaca::crypto::platform::linux_store {

namespace {

constexpr size_t kItemIdSize = 16;
constexpr size_t kMagicSize = 8;
constexpr size_t kScalarsSize = 2 * kP256PrivateKeySize;
constexpr std::array<uint8_t, kMagicSize> kSecretFileMagic = {'I', 'T', 'H', 'L', 'S', 'F', '0', '1'};
constexpr std::array<uint8_t, kMagicSize> kSecretPointerMagic = {'I', 'T', 'H', 'L', 'S', 'K', '0', '1'};
constexpr std::array<uint8_t, kMagicSize> kKeysFileMagic = {'I', 'T', 'H', 'L', 'P', 'K', '0', '1'};
constexpr size_t kMaxSecretRecord = kMagicSize + 4096 + kSha256Size;
constexpr size_t kKeysRecordSize = kMagicSize + kScalarsSize + kSha256Size;

std::string hexOf(ByteView bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string           out;
    out.reserve(bytes.size() * 2);
    for (const uint8_t byte : bytes) {
        out.push_back(kDigits[byte >> 4]);
        out.push_back(kDigits[byte & 0x0F]);
    }
    return out;
}

std::string secretFileName(const SecretSlot& slot) { return ".ithaca_pss_" + slot.slot_hex.substr(0, 32) + ".bin"; }
std::string keysFileName(std::string_view slot_hex) { return ".ithaca_pdk_" + std::string(slot_hex.substr(0, 32)) + ".key"; }

// SHA-256(domena 0 cast1 0 cast2 0 telo): kontrolni soucet zaznamu vazany na jeho jmeno.
Result<Sha256Digest> recordDigest(std::string_view domain, std::string_view first, std::string_view second, ByteView body) {
    SecretBytes material(domain.size() + first.size() + second.size() + 3 + body.size());   // telo muze byt tajemstvi
    uint8_t*    out = material.data();
    const auto  put = [&out](const void* data, size_t size) {
        if (size != 0) std::memcpy(out, data, size);
        out += size;
    };
    constexpr uint8_t kZero = 0;
    put(domain.data(), domain.size());
    put(&kZero, 1);
    put(first.data(), first.size());
    put(&kZero, 1);
    put(second.data(), second.size());
    put(&kZero, 1);
    put(body.data(), body.size());
    return sha256(material.view());
}

constexpr std::string_view kSecretDomain = "ithaca-linux-secret-file/v1";
constexpr std::string_view kKeysDomain = "ithaca-linux-device-keys/v1";

// Zaznam: magic | obsah | SHA-256(domena, jmeno, magic | obsah).
Result<SecretBytes> encodeRecord(const std::array<uint8_t, kMagicSize>& magic, ByteView content, std::string_view domain,
                                 std::string_view first, std::string_view second) {
    SecretBytes record(kMagicSize + content.size() + kSha256Size);
    std::memcpy(record.data(), magic.data(), kMagicSize);
    if (!content.empty()) std::memcpy(record.data() + kMagicSize, content.data(), content.size());
    const Result<Sha256Digest> digest = recordDigest(domain, first, second, record.view().first(kMagicSize + content.size()));
    if (!digest.ok()) return digest.error();
    std::memcpy(record.data() + kMagicSize + content.size(), digest.value().data(), kSha256Size);
    return record;
}

struct Decoded {
    bool     pointer = false;   // jen u tajemstvi: obsah je id polozky v trezoru
    ByteView content;           // ukazuje do zaznamu
};

// `keys`: zaznam klicu zarizeni (jen kKeysFileMagic); jinak zaznam tajemstvi (soubor nebo ukazatel).
Result<Decoded> decodeRecord(ByteView record, bool keys, std::string_view domain, std::string_view first,
                             std::string_view second, const char* what) {
    if (record.size() < kMagicSize + kSha256Size) return makeError(ErrorCode::Format, std::string(what) + ": record too short");
    Decoded        out;
    const ByteView magic = record.first(kMagicSize);
    const auto     is = [&magic](const std::array<uint8_t, kMagicSize>& expected) {
        return std::equal(magic.begin(), magic.end(), expected.begin());
    };
    if (keys ? !is(kKeysFileMagic) : !(is(kSecretFileMagic) || is(kSecretPointerMagic))) {
        return makeError(ErrorCode::Format, std::string(what) + ": unknown record header");
    }
    out.pointer = !keys && is(kSecretPointerMagic);
    const size_t               body = record.size() - kSha256Size;
    const Result<Sha256Digest> digest = recordDigest(domain, first, second, record.first(body));
    if (!digest.ok()) return digest.error();
    if (!constantTimeEqual(digest.value(), record.subspan(body))) {
        return makeError(ErrorCode::Format, std::string(what) + ": checksum mismatch (corrupted or another slot)");
    }
    out.content = record.subspan(kMagicSize, body - kMagicSize);
    return out;
}

// ---- Tajemstvi ----------------------------------------------------------------------------------

SecretAttributes secretAttributes(const SecretSlot& slot, std::string_view item_hex) {
    SecretAttributes attributes{{"ithaca-kind", "pss/v1"}, {"ithaca-slot", slot.slot_hex}};
    if (!item_hex.empty()) attributes.push_back({"ithaca-item", std::string(item_hex)});
    return attributes;
}

struct StoredSecret {
    SecretBytes record;   // drzi pamet, na kterou ukazuje decoded.content
    Decoded     decoded;
};

// Precte a overi zaznam tajemstvi. NotFound = neni.
Result<StoredSecret> readSecretRecord(const SecretSlot& slot) {
    Result<SecretBytes> record = secret_file::read(slot.metadata_dir, secretFileName(slot), kMaxSecretRecord);
    if (!record.ok()) return record.error();
    StoredSecret stored;
    stored.record = record.take();
    Result<Decoded> decoded = decodeRecord(stored.record.view(), false, kSecretDomain, slot.service, slot.account, "linux secret");
    if (!decoded.ok()) return decoded.error();
    if (decoded.value().pointer ? decoded.value().content.size() != kItemIdSize : decoded.value().content.empty()) {
        return makeError(ErrorCode::Format, "linux secret: record has invalid length");
    }
    stored.decoded = decoded.value();
    return stored;
}

// Po uspesnem probe() trezor byl: Unsupported z dalsiho volani (restart demona, vypadek D-Bus) je
// vypadek, ne "trezor neni" - nikdy nesmi vest k souborove zaloze (nalez review 1c).
Status afterProbe(Status status) {
    if (!status.ok() && status.code == ErrorCode::Unsupported) status.code = ErrorCode::Device;
    return status;
}

// Zamek slotu tajemstvi: <metadata_dir>/.ithaca_pss_<32 hex>.lock po dobu zapisu, cteni a mazani (nalez
// review 5: souběh deleteSecret se zakladanim). Ceka nejvys ~5 s, pak Busy.
Result<std::unique_ptr<io::FileLock>> lockSlot(const SecretSlot& slot) {
    const std::string path = slot.metadata_dir + "/.ithaca_pss_" + slot.slot_hex.substr(0, 32) + ".lock";
    for (int attempt = 0;; ++attempt) {
        Result<std::unique_ptr<io::FileLock>> lock = io::FileLock::acquire(path);
        if (lock.ok() || lock.error().code != ErrorCode::Busy || attempt >= 500) return lock;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

// Nachystany zapis: zaznam do souboru a pripadne nova polozka v trezoru (uz ulozena).
struct PreparedSecret {
    SecretBytes record;
    std::string item_hex;   // prazdne = zaznam "soubor"
};

// Zvoli uloziste (trezor, kdyz probe projde; soubor, kdyz trezor neni) a nachysta zaznam.
// `forbid_file`: existujici tajemstvi je v trezoru, soubor by bylo tiche oslabeni.
Result<PreparedSecret> prepareSecret(SecretService& service, const SecretSlot& slot, ByteView secret, bool forbid_file) {
    PreparedSecret prepared;
    const Status   probe = service.probe();
    if (!probe.ok() && probe.code != ErrorCode::Unsupported) return probe;   // zamceny trezor, chyba: zadna zaloha
    if (!probe.ok()) {
        if (forbid_file) {
            return makeError(ErrorCode::Device, "linux secret: the secret is kept in Secret Service, which is unavailable (" +
                                                    probe.message + ")");
        }
        Result<SecretBytes> record = encodeRecord(kSecretFileMagic, secret, kSecretDomain, slot.service, slot.account);
        if (!record.ok()) return record.error();
        prepared.record = record.take();
        return prepared;
    }
    std::array<uint8_t, kItemIdSize> item{};
    if (const Status random = randomBytes(item); !random.ok()) return random;
    prepared.item_hex = hexOf(item);
    if (const Status stored = afterProbe(service.store(secretAttributes(slot, prepared.item_hex),
                                                       "ithaca secret " + slot.slot_hex.substr(0, 16), secret));
        !stored.ok()) {
        return stored;
    }
    Result<SecretBytes> record = encodeRecord(kSecretPointerMagic, item, kSecretDomain, slot.service, slot.account);
    if (!record.ok()) {
        (void)service.clear(secretAttributes(slot, prepared.item_hex));   // hlavni chyba ma prednost
        return record.error();
    }
    prepared.record = record.take();
    return prepared;
}

Error withCleanup(Error failure, const Status& cleanup) {
    if (!cleanup.ok()) failure.message += "; cleanup failed: " + cleanup.message;
    return failure;
}

// ---- Klice zarizeni --------------------------------------------------------------------------------

// Softwarovy par nad skalary v pameti (vynuluji se se zanikem objektu).
class ScalarKeyPair final : public NativeKeyPair {
public:
    ScalarKeyPair(P256KeyPair sign, P256KeyPair agree) : sign_(std::move(sign)), agree_(std::move(agree)) {}
    Result<P256Signature> sign(ByteView message) override { return p256Sign(sign_.private_key.view(), message); }
    Result<SecretBytes>   agree(const P256PublicKey& peer) override { return p256SharedSecret(agree_.private_key.view(), peer); }
    P256PublicKey         signingPublicKey() const override { return sign_.public_key; }
    P256PublicKey         agreementPublicKey() const override { return agree_.public_key; }

private:
    P256KeyPair sign_;
    P256KeyPair agree_;
};

Result<std::unique_ptr<NativeKeyPair>> pairFromScalars(ByteView scalars, std::string_view kind) {
    if (scalars.size() != kScalarsSize) return makeError(ErrorCode::Format, std::string(kind) + ": stored keys have invalid length");
    Result<P256KeyPair> sign = p256KeyPairFromPrivateKey(scalars.first(kP256PrivateKeySize));
    Result<P256KeyPair> agree = p256KeyPairFromPrivateKey(scalars.subspan(kP256PrivateKeySize));
    if (!sign.ok() || !agree.ok()) return makeError(ErrorCode::Format, std::string(kind) + ": stored keys are invalid");
    return std::unique_ptr<NativeKeyPair>(new ScalarKeyPair(sign.take(), agree.take()));
}

Result<SecretBytes> freshScalars() {
    Result<P256KeyPair> sign = p256GenerateKeyPair();
    if (!sign.ok()) return sign.error();
    Result<P256KeyPair> agree = p256GenerateKeyPair();
    if (!agree.ok()) return agree.error();
    SecretBytes scalars(kScalarsSize);
    std::memcpy(scalars.data(), sign.value().private_key.data(), kP256PrivateKeySize);
    std::memcpy(scalars.data() + kP256PrivateKeySize, agree.value().private_key.data(), kP256PrivateKeySize);
    return scalars;
}

SecretAttributes keysAttributes(std::string_view slot_hex) {
    return SecretAttributes{{"ithaca-kind", "pdk/v1"}, {"ithaca-slot", std::string(slot_hex)}};
}

Status checkSlot(std::string_view slot_hex) {
    if (slot_hex.size() < 32) return makeError(ErrorCode::InvalidArgument, "linux keys: invalid slot");
    return okStatus();
}

Status needDirectory(std::string_view metadata_dir) {
    if (metadata_dir.empty()) return makeError(ErrorCode::InvalidArgument, "linux_file: metadata_dir is required");
    return okStatus();
}

Error unknownKind() { return makeError(ErrorCode::Unsupported, "unknown native key kind on Linux"); }

}  // namespace

// ---- Tajemstvi ----------------------------------------------------------------------------------

const char* backendName(SecretService& service) noexcept {
    try {
        const Status probe = service.probe();
        return !probe.ok() && probe.code == ErrorCode::Unsupported ? kFileKind : kKeyringKind;
    } catch (...) {
        return kFileKind;
    }
}

namespace {

Result<SecretBytes> loadSecretOnce(SecretService& service, const SecretSlot& slot, std::string& item_hex_out) {
    Result<StoredSecret> stored = readSecretRecord(slot);
    if (!stored.ok()) return stored.error();   // NotFound = neni ulozeno; prava, odkaz, poskozeni: fail-closed
    if (!stored.value().decoded.pointer) return SecretBytes(stored.value().decoded.content);
    const std::string item_hex = hexOf(stored.value().decoded.content);
    item_hex_out = item_hex;
    if (const Status probe = service.probe(); !probe.ok()) {
        return makeError(ErrorCode::Device, "linux secret: the secret is kept in Secret Service, which is unavailable (" +
                                                probe.message + ")");
    }
    Result<SecretBytes> secret = service.lookup(secretAttributes(slot, item_hex));
    if (!secret.ok()) {
        if (secret.error().code == ErrorCode::NotFound || secret.error().code == ErrorCode::Unsupported) {
            return makeError(ErrorCode::Device, "linux secret: the secret is missing in Secret Service (" + secret.error().message + ")");
        }
        return secret.error();
    }
    if (secret.value().empty() || secret.value().size() > 4096) return makeError(ErrorCode::Format, "linux secret: invalid length in Secret Service");
    return secret;
}

}  // namespace

Result<SecretBytes> loadSecret(SecretService& service, const SecretSlot& slot) {
    std::string         item_hex;
    Result<SecretBytes> loaded = loadSecretOnce(service, slot, item_hex);
    if (loaded.ok() || item_hex.empty() || loaded.error().code != ErrorCode::Device) return loaded;
    // Soubezny storeSecret mohl mezi ctenim ukazatele a hledanim polozku nahradit (nalez review 6):
    // kdyz se ukazatel zmenil, jeste jednou.
    std::string again_hex;
    Result<StoredSecret> again = readSecretRecord(slot);
    if (again.ok() && again.value().decoded.pointer && hexOf(again.value().decoded.content) != item_hex) {
        return loadSecretOnce(service, slot, again_hex);
    }
    return loaded;
}

Result<bool> storeSecretIfAbsent(SecretService& service, const SecretSlot& slot, ByteView secret) {
    if (const Status dir = io::ensurePrivateDirectory(slot.metadata_dir); !dir.ok()) return dir;
    const Result<std::unique_ptr<io::FileLock>> locked = lockSlot(slot);
    if (!locked.ok()) return locked.error();
    Result<PreparedSecret> prepared = prepareSecret(service, slot, secret, false);
    if (!prepared.ok()) return prepared.error();
    const Result<bool> created = secret_file::createExclusive(slot.metadata_dir, secretFileName(slot), prepared.value().record.view());
    if (!prepared.value().item_hex.empty() && (!created.ok() || !created.value())) {
        // Prohrany soubeh nebo chyba zapisu: nase polozka v trezoru nikam nevede, smazat ji.
        const Status cleanup = service.clear(secretAttributes(slot, prepared.value().item_hex));
        if (!created.ok()) return withCleanup(created.error(), cleanup);
        if (!cleanup.ok()) return cleanup;
    }
    return created;
}

Status storeSecret(SecretService& service, const SecretSlot& slot, ByteView secret) {
    if (const Status dir = io::ensurePrivateDirectory(slot.metadata_dir); !dir.ok()) return dir;
    const Result<std::unique_ptr<io::FileLock>> locked = lockSlot(slot);
    if (!locked.ok()) return locked.error();
    // Stavajici zaznam: ukazatel do trezoru se nesmi prepsat souborem; poskozeny zaznam se prepise.
    std::string    old_item;
    Result<StoredSecret> existing = readSecretRecord(slot);
    if (existing.ok()) {
        if (existing.value().decoded.pointer) old_item = hexOf(existing.value().decoded.content);
    } else if (existing.error().code != ErrorCode::NotFound && existing.error().code != ErrorCode::Format) {
        return existing.error();   // odkaz, cizi vlastnik, volna prava, I/O: fail-closed
    }
    // Poskozeny zaznam mohl byt ukazatel do trezoru: soubor by bylo tiche oslabeni (nalez review 9b).
    const bool corrupted = !existing.ok() && existing.error().code == ErrorCode::Format;
    Result<PreparedSecret> prepared = prepareSecret(service, slot, secret, !old_item.empty() || corrupted);
    if (!prepared.ok()) return prepared.error();
    const Status replaced = secret_file::replace(slot.metadata_dir, secretFileName(slot), prepared.value().record.view());
    if (!replaced.ok()) {
        if (prepared.value().item_hex.empty()) return replaced;
        return withCleanup(replaced, service.clear(secretAttributes(slot, prepared.value().item_hex)));
    }
    // Stara polozka v trezoru uz nikam nevede. Kdyz ji nejde smazat, nove tajemstvi presto plati; zbytek
    // uklidi deleteSecret (maze vsechny polozky slotu).
    if (!old_item.empty()) (void)service.clear(secretAttributes(slot, old_item));
    return okStatus();
}

Status deleteSecret(SecretService& service, const SecretSlot& slot) {
    // Zamek jen kdyz slozka je (jinak neni co mazat v souboru; polozky trezoru se smazou i tak).
    Result<std::unique_ptr<io::FileLock>> locked = std::unique_ptr<io::FileLock>();
    if (secret_file::checkPrivateDirectory(slot.metadata_dir).ok()) locked = lockSlot(slot);
    if (!locked.ok()) return locked.error();
    Result<StoredSecret> existing = readSecretRecord(slot);
    const bool           pointer = existing.ok() && existing.value().decoded.pointer;
    // Bez zaznamu (slozka profilu uz smazana) nejde poznat, zda tajemstvi bylo v trezoru: chyba trezoru se
    // pak nezahazuje, jinak by zamceny trezor vypadal jako "smazano" a polozka by v nem zustala. Trezor,
    // ktery na systemu neni (Unsupported), zadnou polozku mit nemuze.
    const bool unknown = !existing.ok() && existing.error().code == ErrorCode::NotFound;
    // Vsechny polozky slotu v trezoru (i osirele po padu nebo prepisu). Kdyz je tajemstvi v trezoru
    // a ten je nedostupny, soubor s ukazatelem zustane a vrati se chyba (dalsi volani to zkusi znovu).
    const Status probe = service.probe();
    if (probe.ok()) {
        const Status cleared = service.clear(secretAttributes(slot, {}));
        if (!cleared.ok() && (pointer || unknown)) return cleared;
    } else if (pointer || (unknown && probe.code != ErrorCode::Unsupported)) {
        return makeError(ErrorCode::Device, "linux secret: cannot delete the secret from Secret Service (" + probe.message + ")");
    }
    return secret_file::remove(slot.metadata_dir, secretFileName(slot));
}

// ---- Klice zarizeni --------------------------------------------------------------------------------

std::vector<NativeKind> nativeKinds() { return {NativeKind{kKeyringKind, false}, NativeKind{kFileKind, false}}; }

Result<std::unique_ptr<NativeKeyPair>> openKeys(SecretService& service, std::string_view kind, std::string_view slot_hex,
                                                std::string_view metadata_dir) {
    if (const Status slot = checkSlot(slot_hex); !slot.ok()) return slot;
    if (kind == kKeyringKind) {
        if (const Status probe = service.probe(); !probe.ok()) return probe;
        Result<SecretBytes> scalars = service.lookup(keysAttributes(slot_hex));
        if (!scalars.ok()) return scalars.error();   // NotFound = klice nejsou
        return pairFromScalars(scalars.value().view(), kind);
    }
    if (kind == kFileKind) {
        if (const Status dir = needDirectory(metadata_dir); !dir.ok()) return dir;
        Result<SecretBytes> record = secret_file::read(std::string(metadata_dir), keysFileName(slot_hex), kKeysRecordSize);
        if (!record.ok()) return record.error();
        Result<Decoded> decoded = decodeRecord(record.value().view(), true, kKeysDomain, slot_hex, kFileKind, "linux_file");
        if (!decoded.ok()) return decoded.error();
        return pairFromScalars(decoded.value().content, kind);
    }
    return unknownKind();
}

Result<std::unique_ptr<NativeKeyPair>> createKeys(SecretService& service, std::string_view kind, std::string_view slot_hex,
                                                  std::string_view metadata_dir) {
    if (const Status slot = checkSlot(slot_hex); !slot.ok()) return slot;
    if (kind != kKeyringKind && kind != kFileKind) return unknownKind();
    if (kind == kFileKind) {
        if (const Status dir = needDirectory(metadata_dir); !dir.ok()) return dir;
    } else if (Status probe = service.probe(); !probe.ok()) {
        // Unsupported: trezor neni (PlatformDeviceKeys zkusi soubor a text da do fallbackReason);
        // Device: zadna zaloha. Text vzdy zacina jmenem druhu.
        if (probe.message.rfind(kKeyringKind, 0) != 0) probe.message = std::string(kKeyringKind) + ": " + probe.message;
        return probe;
    }
    Result<SecretBytes> scalars = freshScalars();
    if (!scalars.ok()) return scalars.error();
    Result<std::unique_ptr<NativeKeyPair>> pair = pairFromScalars(scalars.value().view(), kind);
    if (!pair.ok()) return pair.error();
    if (kind == kKeyringKind) {
        // Po uspesnem probe je Unsupported vypadek trezoru (Device), ne duvod pro souborovou zalohu.
        if (const Status stored = afterProbe(service.store(keysAttributes(slot_hex),
                                                           "ithaca device keys " + std::string(slot_hex.substr(0, 16)),
                                                           scalars.value().view()));
            !stored.ok()) {
            return stored;
        }
        // Zpetne cteni: skalary jsou softwarove, riziko je v trezoru (stejne pravidlo jako u macos_keychain).
        const Result<SecretBytes> back = service.lookup(keysAttributes(slot_hex));
        if (!back.ok() || !constantTimeEqual(back.value().view(), scalars.value().view())) {
            const Error failed = back.ok() ? makeError(ErrorCode::Device, "linux_keyring: stored keys do not read back")
                                           : Error(afterProbe(back.error()));
            return withCleanup(failed, service.clear(keysAttributes(slot_hex)));
        }
        return pair;
    }
    Result<SecretBytes> record = encodeRecord(kKeysFileMagic, scalars.value().view(), kKeysDomain, slot_hex, kFileKind);
    if (!record.ok()) return record.error();
    const std::string  dir(metadata_dir);
    const Result<bool> created = secret_file::createExclusive(dir, keysFileName(slot_hex), record.value().view());
    if (!created.ok()) return created.error();
    if (!created.value()) return makeError(ErrorCode::Format, "linux_file: keys exist without a key marker (call deleteKeys)");
    const Result<SecretBytes> back = secret_file::read(dir, keysFileName(slot_hex), kKeysRecordSize);
    if (!back.ok() || !constantTimeEqual(back.value().view(), record.value().view())) {
        const Error failed = back.ok() ? makeError(ErrorCode::Io, "linux_file: stored keys do not read back") : back.error();
        return withCleanup(failed, secret_file::remove(dir, keysFileName(slot_hex)));
    }
    return pair;
}

Status deleteKeys(SecretService& service, std::string_view kind, std::string_view slot_hex, std::string_view metadata_dir) {
    if (const Status slot = checkSlot(slot_hex); !slot.ok()) return slot;
    if (kind == kKeyringKind) {
        if (const Status probe = service.probe(); !probe.ok()) return probe;
        return service.clear(keysAttributes(slot_hex));
    }
    if (kind == kFileKind) {
        if (const Status dir = needDirectory(metadata_dir); !dir.ok()) return dir;
        return secret_file::remove(std::string(metadata_dir), keysFileName(slot_hex));
    }
    return unknownKind();
}

}  // namespace ithaca::crypto::platform::linux_store
