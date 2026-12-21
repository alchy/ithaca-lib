// @component crypto_platform
// @purpose   SecretService nad libsecret-1 (Secret Service API pres D-Bus relace): binarni tajemstvi ve vychozi kolekci, rozliseni "trezor neni" (Unsupported) od "trezor odmitl" (Device).
// @depends   core, crypto
// @thread    any (volani libsecret serializuje vlastni zamek)
//
// Doplnek add/linux-keys; preklada se jen na Linuxu, kdyz CMake najde libsecret-1. Bez sbernice D-Bus
// relace (server bez grafiky, typicky SSH bez systemd --user) se libsecret vubec nevola, aby se nespoustel
// dbus-launch: vraci se rovnou Unsupported. Zadne dotazy na odemceni: zamcena vychozi kolekce = Device.
// Tajemstvi jde do libsecret jen jako SecretValue (libsecret ho drzi v zabezpecene pameti a pri uvolneni
// maze); texty chyb nesou jen zpravu GError, nikdy obsah.
#include "secret_service.h"

#include <libsecret/secret.h>

#include <cstdlib>
#include <mutex>
#include <string>

#include <sys/stat.h>

namespace ithaca::crypto::platform {

namespace {

const SecretSchema* schema() {
    static const SecretSchema kSchema = [] {
        SecretSchema value{};
        value.name = "org.ithaca.CryptoPlatform";
        value.flags = SECRET_SCHEMA_NONE;
        value.attributes[0] = {"ithaca-kind", SECRET_SCHEMA_ATTRIBUTE_STRING};
        value.attributes[1] = {"ithaca-slot", SECRET_SCHEMA_ATTRIBUTE_STRING};
        value.attributes[2] = {"ithaca-item", SECRET_SCHEMA_ATTRIBUTE_STRING};
        value.attributes[3] = {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING};
        return value;
    }();
    return &kSchema;
}

std::mutex& libsecretMutex() {
    static std::mutex mutex;
    return mutex;
}

// Je sbernice D-Bus relace? Bez ni by libsecret zkousel dbus-launch (X11 autolaunch).
bool sessionBusPresent() {
    const char* address = std::getenv("DBUS_SESSION_BUS_ADDRESS");
    if (address != nullptr && *address != '\0') return true;
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    if (runtime == nullptr || *runtime == '\0') return false;
    const std::string socket = std::string(runtime) + "/bus";
    struct stat       info {};
    return ::stat(socket.c_str(), &info) == 0 && S_ISSOCK(info.st_mode);
}

// Chyba "sluzba na sbernici neni" (nikdo ji neposkytuje, aktivace selhala, sbernice neni).
bool serviceMissing(const GError* error) {
    if (error == nullptr) return false;
    if (error->domain == G_DBUS_ERROR) {
        switch (error->code) {
            case G_DBUS_ERROR_SERVICE_UNKNOWN:
            case G_DBUS_ERROR_NAME_HAS_NO_OWNER:
            case G_DBUS_ERROR_NO_SERVER:
            case G_DBUS_ERROR_SPAWN_SERVICE_NOT_FOUND:
            case G_DBUS_ERROR_SPAWN_SERVICE_INVALID:
            case G_DBUS_ERROR_SPAWN_EXEC_FAILED:
            case G_DBUS_ERROR_SPAWN_CHILD_EXITED:
            case G_DBUS_ERROR_SPAWN_FAILED:
                return true;
            default:
                return false;
        }
    }
    return false;
}

// GError -> chyba (Unsupported / Device); GError se uvolni.
Error fromGError(GError* error, const char* what) {
    const ErrorCode   code = serviceMissing(error) ? ErrorCode::Unsupported : ErrorCode::Device;
    const std::string text = error != nullptr && error->message != nullptr ? error->message : "unknown error";
    if (error != nullptr) g_error_free(error);
    const char* prefix = code == ErrorCode::Unsupported ? "linux_keyring: Secret Service unavailable (" : "linux_keyring: ";
    return makeError(code, std::string(prefix) + what + ": " + text + (code == ErrorCode::Unsupported ? ")" : ""));
}

Error noBus() {
    return makeError(ErrorCode::Unsupported, "linux_keyring: Secret Service unavailable (no D-Bus session bus)");
}

// Atributy jako GHashTable; klice a hodnoty patri volajicimu (`attributes` musi zit dele nez tabulka).
GHashTable* attributeTable(const SecretAttributes& attributes) {
    GHashTable* table = g_hash_table_new(g_str_hash, g_str_equal);
    for (const SecretAttribute& attribute : attributes) {
        g_hash_table_insert(table, const_cast<char*>(attribute.name.c_str()), const_cast<char*>(attribute.value.c_str()));
    }
    return table;
}

class LibsecretService final : public SecretService {
public:
    Status probe() override {
        if (!sessionBusPresent()) return noBus();
        const std::lock_guard<std::mutex> lock(libsecretMutex());
        GError*          error = nullptr;
        ::SecretService* service = secret_service_get_sync(SECRET_SERVICE_NONE, nullptr, &error);
        if (service == nullptr) {
            Error failed = fromGError(error, "connect");
            failed.code = ErrorCode::Unsupported;   // bez spojeni se sluzbou trezor pro nas neni
            return failed;
        }
        SecretCollection* collection =
            secret_collection_for_alias_sync(service, SECRET_COLLECTION_DEFAULT, SECRET_COLLECTION_NONE, nullptr, &error);
        g_object_unref(service);
        if (error != nullptr) return fromGError(error, "read default collection");
        if (collection == nullptr) {
            return makeError(ErrorCode::Unsupported, "linux_keyring: Secret Service unavailable (no default collection)");
        }
        const bool locked = secret_collection_get_locked(collection) != FALSE;
        g_object_unref(collection);
        if (locked) return makeError(ErrorCode::Device, "linux_keyring: default collection is locked (unlock the keyring)");
        return okStatus();
    }

