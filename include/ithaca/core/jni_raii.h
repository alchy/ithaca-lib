// @component core
// @purpose   Podminene hlavickove RAII obaly pro JNI (Android i desktop JDK): pripojeni vlakna, ScopedCBuffer, citlive byte[] a jstring s nulovanim pameti.
// @depends   -
// @thread    any
//
// Hlavicka je chranena podminkou dostupnosti <jni.h>: na desktopovych sestavenich bez JDK se
// ciste prelozi prazdna (nedefinuje ITHACA_HAS_JNI), pokud volajici vyslovne nedefinuje
// ITHACA_REQUIRE_JNI. Pro unit testy bez Android NDK lze pred vlozenim teto hlavicky definovat
// ITHACA_TEST_MOCK_JNI a dodat minimalni mock JavaVM / JNIEnv.
#pragma once

#if defined(__ANDROID__) || defined(ITHACA_WITH_JNI) || defined(ITHACA_TEST_MOCK_JNI) || \
    (defined(__has_include) && __has_include(<jni.h>))
#  if !defined(ITHACA_TEST_MOCK_JNI)
#    include <jni.h>
#  endif
#  define ITHACA_HAS_JNI 1
#endif

#if !defined(ITHACA_HAS_JNI) && defined(ITHACA_REQUIRE_JNI)
#  error "ithaca/core/jni_raii.h requires <jni.h> (Android NDK or JDK include path)"
#endif

#ifdef ITHACA_HAS_JNI

#include <ithaca/core/c_abi_guard.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::core::jni {

namespace detail {

// Sjednoceni signatury JavaVM::AttachCurrentThread mezi Android NDK (JNIEnv**) a desktop JDK (void**).
inline jint attachCurrentThread(JavaVM* vm, jint (JavaVM::*fn)(JNIEnv**, void*), JNIEnv** out) noexcept {
    return (vm->*fn)(out, nullptr);
}

inline jint attachCurrentThread(JavaVM* vm, jint (JavaVM::*fn)(void**, void*), JNIEnv** out) noexcept {
    void* raw = nullptr;
    const jint rc = (vm->*fn)(&raw, nullptr);
    if (rc == JNI_OK) *out = static_cast<JNIEnv*>(raw);
    return rc;
}

}  // namespace detail

// RAII ziskani JNIEnv pro aktualni vlakno: pokud vlakno jeste neni pripojeno k JVM, pripoji ho
// a pri zaniku objektu ho opet odpoji (DetachCurrentThread). Vlakno: libovolne.
class JniThreadEnv {
public:
    explicit JniThreadEnv(JavaVM* vm) noexcept : vm_(vm) {
        if (vm_ == nullptr) return;
        void* raw = nullptr;
        const jint status = vm_->GetEnv(&raw, JNI_VERSION_1_6);
        if (status == JNI_OK) {
            env_ = static_cast<JNIEnv*>(raw);
        } else if (status == JNI_EDETACHED) {
            JNIEnv* attached_env = nullptr;
            if (detail::attachCurrentThread(vm_, &JavaVM::AttachCurrentThread, &attached_env) == JNI_OK) {
                env_ = attached_env;
                attached_ = true;
            }
        }
    }

    ~JniThreadEnv() {
        if (attached_ && vm_ != nullptr) {
            vm_->DetachCurrentThread();
        }
    }

    JniThreadEnv(const JniThreadEnv&) = delete;
    JniThreadEnv& operator=(const JniThreadEnv&) = delete;
    JniThreadEnv(JniThreadEnv&&) = delete;
    JniThreadEnv& operator=(JniThreadEnv&&) = delete;

    JNIEnv* get() const noexcept { return env_; }
    bool    attached() const noexcept { return attached_; }
    explicit operator bool() const noexcept { return env_ != nullptr; }

private:
    JavaVM* vm_ = nullptr;
    JNIEnv* env_ = nullptr;
    bool    attached_ = false;
};

// RAII obal nad C ABI bufferem (napr. ap_buffer) s jeho vlastni uvolnovaci funkci (*_buffer_free).
template <typename BufferT, void (*FreeFn)(BufferT*)>
class ScopedCBuffer {
public:
    ScopedCBuffer() noexcept = default;
    ~ScopedCBuffer() { FreeFn(&buf_); }

