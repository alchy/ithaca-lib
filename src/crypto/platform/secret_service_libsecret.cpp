// @component crypto_platform
// @purpose   SecretService nad libsecret-1 (Secret Service API pres D-Bus relace): binarni tajemstvi ve vychozi kolekci, rozliseni "trezor neni" (Unsupported) od "trezor odmitl" (Device).
// @depends   -
// @thread    any (volani libsecret serializuje vlastni zamek)
//
// Doplnek add/linux-keys; preklada se jen na Linuxu, kdyz CMake najde libsecret-1. Bez sbernice D-Bus
// relace (server bez grafiky, typicky SSH bez systemd --user) se libsecret vubec nevola, aby se nespoustel
// dbus-launch: vraci se rovnou Unsupported. Zadne dotazy na odemceni: zamcena vychozi kolekce nebo
// zamcena polozka = Device. Proto nizkourovnove API (hledani bez SECRET_SEARCH_UNLOCK, zalozeni polozky
// v overene odemcene kolekci) misto secret_password_*, ktere umi otevrit dialog a cekat na uzivatele.
// Zbytkove okno: kolekce se zamkne mezi kontrolou a zalozenim polozky - pak dialog muze vzniknout.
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
                return true;
            default:
                // Timeout, odepreny pristup, spadly demon (SPAWN_*): trezor je nainstalovany, jen ted
                // nefunguje - Device, nikdy tichy prechod na soubor.
                return false;
        }
    }
    if (error->domain == G_IO_ERROR) {
        // Socket sbernice existuje, ale nikdo na nem neposloucha (stara relace).
        return error->code == G_IO_ERROR_CONNECTION_REFUSED || error->code == G_IO_ERROR_NOT_FOUND;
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
        if (service == nullptr) return fromGError(error, "connect");   // Unsupported jen kdyz sluzba neni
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
        Result<::SecretService*>          service = connect();
        if (!service.ok()) return service.error();
        GError*           error = nullptr;
        SecretCollection* collection = secret_collection_for_alias_sync(service.value(), SECRET_COLLECTION_DEFAULT,
                                                                        SECRET_COLLECTION_NONE, nullptr, &error);
        g_object_unref(service.value());
        if (error != nullptr) return fromGError(error, "read default collection");
        if (collection == nullptr) {
            return makeError(ErrorCode::Unsupported, "linux_keyring: Secret Service unavailable (no default collection)");
        }
        if (secret_collection_get_locked(collection) != FALSE) {
            g_object_unref(collection);
            return makeError(ErrorCode::Device, "linux_keyring: default collection is locked (unlock the keyring)");
        }
        const std::string label_text(label);
        GHashTable*       table = attributeTable(attributes);
        SecretValue* value = secret_value_new(reinterpret_cast<const gchar*>(secret.data()), static_cast<gssize>(secret.size()),
                                              "application/octet-stream");
        SecretItem* item = secret_item_create_sync(collection, schema(), table, label_text.c_str(), value,
                                                   SECRET_ITEM_CREATE_REPLACE, nullptr, &error);
        secret_value_unref(value);
        g_hash_table_unref(table);
        g_object_unref(collection);
        if (item == nullptr) return fromGError(error, "store");
        g_object_unref(item);
        return okStatus();
    }

    Result<SecretBytes> lookup(const SecretAttributes& attributes) override {
        if (!sessionBusPresent()) return noBus();
        const std::lock_guard<std::mutex> lock(libsecretMutex());
        Result<GList*> found = search(attributes, true);
        if (!found.ok()) return found.error();
        Result<SecretBytes> out = makeError(ErrorCode::NotFound, "linux_keyring: no such item");
        for (GList* entry = found.value(); entry != nullptr; entry = entry->next) {
            SecretItem* item = SECRET_ITEM(entry->data);
            if (secret_item_get_locked(item) != FALSE) {
                // Zamcena polozka (i v jine nez vychozi kolekci): nikdy NotFound, nikdy dialog.
                out = makeError(ErrorCode::Device, "linux_keyring: the item is locked (unlock the keyring)");
                break;
            }
            if (out.ok()) continue;   // prvni odemcena polozka uz nactena; zbyle se jen kontroluji na zamek
            SecretValue* value = secret_item_get_secret(item);
            if (value == nullptr) {
                out = makeError(ErrorCode::Device, "linux_keyring: the item secret could not be loaded");
                break;
            }
            gsize        length = 0;
            const gchar* data = secret_value_get(value, &length);
            out = SecretBytes(ByteView(reinterpret_cast<const uint8_t*>(data), length));
            secret_value_unref(value);   // libsecret pamet hodnoty vymaze sam
        }
        g_list_free_full(found.value(), g_object_unref);
        return out;
    }

    Status clear(const SecretAttributes& attributes) override {
        if (!sessionBusPresent()) return noBus();
        const std::lock_guard<std::mutex> lock(libsecretMutex());
        Result<GList*> found = search(attributes, false);
        if (!found.ok()) return found.error();
        Status result = okStatus();
        for (GList* entry = found.value(); entry != nullptr && result.ok(); entry = entry->next) {
            if (secret_item_get_locked(SECRET_ITEM(entry->data)) != FALSE) {
                result = makeError(ErrorCode::Device, "linux_keyring: cannot delete a locked item (unlock the keyring)");
            }
        }
        for (GList* entry = found.value(); entry != nullptr && result.ok(); entry = entry->next) {
            GError* error = nullptr;
            if (!secret_item_delete_sync(SECRET_ITEM(entry->data), nullptr, &error)) result = fromGError(error, "clear");
        }
        g_list_free_full(found.value(), g_object_unref);
        return result;
    }

private:
    // Spojeni se sluzbou (bez nacteni kolekci). Chyba: Unsupported (sluzba neni), Device.
    static Result<::SecretService*> connect() {
        GError*          error = nullptr;
        ::SecretService* service = secret_service_get_sync(SECRET_SERVICE_NONE, nullptr, &error);
        if (service == nullptr) return fromGError(error, "connect");
        return service;
    }

    // Vsechny polozky schematu s atributy, vcetne zamcenych, BEZ odemykani (zadny dialog). Seznam patri
    // volajicimu (g_list_free_full + g_object_unref).
    static Result<GList*> search(const SecretAttributes& attributes, bool load_secrets) {
        Result<::SecretService*> service = connect();
        if (!service.ok()) return service.error();
        GHashTable* table = attributeTable(attributes);
        GError*     error = nullptr;
        const auto  flags = static_cast<SecretSearchFlags>(SECRET_SEARCH_ALL | (load_secrets ? SECRET_SEARCH_LOAD_SECRETS : 0));
        GList*      items = secret_service_search_sync(service.value(), schema(), table, flags, nullptr, &error);
        g_hash_table_unref(table);
        g_object_unref(service.value());
        if (error != nullptr) {
            g_list_free_full(items, g_object_unref);
            return fromGError(error, "search");
        }
        return items;
    }
};

}  // namespace

std::shared_ptr<SecretService> systemSecretService() { return std::make_shared<LibsecretService>(); }

const char* secretServiceImplementationName() noexcept { return "libsecret"; }

}  // namespace ithaca::crypto::platform
