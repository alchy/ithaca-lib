// @component apssh_connection
// @purpose   Implementace dotazu compat: GET pres transport, kontrola stavu a rozbor odpovedi JSON.
// @depends   apssh_transport
// @thread    any
#include <ithaca/apssh/connection/compat.h>

#include <ithaca/apssh/transport/http_client.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstring>
#include <optional>
#include <vector>

namespace ithaca::apssh::connection {

namespace {

using Json = nlohmann::json;

// "x.y.z", kazda cast 1-5 cislic (stejne pravidlo jako relay).
bool validVersion(std::string_view text) noexcept {
    int    parts = 0;
    size_t digits = 0;
    for (const char character : text) {
        if (character >= '0' && character <= '9') {
            if (++digits > 5) return false;
        } else if (character == '.') {
            if (digits == 0) return false;
            ++parts;
            digits = 0;
        } else {
            return false;
        }
    }
    return parts == 2 && digits > 0;
}

std::optional<std::vector<uint8_t>> decodeBase64(std::string_view text) {
    std::vector<uint8_t> out;
    uint32_t group = 0;
    int      bits = 0;
    size_t   padding = 0;
    for (const char character : text) {
        int value = -1;
        if (character >= 'A' && character <= 'Z') value = character - 'A';
        if (character >= 'a' && character <= 'z') value = character - 'a' + 26;
        if (character >= '0' && character <= '9') value = character - '0' + 52;
        if (character == '+') value = 62;
        if (character == '/') value = 63;
        if (character == '=') {
            ++padding;
            continue;
        }
        if (value < 0 || padding != 0) return std::nullopt;
        group = (group << 6) | static_cast<uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<uint8_t>(group >> bits));
        }
    }
    if (padding > 2 || (text.size() % 4) != 0) return std::nullopt;
    return out;
}

Error badAnswer(const char* what) { return makeError(ErrorCode::Format, std::string("compat answer: ") + what); }

}  // namespace

Result<Compat> fetchCompat(const transport::RelayAddress& relay, std::string_view client_version,
                           const transport::TransportOptions& options, transport::ConnectFailure* failure) {
    if (failure != nullptr) *failure = transport::ConnectFailure::None;
    if (!validVersion(client_version)) return makeError(ErrorCode::InvalidArgument, "client version must look like 1.2.3");
    const std::string path = std::string(transport::kCompatPath) + "?client_version=" + std::string(client_version);
    Result<transport::HttpResponse> response = transport::httpGet(relay, path, options, failure);
    if (!response.ok()) return response.error();
    const int status = response.value().head.status;
    if (status == 429) return makeError(ErrorCode::Busy, "relay throttles compat requests (HTTP status 429)");
    if (status == 400) return makeError(ErrorCode::InvalidArgument, "relay rejected the client version (HTTP status 400)");
    if (status != 200) return makeError(ErrorCode::Io, "compat request failed (HTTP status " + std::to_string(status) + ")");

    const Json answer = Json::parse(response.value().body, nullptr, false);
    if (!answer.is_object()) return badAnswer("not a JSON object");
    const auto text = [&](const char* key) -> const std::string* {
        const auto found = answer.find(key);
        return found != answer.end() && found->is_string() ? found->get_ptr<const std::string*>() : nullptr;
    };
    Compat compat;
    const auto compatible = answer.find("compatible");
    if (compatible == answer.end() || !compatible->is_boolean()) return badAnswer("field compatible is missing");
    compat.compatible = compatible->get<bool>();
    const std::string* relay_version = text("relay_version");
    const std::string* minimum = text("minimum_client_version");
    const std::string* service_key = text("service_key");
    if (relay_version == nullptr || minimum == nullptr || service_key == nullptr) return badAnswer("a text field is missing");
    if (relay_version->size() > 32 || minimum->size() > 32) return badAnswer("a version is too long");
    compat.relay_version = *relay_version;
    compat.minimum_client_version = *minimum;
    const std::optional<std::vector<uint8_t>> key = decodeBase64(*service_key);
    if (!key.has_value() || key->size() != compat.service_key.size()) return badAnswer("service_key is not 32 bytes in base64");
    std::memcpy(compat.service_key.data(), key->data(), compat.service_key.size());
    return compat;
}

}  // namespace ithaca::apssh::connection