    ScopedCBuffer(const ScopedCBuffer&) = delete;
    ScopedCBuffer& operator=(const ScopedCBuffer&) = delete;

    ScopedCBuffer(ScopedCBuffer&& other) noexcept : buf_(other.buf_) {
        other.buf_ = BufferT{};
    }

    ScopedCBuffer& operator=(ScopedCBuffer&& other) noexcept {
        if (this != &other) {
            FreeFn(&buf_);
            buf_ = other.buf_;
            other.buf_ = BufferT{};
        }
        return *this;
    }

    BufferT*       ptr() noexcept { return &buf_; }
    const BufferT* ptr() const noexcept { return &buf_; }
    BufferT&       get() noexcept { return buf_; }
    const BufferT& get() const noexcept { return buf_; }
    const uint8_t* data() const noexcept { return buf_.data; }
    size_t         size() const noexcept { return buf_.size; }

private:
    BufferT buf_{};
};

// RAII ctecka tajnych bajtu z Java `byte[]`: zkopiruje data pres GetByteArrayRegion (nepinuje GC)
// a v destruktoru vzdy bezpecne vynuluje C++ kopii (wipeMemory).
class ScopedJniSecretBytes {
public:
    ScopedJniSecretBytes(JNIEnv* env, jbyteArray array) noexcept {
        if (env == nullptr || array == nullptr) return;
        const jsize len = env->GetArrayLength(array);
        if (env->ExceptionCheck() || len < 0) return;
        try {
            bytes_.resize(static_cast<size_t>(len));
            if (len > 0) {
                env->GetByteArrayRegion(array, 0, len, reinterpret_cast<jbyte*>(bytes_.data()));
                if (env->ExceptionCheck()) {
                    wipeMemory(bytes_.data(), bytes_.size());
                    bytes_.clear();
                    return;
                }
            }
            ok_ = true;
        } catch (...) {
            wipeMemory(bytes_.data(), bytes_.size());
            bytes_.clear();
            ok_ = false;
        }
    }

    ~ScopedJniSecretBytes() {
        wipeMemory(bytes_.data(), bytes_.size());
    }

    ScopedJniSecretBytes(const ScopedJniSecretBytes&) = delete;
    ScopedJniSecretBytes& operator=(const ScopedJniSecretBytes&) = delete;
    ScopedJniSecretBytes(ScopedJniSecretBytes&&) = delete;
    ScopedJniSecretBytes& operator=(ScopedJniSecretBytes&&) = delete;

    const uint8_t*           data() const noexcept { return bytes_.data(); }
    size_t                   size() const noexcept { return bytes_.size(); }
    bool                     empty() const noexcept { return bytes_.empty(); }
    std::span<const uint8_t> view() const noexcept { return bytes_; }
    bool                     ok() const noexcept { return ok_; }
    explicit operator bool() const noexcept { return ok_; }

private:
    std::vector<uint8_t> bytes_;
    bool                 ok_ = false;
};

// RAII ctecka tajneho retezce (hesla) z Java `String` pres GetStringUTFRegion
// (nevytvari nekontrolovatelnou kopii v JVM) s bezpecnym nulovanim v destruktoru.
// Poznamka: JNI GetStringUTFRegion koduje v Modified UTF-8 (U+0000 a znaky mimo BMP > U+FFFF);
// pro hesla obsahujici non-BMP znaky (emoji) predavana do striktniho RFC 3629 UTF-8 / NFC
// prevedte v Jave String na UTF-8 `byte[]` a pouzijte ScopedJniSecretBytes + wipeJavaByteArray.
class ScopedJniSecretCString {
public:
    ScopedJniSecretCString(JNIEnv* env, jstring str) noexcept {
        if (env == nullptr || str == nullptr) return;
        const jsize utf16_len = env->GetStringLength(str);
        if (env->ExceptionCheck() || utf16_len < 0) return;
        const jsize utf8_len = env->GetStringUTFLength(str);
        if (env->ExceptionCheck() || utf8_len < 0) return;
        try {
            value_.resize(static_cast<size_t>(utf8_len), '\0');
            if (utf16_len > 0) {
                env->GetStringUTFRegion(str, 0, utf16_len, value_.data());
                if (env->ExceptionCheck()) {
                    wipeString(value_);
                    return;
                }
            }
            ok_ = true;
        } catch (...) {
            wipeString(value_);
            ok_ = false;
        }
    }