    Status store(const SecretAttributes& attributes, std::string_view label, ByteView secret) override {
        if (!sessionBusPresent()) return noBus();
        const std::lock_guard<std::mutex> lock(libsecretMutex());
        const std::string                 label_text(label);
        GHashTable*                       table = attributeTable(attributes);
        SecretValue* value = secret_value_new(reinterpret_cast<const gchar*>(secret.data()), static_cast<gssize>(secret.size()),
                                              "application/octet-stream");
        GError*        error = nullptr;
        const gboolean stored = secret_password_storev_binary_sync(schema(), table, SECRET_COLLECTION_DEFAULT, label_text.c_str(),
                                                                   value, nullptr, &error);
        secret_value_unref(value);
        g_hash_table_unref(table);
        if (!stored) return fromGError(error, "store");
        return okStatus();
    }

    Result<SecretBytes> lookup(const SecretAttributes& attributes) override {
        if (!sessionBusPresent()) return noBus();
        const std::lock_guard<std::mutex> lock(libsecretMutex());
        GHashTable*  table = attributeTable(attributes);
        GError*      error = nullptr;
        SecretValue* value = secret_password_lookupv_binary_sync(schema(), table, nullptr, &error);
        g_hash_table_unref(table);
        if (error != nullptr) {
            if (value != nullptr) secret_value_unref(value);
            return fromGError(error, "lookup");
        }
        if (value == nullptr) return makeError(ErrorCode::NotFound, "linux_keyring: no such item");
        gsize          length = 0;
        const gchar*   data = secret_value_get(value, &length);
        SecretBytes    out(ByteView(reinterpret_cast<const uint8_t*>(data), length));
        secret_value_unref(value);   // libsecret pamet hodnoty vymaze sam
        return out;
    }

    Status clear(const SecretAttributes& attributes) override {
        if (!sessionBusPresent()) return noBus();
        const std::lock_guard<std::mutex> lock(libsecretMutex());
        GHashTable* table = attributeTable(attributes);
        GError*     error = nullptr;
        secret_password_clearv_sync(schema(), table, nullptr, &error);   // FALSE bez chyby = nic nenalezeno
        g_hash_table_unref(table);
        if (error != nullptr) return fromGError(error, "clear");
        return okStatus();
    }
};

}  // namespace

std::shared_ptr<SecretService> systemSecretService() { return std::make_shared<LibsecretService>(); }

const char* secretServiceImplementationName() noexcept { return "libsecret"; }

}  // namespace ithaca::crypto::platform
