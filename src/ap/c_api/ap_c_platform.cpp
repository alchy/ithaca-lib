// @component ap_c
// @purpose   C API doplnku S19 body 17-20: tajemstvi a klice zarizeni v ulozisti OS, soukroma slozka a rozbor / dotaz pinu relay z DNS TXT.
// @depends   io, crypto_platform, ap_connection
// @thread    any
//
// Tenka vrstva nad crypto::PlatformSecretStore, crypto::PlatformDeviceKeys, io::ensurePrivateDirectory
// a ap::connection (dns_pin.h). Tajemstvi jdou jen do ap_buffer (ap_buffer_free je vynuluje), nikdy do
// textu chyby. ap_device_keys_open_platform je v ap_c.cpp (potrebuje strukturu ap_device_keys).
#include <ithaca/ap/ap_c.h>

#include "c_api_support.h"
#include "json_values.h"

#include <ithaca/ap/connection/dns_pin.h>
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>

using namespace ithaca;
using namespace ithaca::ap;
using c_api::Json;

namespace {

Error invalid(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

Result<std::string> textArgument(const char* value, const char* name) {
    if (value == nullptr) return makeError(ErrorCode::InvalidArgument, std::string(name) + " is NULL");
    return std::string(value);
}

Json lookupJson(const connection::DnsPinLookup& lookup) {
    const bool found = lookup.status == connection::DnsPinStatus::Found;
    return Json{{"status", connection::dnsPinStatusName(lookup.status)},
                {"fqdn", lookup.fqdn},
                {"service_key", found ? Json(c_api::hexOf(lookup.service_key)) : Json(nullptr)},
                {"fingerprint", found ? Json(c_api::hexOf(lookup.fingerprint)) : Json(nullptr)},
                {"dnssec_authenticated", lookup.dnssec_authenticated},
                {"source", lookup.source},
                {"detail", lookup.detail}};
}

}  // namespace

namespace ithaca::ap::c_api {

Result<PlatformKeysOpened> openPlatformDeviceKeys(const std::string& service, std::string account,
                                                  const std::string& metadata_dir, bool create, bool use_hardware) {
    return openPlatformDeviceKeys(service, std::move(account), metadata_dir, create, use_hardware, true);
}

Result<PlatformKeysOpened> openPlatformDeviceKeys(const std::string& service, std::string account,
                                                  const std::string& metadata_dir, bool create, bool use_hardware,
                                                  bool allow_software_file) {
    if (account.empty()) {
        Result<std::string> derived = crypto::PlatformDeviceKeys::profileIdFromDirectory(metadata_dir);
        if (!derived.ok()) return derived.error();
        account = derived.take();
    }
    crypto::PlatformDeviceKeys::Options options;
    options.service_name = service;
    options.account_or_profile_id = std::move(account);
    options.metadata_dir = metadata_dir;
    options.create_if_missing = create;
    options.use_hardware = use_hardware;
    options.allow_software_file = allow_software_file;
    Result<std::unique_ptr<crypto::PlatformDeviceKeys>> opened = crypto::PlatformDeviceKeys::open(options);
    if (!opened.ok()) return opened.error();
    PlatformKeysOpened out;
    out.store_kind = opened.value()->storeKind();
    out.storage = crypto::deviceKeyStorageName(opened.value()->storage());
    out.fallback_reason = opened.value()->fallbackReason();
    out.created = opened.value()->created();
    out.keys = std::shared_ptr<crypto::DeviceKeys>(opened.take().release());
    return out;
}

}  // namespace ithaca::ap::c_api

extern "C" {

const char* ap_platform_secret_backend(void) { return crypto::PlatformSecretStore::backendName(); }

int32_t ap_platform_secret_load_or_create(const char* service, const char* account, const char* metadata_dir, size_t size,
                                          ap_buffer* out_secret) {
    c_api::resetBuffer(out_secret);
    return c_api::guardedCall([&]() -> Status {
        if (out_secret == nullptr) return invalid("out_secret is NULL");
        if (service == nullptr || account == nullptr || metadata_dir == nullptr)
            return invalid("service, account and metadata_dir are required");
        const Result<crypto::SecretBytes> secret = crypto::PlatformSecretStore::loadOrCreateSecret(
            service, account, metadata_dir, size == 0 ? crypto::kDefaultPlatformSecretSize : size);
        if (!secret.ok()) return secret.error();
        return c_api::giveBytes(out_secret, secret.value().view());
    });
}

int32_t ap_platform_secret_store(const char* service, const char* account, const char* metadata_dir, const uint8_t* secret,
                                 size_t size) {
    return c_api::guardedCall([&]() -> Status {
        if (service == nullptr || account == nullptr || metadata_dir == nullptr)
            return invalid("service, account and metadata_dir are required");
        const Result<crypto::ByteView> bytes = c_api::viewOf(secret, size);
        if (!bytes.ok()) return bytes.error();
        return crypto::PlatformSecretStore::storeSecret(service, account, metadata_dir, bytes.value());
    });
}

int32_t ap_platform_secret_load(const char* service, const char* account, const char* metadata_dir, ap_buffer* out_secret) {
    c_api::resetBuffer(out_secret);
    return c_api::guardedCall([&]() -> Status {
        if (out_secret == nullptr) return invalid("out_secret is NULL");
        if (service == nullptr || account == nullptr || metadata_dir == nullptr)
            return invalid("service, account and metadata_dir are required");
        const Result<crypto::SecretBytes> secret = crypto::PlatformSecretStore::loadSecret(service, account, metadata_dir);
        if (!secret.ok()) return secret.error();
        return c_api::giveBytes(out_secret, secret.value().view());
    });
}

int32_t ap_platform_secret_delete(const char* service, const char* account, const char* metadata_dir) {
    return c_api::guardedCall([&]() -> Status {
        if (service == nullptr || account == nullptr || metadata_dir == nullptr)
            return invalid("service, account and metadata_dir are required");
        return crypto::PlatformSecretStore::deleteSecret(service, account, metadata_dir);
    });
}

int32_t ap_ensure_private_directory(const char* path) {
    return c_api::guardedCall([&]() -> Status {
        const Result<std::string> text = textArgument(path, "path");
        if (!text.ok()) return text.error();
        return io::ensurePrivateDirectory(text.value());
    });
}

int32_t ap_is_private_directory(const char* path, int32_t* out_private) {
    if (out_private != nullptr) *out_private = 0;
    return c_api::guardedCall([&]() -> Status {
        if (out_private == nullptr) return invalid("out_private is NULL");
        const Result<std::string> text = textArgument(path, "path");
        if (!text.ok()) return text.error();
        const Result<bool> is_private = io::isPrivateDirectory(text.value());
        if (!is_private.ok()) return is_private.error();
        *out_private = is_private.value() ? 1 : 0;
        return okStatus();
    });
}

int32_t ap_dns_pin_parse_txt(const char* txt_data, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return c_api::guardedCall([&]() -> Status {
        if (out_json == nullptr) return invalid("out_json is NULL");
        const Result<std::string> text = textArgument(txt_data, "txt_data");
        if (!text.ok()) return text.error();
        const Result<std::optional<connection::DnsTxtPinRecord>> parsed = connection::parseDnsTxtPinRecord(text.value());
        if (!parsed.ok()) return parsed.error();
        Json record = nullptr;
        if (parsed.value().has_value()) {
            const connection::DnsTxtPinRecord& value = *parsed.value();
            record = Json{{"service_key", c_api::hexOf(value.service_key)},
                          {"fingerprint", value.fingerprint.has_value() ? Json(c_api::hexOf(*value.fingerprint)) : Json(nullptr)}};
        }
        return c_api::giveJson(out_json, Json{{"record", std::move(record)}});
    });
}

int32_t ap_dns_is_public_hostname(const char* host) {
    if (host == nullptr) return 0;
    return connection::isPublicDnsHostname(host) ? 1 : 0;
}

int32_t ap_dns_pin_parse_doh(const uint8_t* body, size_t body_size, const char* fqdn, const char* source, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return c_api::guardedCall([&]() -> Status {
        if (out_json == nullptr) return invalid("out_json is NULL");
        if (fqdn == nullptr || source == nullptr) return invalid("fqdn and source are required");
        const Result<crypto::ByteView> bytes = c_api::viewOf(body, body_size);
        if (!bytes.ok()) return bytes.error();
        const std::string_view text(reinterpret_cast<const char*>(bytes.value().data()), bytes.value().size());
        return c_api::giveJson(out_json, lookupJson(connection::parseDohPinResponse(text, fqdn, source)));
    });
}

int32_t ap_dns_pin_lookup(const char* host, const uint8_t* transport_json, size_t transport_size, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return c_api::guardedCall([&]() -> Status {
        if (out_json == nullptr) return invalid("out_json is NULL");
        const Result<std::string> text = textArgument(host, "host");
        if (!text.ok()) return text.error();
        transport::TransportOptions options;
        if (transport_json == nullptr && transport_size != 0) return invalid("transport_json is NULL with non-zero size");
        if (transport_json != nullptr && transport_size != 0) {
            const Result<crypto::ByteView> bytes = c_api::viewOf(transport_json, transport_size);
            if (!bytes.ok()) return bytes.error();
            const Result<Json> parsed = c_api::parseObject(bytes.value(), "transport");
            if (!parsed.ok()) return parsed.error();
            const Status read = c_api::readTransport(parsed.value(), options);
            if (!read.ok()) return read;
        }
        return c_api::giveJson(out_json, lookupJson(connection::lookupDnsServiceKeyPin(text.value(), options)));
    });
}

}  // extern "C"
