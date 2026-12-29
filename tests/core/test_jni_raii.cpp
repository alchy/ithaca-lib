// @component core-tests
// @purpose   Test core/jni_raii.h s minimalnim mockem JavaVM/JNIEnv (bez zavislosti na Android NDK nebo JDK).
// @depends   core
#include <doctest.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Minimalni mock JNI rozhrani pro overeni RAII na desktopu bez JDK.
#define ITHACA_TEST_MOCK_JNI 1

using jint = int32_t;
using jsize = int32_t;
using jbyte = int8_t;
using jboolean = uint8_t;

inline constexpr jint JNI_OK = 0;
inline constexpr jint JNI_EDETACHED = -2;
inline constexpr jint JNI_VERSION_1_6 = 0x00010006;

struct MockByteArray {
    std::vector<jbyte> data;
};

struct MockString {
    std::string utf8;
    int active_utf_chars = 0;
};

using jbyteArray = MockByteArray*;
using jstring = MockString*;

struct JNIEnv {
    bool pending_exception = false;
    std::vector<MockByteArray*> allocated_arrays;

    ~JNIEnv() {
        for (MockByteArray* a : allocated_arrays) delete a;
    }

    jboolean ExceptionCheck() const noexcept { return pending_exception ? 1 : 0; }
    jsize GetArrayLength(jbyteArray arr) const noexcept { return static_cast<jsize>(arr->data.size()); }
    void GetByteArrayRegion(jbyteArray arr, jsize start, jsize len, jbyte* buf) const noexcept {
        if (len > 0) std::memcpy(buf, arr->data.data() + start, static_cast<size_t>(len));
    }
    void SetByteArrayRegion(jbyteArray arr, jsize start, jsize len, const jbyte* buf) noexcept {
        if (len > 0) std::memcpy(arr->data.data() + start, buf, static_cast<size_t>(len));
    }
    jbyteArray NewByteArray(jsize len) {
        auto* arr = new MockByteArray();
        arr->data.resize(static_cast<size_t>(len), 0);
        allocated_arrays.push_back(arr);
        return arr;
    }
    jsize GetStringLength(jstring s) const noexcept { return static_cast<jsize>(s->utf8.size()); }
    jsize GetStringUTFLength(jstring s) const noexcept { return static_cast<jsize>(s->utf8.size()); }
    void GetStringUTFRegion(jstring s, jsize start, jsize len, char* buf) const noexcept {
        if (len > 0) std::memcpy(buf, s->utf8.data() + start, static_cast<size_t>(len));
    }
    const char* GetStringUTFChars(jstring s, jboolean*) noexcept {
        ++s->active_utf_chars;
        return s->utf8.c_str();
    }
    void ReleaseStringUTFChars(jstring s, const char*) noexcept {
        --s->active_utf_chars;
    }
};

struct JavaVM {
    JNIEnv* env = nullptr;
    bool already_attached = false;
    int attach_count = 0;
    int detach_count = 0;

    jint GetEnv(void** out, jint) noexcept {
        if (already_attached) {
            *out = env;
            return JNI_OK;
        }
        *out = nullptr;
        return JNI_EDETACHED;
    }
    jint AttachCurrentThread(JNIEnv** out, void*) noexcept {
        ++attach_count;
        *out = env;
        return JNI_OK;
    }
    jint DetachCurrentThread() noexcept {
        ++detach_count;
        return JNI_OK;
    }
};

#include <ithaca/core/c_buffer.h>
#include <ithaca/core/jni_raii.h>

using namespace ithaca;

namespace {

int g_free_calls = 0;
void countingBufferFree(ap_buffer* buf) {
    ++g_free_calls;
    releaseCBuffer(buf);
}

}  // namespace

TEST_CASE("jni_raii: JniThreadEnv pripoji a odpoji vlakno jen kdyz bylo odpojene") {
    JNIEnv env;
    JavaVM vm;
    vm.env = &env;

    // Jiz pripojene vlakno: nevola Attach ani Detach.
    vm.already_attached = true;
    {
        core::jni::JniThreadEnv guard(&vm);
        CHECK(guard.get() == &env);
        CHECK(static_cast<bool>(guard));
        CHECK_FALSE(guard.attached());
    }
    CHECK(vm.attach_count == 0);
    CHECK(vm.detach_count == 0);

    // Odpojene vlakno: pripoji a pri zaniku odpoji.
    vm.already_attached = false;
    {
        core::jni::JniThreadEnv guard(&vm);
        CHECK(guard.get() == &env);
        CHECK(guard.attached());
        CHECK(vm.attach_count == 1);
        CHECK(vm.detach_count == 0);
    }
    CHECK(vm.detach_count == 1);
}

TEST_CASE("jni_raii: ScopedCBuffer uvolnuje a podporuje move") {
    g_free_calls = 0;
    {
        core::jni::ScopedCBuffer<ap_buffer, countingBufferFree> b1;
        REQUIRE(fillCBuffer(b1.ptr(), "hello").ok());
        CHECK(b1.size() == 5);

        core::jni::ScopedCBuffer<ap_buffer, countingBufferFree> b2(std::move(b1));
        CHECK(b1.data() == nullptr);
        CHECK(b1.size() == 0);
        CHECK(b2.size() == 5);
    }
    CHECK(g_free_calls == 2);   // oba destruktory, z toho jeden na {NULL, 0}
}

TEST_CASE("jni_raii: ScopedJniSecretBytes, ScopedJniSecretCString, ScopedJniUtfChars a helpery") {
    JNIEnv env;

    // makeJavaByteArray + ScopedJniSecretBytes + wipeJavaByteArray.
    const std::vector<uint8_t> secret = {0xDE, 0xAD, 0xBE, 0xEF, 0x42};
    jbyteArray arr = core::jni::makeJavaByteArray(&env, secret.data(), secret.size());
    REQUIRE(arr != nullptr);
    {
        core::jni::ScopedJniSecretBytes reader(&env, arr);
        REQUIRE(reader.ok());
        CHECK(reader.size() == secret.size());
        CHECK(std::vector<uint8_t>(reader.view().begin(), reader.view().end()) == secret);
    }
    core::jni::wipeJavaByteArray(&env, arr);
    for (jbyte b : arr->data) CHECK(b == 0);

    // utf8ToJavaByteArray.
    jbyteArray utf_arr = core::jni::utf8ToJavaByteArray(&env, "ahoj");
    REQUIRE(utf_arr != nullptr);
    CHECK(utf_arr->data.size() == 4);

    // ScopedJniSecretCString a ScopedJniUtfChars.
    MockString str{"tajne-heslo"};
    {
        core::jni::ScopedJniSecretCString pwd(&env, &str);
        REQUIRE(pwd.ok());
        CHECK(pwd.view() == "tajne-heslo");
        CHECK(std::strcmp(pwd.c_str(), "tajne-heslo") == 0);
    }
    {
        core::jni::ScopedJniUtfChars utf(&env, &str);
        REQUIRE(utf.ok());
        CHECK(utf.view() == "tajne-heslo");
        CHECK(str.active_utf_chars == 1);
    }
    CHECK(str.active_utf_chars == 0);
}