    ~ScopedJniSecretCString() { wipeString(value_); }

    ScopedJniSecretCString(const ScopedJniSecretCString&) = delete;
    ScopedJniSecretCString& operator=(const ScopedJniSecretCString&) = delete;
    ScopedJniSecretCString(ScopedJniSecretCString&&) = delete;
    ScopedJniSecretCString& operator=(ScopedJniSecretCString&&) = delete;

    const char*      c_str() const noexcept { return value_.c_str(); }
    std::string_view view() const noexcept { return value_; }
    size_t           size() const noexcept { return value_.size(); }
    bool             empty() const noexcept { return value_.empty(); }
    bool             ok() const noexcept { return ok_; }
    explicit operator bool() const noexcept { return ok_; }

private:
    std::string value_;
    bool        ok_ = false;
};

// RAII obal nad GetStringUTFChars / ReleaseStringUTFChars pro netajne retezce.
class ScopedJniUtfChars {
public:
    ScopedJniUtfChars(JNIEnv* env, jstring str) noexcept : env_(env), str_(str) {
        if (env_ != nullptr && str_ != nullptr) {
            chars_ = env_->GetStringUTFChars(str_, nullptr);
            if (env_->ExceptionCheck()) {
                chars_ = nullptr;
            }
        }
    }

    ~ScopedJniUtfChars() {
        if (env_ != nullptr && str_ != nullptr && chars_ != nullptr) {
            env_->ReleaseStringUTFChars(str_, chars_);
        }
    }

    ScopedJniUtfChars(const ScopedJniUtfChars&) = delete;
    ScopedJniUtfChars& operator=(const ScopedJniUtfChars&) = delete;
    ScopedJniUtfChars(ScopedJniUtfChars&&) = delete;
    ScopedJniUtfChars& operator=(ScopedJniUtfChars&&) = delete;

    const char*      c_str() const noexcept { return chars_; }
    std::string_view view() const noexcept { return chars_ != nullptr ? std::string_view(chars_) : std::string_view{}; }
    bool             ok() const noexcept { return chars_ != nullptr; }
    explicit operator bool() const noexcept { return chars_ != nullptr; }

private:
    JNIEnv*     env_ = nullptr;
    jstring     str_ = nullptr;
    const char* chars_ = nullptr;
};

// Prepise cely obsah Java `byte[]` nulami po blocich (bez heap alokace).
inline void wipeJavaByteArray(JNIEnv* env, jbyteArray array) noexcept {
    if (env == nullptr || array == nullptr) return;
    const jsize len = env->GetArrayLength(array);
    if (env->ExceptionCheck() || len <= 0) return;
    jbyte zeros[256] = {};
    jsize offset = 0;
    while (offset < len) {
        const jsize chunk = (len - offset) < 256 ? (len - offset) : 256;
        env->SetByteArrayRegion(array, offset, chunk, zeros);
        if (env->ExceptionCheck()) return;
        offset += chunk;
    }
}

// Vytvori nove Java `byte[]` se zkopirovanymi bajty (nullptr pri chybe nebo preteceni jsize).
inline jbyteArray makeJavaByteArray(JNIEnv* env, const uint8_t* data, size_t size) noexcept {
    if (env == nullptr) return nullptr;
    if (data == nullptr && size != 0) return nullptr;
    if (size > static_cast<size_t>(std::numeric_limits<jsize>::max())) return nullptr;
    const jsize jlen = static_cast<jsize>(size);
    jbyteArray out = env->NewByteArray(jlen);
    if (out == nullptr || env->ExceptionCheck()) return nullptr;
    if (jlen > 0) {
        env->SetByteArrayRegion(out, 0, jlen, reinterpret_cast<const jbyte*>(data));
        if (env->ExceptionCheck()) return nullptr;
    }
    return out;
}

// Prevede UTF-8 retezec na Java `byte[]` (bez koncove nuly).
inline jbyteArray utf8ToJavaByteArray(JNIEnv* env, std::string_view text) noexcept {
    return makeJavaByteArray(env, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

}  // namespace ithaca::core::jni

#endif  // ITHACA_HAS_JNI
