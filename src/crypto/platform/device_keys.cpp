// @component crypto_platform
// @purpose   PlatformDeviceKeys: pravidla fail-closed (znacka v profilu, osirely klic, zadna nova identita), samotest a volba uloziste nad adapterem OS.
// @depends   util, io, crypto
// @thread    any
//
// Prevzato z WIP (audit-fixes, src/crypto/platform_device_keys.cpp) a upraveno: OS cast v adapterech
// os_store_*.cpp, softwarovy rezim odstranen (WIP sifroval skalary klicem odvozenym z konstanty a
// nonce na disku - zadna ochrana; testy maji SoftwareDeviceKeys), na macOS bez Secure Enclave drzi
// skalary primo polozka Keychain (WIP: v Keychain klic, ktery sifroval skalary, a sifrovane skalary v souboru na disku), Linux bez podpory (keyring
// @u neni trvaly), soubezne open chrani zamek souboru.
#include <ithaca/crypto/platform_device_keys.h>

#include "os_store.h"

#include <ithaca/crypto/hash.h>
#include <ithaca/io/private_file.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string_view>
#include <vector>

namespace ithaca::crypto {

namespace {

constexpr std::string_view       kSlotDomain = "ithaca-platform-device-keys/v1";
constexpr std::array<uint8_t, 8> kMarkerMagic = {'I', 'T', 'H', 'P', 'D', 'K', 'M', '1'};
// Znacka: magic (8) | druh (1) | podpisovy verejny (65) | dohodovy verejny (65) | SHA-256 (32).
constexpr size_t kMarkerBody = 8 + 1 + kP256PublicKeySize + kP256PublicKeySize;
constexpr size_t kMarkerSize = kMarkerBody + kSha256Size;
constexpr size_t kScalarsSize = 2 * kP256PrivateKeySize;   // polozka Keychain: podpisovy || dohodovy skalar

// Druhy uloziste a jejich cislo ve znacce (jmena = KeyStoreKind kanonu). Cislo = poradi + 1 a je trvale
// zapsane ve znackach: nove druhy jen na konec (doplnek add/linux-keys: 5 linux_keyring, 6 linux_file).
constexpr std::array<std::string_view, 6> kKinds = {"macos_secure_enclave", "macos_keychain", "windows_tpm",
                                                    "windows_cng",          "linux_keyring",  "linux_file"};

int kindId(std::string_view kind) {
    for (size_t index = 0; index < kKinds.size(); ++index)
        if (kKinds[index] == kind) return static_cast<int>(index) + 1;
    return 0;
}

struct Slot {
    std::string slot_hex;
    std::string marker_path;
    std::string lock_path;
    std::string secret_account;   // polozka se skalary (jen druh drzeny ulozistem tajemstvi)
};

Status validate(const PlatformDeviceKeys::Options& options) {
    if (options.service_name.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: service_name is empty");
    if (options.account_or_profile_id.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: account_or_profile_id is empty");
    if (options.metadata_dir.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: metadata_dir is empty");
    return okStatus();
}

Result<Slot> slotOf(const PlatformDeviceKeys::Options& options) {
    Result<std::string> hex = platform::slotHex(kSlotDomain, options.service_name, options.account_or_profile_id);
    if (!hex.ok()) return hex.error();
    Slot                        slot;
    slot.slot_hex = hex.take();
    const std::filesystem::path dir = util::u8path(options.metadata_dir);
    const std::string           short_id = slot.slot_hex.substr(0, 32);
    slot.marker_path = util::u8str(dir / (".ithaca_pdk_" + short_id + ".bin"));
    slot.lock_path = util::u8str(dir / (".ithaca_pdk_" + short_id + ".lock"));
    slot.secret_account = "ithaca.pdk.v1:" + slot.slot_hex;
    return slot;
}

platform::SecretSlot scalarSlot(const PlatformDeviceKeys::Options& options, const Slot& slot) {
    // Jmeno slotu tajemstvi = jmeno slotu klicu (jedna polozka na profil).
    return platform::SecretSlot{options.service_name, slot.secret_account, options.metadata_dir, slot.slot_hex};
}

// Kontrolni soucet znacky je vazany na service a account: znacku jineho profilu nejde podstrcit.
Result<Sha256Digest> markerDigest(const PlatformDeviceKeys::Options& options, ByteView body) {
    std::vector<uint8_t> material(kSlotDomain.begin(), kSlotDomain.end());
    material.push_back(0);
    material.insert(material.end(), options.service_name.begin(), options.service_name.end());
    material.push_back(0);
    material.insert(material.end(), options.account_or_profile_id.begin(), options.account_or_profile_id.end());
    material.push_back(0);
    material.insert(material.end(), body.begin(), body.end());
    return sha256(material);
}

struct Marker {
    std::string_view kind;
    P256PublicKey    sign_public{};
    P256PublicKey    agree_public{};
};

Result<std::vector<uint8_t>> encodeMarker(const PlatformDeviceKeys::Options& options, const Marker& marker) {
    std::vector<uint8_t> bytes(kMarkerMagic.begin(), kMarkerMagic.end());
    bytes.push_back(static_cast<uint8_t>(kindId(marker.kind)));
    bytes.insert(bytes.end(), marker.sign_public.begin(), marker.sign_public.end());
    bytes.insert(bytes.end(), marker.agree_public.begin(), marker.agree_public.end());
    const Result<Sha256Digest> digest = markerDigest(options, bytes);
    if (!digest.ok()) return digest.error();
    bytes.insert(bytes.end(), digest.value().begin(), digest.value().end());
    return bytes;
}

Result<Marker> decodeMarker(const PlatformDeviceKeys::Options& options, ByteView bytes) {
    if (bytes.size() != kMarkerSize || !std::equal(kMarkerMagic.begin(), kMarkerMagic.end(), bytes.begin())) {
        return makeError(ErrorCode::Format, "PlatformDeviceKeys: invalid key marker");
    }
    const Result<Sha256Digest> digest = markerDigest(options, bytes.first(kMarkerBody));
    if (!digest.ok()) return digest.error();
    if (!constantTimeEqual(digest.value(), bytes.subspan(kMarkerBody))) {
        return makeError(ErrorCode::Format, "PlatformDeviceKeys: key marker checksum mismatch (corrupted or another profile)");
    }
    const uint8_t id = bytes[8];
    if (id == 0 || id > kKinds.size()) return makeError(ErrorCode::Format, "PlatformDeviceKeys: unknown key store kind in marker");
    Marker marker;
    marker.kind = kKinds[id - 1];
    const Result<P256PublicKey> sign_public = p256ParsePublicKey(bytes.subspan(9, kP256PublicKeySize));
    const Result<P256PublicKey> agree_public = p256ParsePublicKey(bytes.subspan(9 + kP256PublicKeySize, kP256PublicKeySize));
    if (!sign_public.ok() || !agree_public.ok()) return makeError(ErrorCode::Format, "PlatformDeviceKeys: invalid public key in marker");
    marker.sign_public = sign_public.value();
    marker.agree_public = agree_public.value();
    return marker;
}

// Samotest pred zapisem znacky: podpis projde overenim a ECDH dava stejny vysledek jako softwarova
// strana (u NCrypt zachyti i chybne poradi bajtu RAW_SECRET).
template <typename SignFn, typename AgreeFn>
Status selfTest(const P256PublicKey& sign_public, const P256PublicKey& agree_public, SignFn&& sign, AgreeFn&& agree) {
    constexpr std::string_view kProbe = "ithaca-platform-device-keys-selftest/v1";
    const ByteView             probe(reinterpret_cast<const uint8_t*>(kProbe.data()), kProbe.size());
    const Result<P256Signature> signature = sign(probe);
    if (!signature.ok()) return signature.error();
    if (const Status verified = p256Verify(sign_public, probe, signature.value()); !verified.ok()) {
        return makeError(ErrorCode::Device, "PlatformDeviceKeys: self-test signature does not verify (" + verified.message + ")");
    }
    const Result<P256KeyPair> ephemeral = p256GenerateKeyPair();
    if (!ephemeral.ok()) return ephemeral.error();
    const Result<SecretBytes> ours = agree(ephemeral.value().public_key);
    if (!ours.ok()) return ours.error();
    const Result<SecretBytes> theirs = p256SharedSecret(ephemeral.value().private_key.view(), agree_public);
    if (!theirs.ok()) return theirs.error();
    if (!constantTimeEqual(ours.value().view(), theirs.value().view())) {
        return makeError(ErrorCode::Device, "PlatformDeviceKeys: self-test key agreement mismatch");
    }
    return okStatus();
}

// Pripoji chybu uklidu ke hlavni chybe (nic se nezahazuje).
Error withCleanup(Error failure, const Status& cleanup) {
    if (!cleanup.ok()) failure.message += "; cleanup failed: " + cleanup.message;
    return failure;
}

}  // namespace

struct PlatformDeviceKeys::Impl {
    mutable std::mutex                       mutex;
    Options                                  options;
    std::string                              kind;
    bool                                     created = false;
    bool                                     deleted = false;
    std::string                              fallback_reason;   // proc ne cip (jen pri zalozeni)
    P256PublicKey                            sign_public{};
    P256PublicKey                            agree_public{};
    std::unique_ptr<platform::NativeKeyPair> native;      // klice v cipu
    SecretBytes                              sign_private;   // druh drzeny ulozistem tajemstvi
    SecretBytes                              agree_private;
};

PlatformDeviceKeys::PlatformDeviceKeys(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}
PlatformDeviceKeys::~PlatformDeviceKeys() = default;

Result<std::string> PlatformDeviceKeys::profileIdFromDirectory(std::string_view profile_dir) {
    if (profile_dir.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: profile_dir is empty");
    std::error_code       ec;
    std::filesystem::path path = std::filesystem::weakly_canonical(util::u8path(profile_dir), ec);
    if (ec || path.empty()) {
        ec.clear();
        path = std::filesystem::absolute(util::u8path(profile_dir), ec);
        if (ec) return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: cannot resolve profile_dir: " + ec.message());
    }
    const std::string          text = util::u8str(path.lexically_normal());
    const Result<Sha256Digest> digest = sha256(ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
    if (!digest.ok()) return digest.error();
    // Vlastni hex: crypto_platform nesmi na ap_codec (toHexLower), viz docs/layers.json; io::hashHex
    // umi jen CRC-32 (uint32_t), ne obecne bajty.
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string           out;
    for (const uint8_t byte : digest.value()) {
        out.push_back(kDigits[byte >> 4]);
        out.push_back(kDigits[byte & 0x0F]);
    }
    return out;
}

Result<std::unique_ptr<PlatformDeviceKeys>> PlatformDeviceKeys::open(const Options& options) {
    if (const Status valid = validate(options); !valid.ok()) return valid;
    const Result<Slot> slot = slotOf(options);
    if (!slot.ok()) return slot.error();
    if (const Status dir = io::ensurePrivateDirectory(options.metadata_dir); !dir.ok()) return dir;
    const Result<std::unique_ptr<io::FileLock>> lock = io::FileLock::acquire(slot.value().lock_path);
    if (!lock.ok()) return lock.error();   // Busy: profil prave otevira nebo zaklada jiny proces

    auto impl = std::make_unique<Impl>();
    impl->options = options;
    const char* secret_kind = platform::secretHeldKind();

    // 1. Znacka existuje: jen otevrit, nikdy nezakladat.
    const Result<std::vector<uint8_t>> stored = platform::readPrivateSmallFile(slot.value().marker_path, 4096);
    if (stored.ok()) {
        const Result<Marker> marker = decodeMarker(options, stored.value());
        if (!marker.ok()) return marker.error();
        impl->kind = std::string(marker.value().kind);
        if (secret_kind != nullptr && marker.value().kind == secret_kind) {
            Result<SecretBytes> scalars = platform::loadSecret(scalarSlot(options, slot.value()));
            if (!scalars.ok()) {
                if (scalars.error().code == ErrorCode::NotFound) {
                    return makeError(ErrorCode::Device, impl->kind + ": device keys are missing for an existing key marker");
                }
                return scalars.error();
            }
            if (scalars.value().size() != kScalarsSize) return makeError(ErrorCode::Format, impl->kind + ": stored keys have invalid length");
            Result<P256KeyPair> sign_pair = p256KeyPairFromPrivateKey(scalars.value().view().first(kP256PrivateKeySize));
            Result<P256KeyPair> agree_pair = p256KeyPairFromPrivateKey(scalars.value().view().subspan(kP256PrivateKeySize));
            if (!sign_pair.ok() || !agree_pair.ok()) return makeError(ErrorCode::Format, impl->kind + ": stored keys are invalid");
            impl->sign_public = sign_pair.value().public_key;
            impl->agree_public = agree_pair.value().public_key;
            impl->sign_private = std::move(sign_pair.value().private_key);
            impl->agree_private = std::move(agree_pair.value().private_key);
        } else {
            // Volajici zakazal softwarove klice v souboru: existujici profil linux_file se neotevre ani
            // nesmaze (politika plati i pro stary profil; smazani je vedomy krok volajiciho - deleteKeys).
            if (std::string_view(marker.value().kind) == "linux_file" && !options.allow_software_file) {
                return makeError(ErrorCode::Unsupported,
                                 "linux_file: allow_software_file=false and the profile keeps software keys in a file");
            }
            Result<std::unique_ptr<platform::NativeKeyPair>> native = platform::openNativeAt(marker.value().kind, slot.value().slot_hex, options.metadata_dir);
            if (!native.ok()) {
                // Chybejici klic i nedostupny cip (napr. aplikace bez entitlementu) = Device, ne nova identita.
                if (native.error().code == ErrorCode::NotFound || native.error().code == ErrorCode::Unsupported) {
                    return makeError(ErrorCode::Device, impl->kind + ": device keys unavailable for an existing key marker (" +
                                                            native.error().message + ")");
                }
                return native.error();
            }
            impl->sign_public = native.value()->signingPublicKey();
            impl->agree_public = native.value()->agreementPublicKey();
            impl->native = native.take();
        }
        if (!constantTimeEqual(impl->sign_public, marker.value().sign_public) ||
            !constantTimeEqual(impl->agree_public, marker.value().agree_public)) {
            return makeError(ErrorCode::VerificationFailed, impl->kind + ": stored keys do not match the key marker");
        }
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
    }
    if (stored.error().code != ErrorCode::NotFound) return stored.error();   // prava, poskozeni, I/O: fail-closed

    // 2. Znacka chybi: osirely klic v OS (pad mezi zalozenim a zapisem znacky, smazany profil) se
    //    nepouzije ani neprepise - uklidi ho jen deleteKeys.
    for (const platform::NativeKind& kind : platform::nativeKinds()) {
        const Result<std::unique_ptr<platform::NativeKeyPair>> orphan =
            platform::openNativeAt(kind.name, slot.value().slot_hex, options.metadata_dir);
        if (orphan.ok()) return makeError(ErrorCode::Format, std::string(kind.name) + ": keys exist without a key marker (call deleteKeys)");
        if (orphan.error().code != ErrorCode::NotFound && orphan.error().code != ErrorCode::Unsupported) return orphan.error();
    }
    if (secret_kind != nullptr) {
        const Result<SecretBytes> orphan = platform::loadSecret(scalarSlot(options, slot.value()));
        if (orphan.ok()) return makeError(ErrorCode::Format, std::string(secret_kind) + ": keys exist without a key marker (call deleteKeys)");
        if (orphan.error().code != ErrorCode::NotFound) return orphan.error();
    }
    if (!options.create_if_missing) return makeError(ErrorCode::NotFound, "PlatformDeviceKeys: device keys do not exist");

    // 3. Zalozit: cip (pokud je a smi se), jinak uloziste tajemstvi. Znacka az po samotestu.
    std::string unsupported_reasons;
    for (const platform::NativeKind& kind : platform::nativeKinds()) {
        if (kind.hardware && !options.use_hardware) {
            unsupported_reasons += std::string(kind.name) + ": use_hardware=false; ";
            continue;
        }
        // Souborova zaloha Linuxu (softwarove klice v souboru profilu) jen kdyz ji volajici nezakazal.
        if (std::string_view(kind.name) == "linux_file" && !options.allow_software_file) {
            unsupported_reasons += std::string(kind.name) + ": allow_software_file=false; ";
            continue;
        }
        Result<std::unique_ptr<platform::NativeKeyPair>> native =
            platform::createNativeAt(kind.name, slot.value().slot_hex, options.metadata_dir);
        if (!native.ok()) {
            if (native.error().code != ErrorCode::Unsupported) return native.error();
            unsupported_reasons += native.error().message + "; ";
            continue;   // cip na tomto stroji neni: dalsi druh
        }
        platform::NativeKeyPair& pair = *native.value();
        Status status = selfTest(
            pair.signingPublicKey(), pair.agreementPublicKey(), [&](ByteView message) { return pair.sign(message); },
            [&](const P256PublicKey& peer) { return pair.agree(peer); });
        Result<std::vector<uint8_t>> marker =
            status.ok() ? encodeMarker(options, Marker{kind.name, pair.signingPublicKey(), pair.agreementPublicKey()})
                        : Result<std::vector<uint8_t>>(status);
        if (marker.ok()) status = io::writePrivateFile(slot.value().marker_path, marker.value());
        else status = marker.error();
        if (!status.ok()) return withCleanup(status, platform::deleteNativeAt(kind.name, slot.value().slot_hex, options.metadata_dir));
        impl->kind = kind.name;
        impl->created = true;
        // Napr. Windows bez TPM -> windows_cng: duvod, proc ne TPM, zustane ve stavu objektu.
        impl->fallback_reason = unsupported_reasons.empty() ? std::string() : unsupported_reasons.substr(0, unsupported_reasons.size() - 2);
        impl->sign_public = pair.signingPublicKey();
        impl->agree_public = pair.agreementPublicKey();
        impl->native = native.take();
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
    }
    impl->fallback_reason = unsupported_reasons.empty() ? std::string() : unsupported_reasons.substr(0, unsupported_reasons.size() - 2);
    if (secret_kind == nullptr) {
        return makeError(ErrorCode::Unsupported, "PlatformDeviceKeys: no OS key store available (" + unsupported_reasons + "platform " +
                                                     platform::secretBackendName() + ")");
    }
    Result<P256KeyPair> sign_pair = p256GenerateKeyPair();
    if (!sign_pair.ok()) return sign_pair.error();
    Result<P256KeyPair> agree_pair = p256GenerateKeyPair();
    if (!agree_pair.ok()) return agree_pair.error();
    SecretBytes scalars(kScalarsSize);
    std::memcpy(scalars.data(), sign_pair.value().private_key.data(), kP256PrivateKeySize);
    std::memcpy(scalars.data() + kP256PrivateKeySize, agree_pair.value().private_key.data(), kP256PrivateKeySize);
    const platform::SecretSlot secret_slot = scalarSlot(options, slot.value());
    const Result<bool>         added = platform::storeSecretIfAbsent(secret_slot, scalars.view());
    if (!added.ok()) return added.error();
    if (!added.value()) return makeError(ErrorCode::Busy, std::string(secret_kind) + ": keys were created concurrently");
    // Zkouska noveho klice pro tento druh: skalary jsou softwarove, riziko je v ulozisti. Proto se
    // pred zapisem znacky ulozene skalary nactou zpet a porovnaji.
    const Result<SecretBytes> read_back = platform::loadSecret(secret_slot);
    if (!read_back.ok() || !constantTimeEqual(read_back.value().view(), scalars.view())) {
        const Status failed = read_back.ok() ? makeError(ErrorCode::Device, std::string(secret_kind) + ": stored keys do not read back")
                                          : Status(read_back.error());
        return withCleanup(failed, platform::deleteSecret(secret_slot));
    }
    const Result<std::vector<uint8_t>> marker =
        encodeMarker(options, Marker{secret_kind, sign_pair.value().public_key, agree_pair.value().public_key});
    const Status written = marker.ok() ? io::writePrivateFile(slot.value().marker_path, marker.value()) : Status(marker.error());
    if (!written.ok()) return withCleanup(written, platform::deleteSecret(secret_slot));
    impl->kind = secret_kind;
    impl->created = true;
    impl->sign_public = sign_pair.value().public_key;
    impl->agree_public = agree_pair.value().public_key;
    impl->sign_private = std::move(sign_pair.value().private_key);
    impl->agree_private = std::move(agree_pair.value().private_key);
    return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
}

Status PlatformDeviceKeys::deleteKeys(const Options& options) {
    if (const Status valid = validate(options); !valid.ok()) return valid;
    const Result<Slot> slot = slotOf(options);
    if (!slot.ok()) return slot.error();
    // Stejny zamek jako open(): mazani nesmi bezet soubezne se zakladanim tehoz profilu. Slozku
    // mazani nezaklada - kdyz neni, neni ani znacka a zamek neni kde drzet.
    std::unique_ptr<io::FileLock> lock;
    std::error_code               dir_ec;
    if (std::filesystem::is_directory(util::u8path(options.metadata_dir), dir_ec)) {
        Result<std::unique_ptr<io::FileLock>> acquired = io::FileLock::acquire(slot.value().lock_path);
        if (!acquired.ok()) return acquired.error();
        lock = acquired.take();
    } else if (dir_ec && dir_ec != std::errc::no_such_file_or_directory) {
        return makeError(ErrorCode::Io, "PlatformDeviceKeys: cannot read metadata_dir: " + dir_ec.message());
    }
    Status first = okStatus();
    const auto keep = [&](const Status& status) {
        if (!status.ok() && first.ok()) first = status;
    };
    // Druh ze znacky: Unsupported u cipu, ktery tento proces nevidi, je chyba jen kdyz znacka rika,
    // ze klice jsou prave v nem (jinak by smazani hlasilo uspech a klic v cipu zustal).
    // Poskozena nebo cizi znacka smazani neblokuje (deleteKeys je i cesta z poskozeneho profilu):
    // druh je pak neznamy a Unsupported se nehlasi.
    std::string marker_kind;
    const Result<std::vector<uint8_t>> stored = platform::readPrivateSmallFile(slot.value().marker_path, 4096);
    if (stored.ok()) {
        const Result<Marker> marker = decodeMarker(options, stored.value());
        if (marker.ok()) marker_kind = std::string(marker.value().kind);
    }
    bool keep_marker = false;
    for (const platform::NativeKind& kind : platform::nativeKinds()) {
        const Status status = platform::deleteNativeAt(kind.name, slot.value().slot_hex, options.metadata_dir);
        if (!status.ok() && status.code == ErrorCode::Unsupported && marker_kind != kind.name) continue;
        // Klice druhu ze znacky se smazat nepodarilo: znacka zustane, aby dalsi deleteKeys znovu hlasil
        // chybu (bez ni by druhe volani hlasilo uspech a klic v cipu zustal).
        if (!status.ok() && marker_kind == kind.name) keep_marker = true;
        keep(status);
    }
    if (const char* secret_kind = platform::secretHeldKind(); secret_kind != nullptr) {
        const Status status = platform::deleteSecret(scalarSlot(options, slot.value()));
        if (!status.ok() && marker_kind == secret_kind) keep_marker = true;   // stejne pravidlo jako u cipu
        keep(status);
    }
    if (keep_marker) return first;
    std::error_code ec;
    std::filesystem::remove(util::u8path(slot.value().marker_path), ec);   // neexistujici znacka neni chyba
    if (ec) keep(makeError(ErrorCode::Io, "PlatformDeviceKeys: cannot delete key marker: " + ec.message()));
    return first;
}

Result<P256Signature> PlatformDeviceKeys::sign(ByteView message) {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->deleted) return makeError(ErrorCode::Device, "PlatformDeviceKeys: keys were deleted");
    if (impl_->native != nullptr) return impl_->native->sign(message);
    return p256Sign(impl_->sign_private.view(), message);
}

P256PublicKey PlatformDeviceKeys::signingPublicKey() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->sign_public;
}

Result<SecretBytes> PlatformDeviceKeys::agree(ByteView peer_public_key) {
    const Result<P256PublicKey> peer = p256ParsePublicKey(peer_public_key);
    if (!peer.ok()) return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: invalid peer public key");
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->deleted) return makeError(ErrorCode::Device, "PlatformDeviceKeys: keys were deleted");
    if (impl_->native != nullptr) return impl_->native->agree(peer.value());
    return p256SharedSecret(impl_->agree_private.view(), peer.value());
}

P256PublicKey PlatformDeviceKeys::keyAgreementPublicKey() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->agree_public;
}

Status PlatformDeviceKeys::deleteStoredKeys() {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->native.reset();
    impl_->sign_private = SecretBytes();   // SecretBytes nuluje puvodni pamet
    impl_->agree_private = SecretBytes();
    impl_->deleted = true;
    return deleteKeys(impl_->options);
}

Status PlatformDeviceKeys::rotateStoredKeys() {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->native.reset();
    impl_->sign_private = SecretBytes();
    impl_->agree_private = SecretBytes();
    impl_->deleted = true;
    if (const Status deleted = deleteKeys(impl_->options); !deleted.ok()) return deleted;

    Options create_opts = impl_->options;
    create_opts.create_if_missing = true;
    Result<std::unique_ptr<PlatformDeviceKeys>> fresh = open(create_opts);
    if (!fresh.ok()) return fresh.error();

    Impl& next = *fresh.value()->impl_;
    impl_->kind = std::move(next.kind);
    impl_->created = true;
    impl_->fallback_reason = std::move(next.fallback_reason);
    impl_->sign_public = next.sign_public;
    impl_->agree_public = next.agree_public;
    impl_->sign_private = std::move(next.sign_private);
    impl_->agree_private = std::move(next.agree_private);
    impl_->native = std::move(next.native);
    impl_->deleted = false;
    return okStatus();
}

std::string PlatformDeviceKeys::storeKind() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->kind;
}

bool PlatformDeviceKeys::created() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->created;
}

DeviceKeyStorage PlatformDeviceKeys::storage() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->kind == "macos_secure_enclave") return DeviceKeyStorage::Enclave;
    if (impl_->kind == "windows_tpm") return DeviceKeyStorage::Tpm;
    if (impl_->kind == "macos_keychain") return DeviceKeyStorage::Keychain;
    if (impl_->kind == "linux_keyring") return DeviceKeyStorage::Keyring;
    return DeviceKeyStorage::File;   // windows_cng, linux_file; jine druhy open() nevytvori (kKinds)
}

std::string PlatformDeviceKeys::fallbackReason() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->fallback_reason;
}

const char* deviceKeyStorageName(DeviceKeyStorage storage) noexcept {
    switch (storage) {
        case DeviceKeyStorage::Enclave:  return "enclave";
        case DeviceKeyStorage::Tpm:      return "tpm";
        case DeviceKeyStorage::Keychain: return "keychain";
        case DeviceKeyStorage::File:     return "file";
        case DeviceKeyStorage::Keyring:  return "keyring";
    }
    return "file";
}

}  // namespace ithaca::crypto
