// @component ap_transport-tests
// @purpose   TransportOptions: zustava agregatem; kopie, presun a prirazeni zachovaji vsechna pole; wipeProxyPassword vynuluje cely buffer hesla.
// @depends   ap_transport, ithaca:crypto

#include <doctest.h>

#include <ithaca/ap/transport/transport_options.h>

#include <fstream>
#include <iterator>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using ithaca::ap::transport::TransportOptions;
namespace crypto = ithaca::crypto;

// Agregatni inicializace zustava (zdrojova kompatibilita; zpevneni pridalo jen destruktor).
static_assert(std::is_aggregate_v<TransportOptions>);
static_assert(std::is_copy_constructible_v<TransportOptions> && std::is_move_constructible_v<TransportOptions>);
[[maybe_unused]] const TransportOptions kDesignated{.connect_timeout_ms = 5};

namespace {

crypto::TlsTrust testTrust() {
    const std::string path = std::string(AP_TEST_FIXTURE_DIR) + "/tls/test-root.pem";
    std::ifstream file(path, std::ios::binary);
    REQUIRE_MESSAGE(file.good(), "cannot read " << path);
    const std::vector<uint8_t> pem((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto trust = crypto::TlsTrust::testRoot(crypto::ByteView(pem.data(), pem.size()));
    REQUIRE(trust.ok());
    return trust.take();
}

TransportOptions sample() {
    TransportOptions options;
    options.trust = testTrust();
    options.connect_timeout_ms = 11;
    options.open_timeout_ms = 22;
    options.max_message_size = 33;
    options.max_http_body_size = 44;
    options.ping_interval_ms = 55;
    options.close_timeout_ms = 66;
    options.user_agent = "ua/1";
    options.proxy = "http://user@proxy.example.org:3128";
    options.proxy_password = "heslo-ktere-je-delsi-nez-sso-buffer-0123456789";
    options.on_proxy = [](const std::string&) {};
    return options;
}

void checkSame(const TransportOptions& options) {
    CHECK_FALSE(options.trust.isSystem());   // testovaci koren, ne vychozi systemova duvera
    CHECK(options.connect_timeout_ms == 11);
    CHECK(options.open_timeout_ms == 22);
    CHECK(options.max_message_size == 33);
    CHECK(options.max_http_body_size == 44);
    CHECK(options.ping_interval_ms == 55);
    CHECK(options.close_timeout_ms == 66);
    CHECK(options.user_agent == "ua/1");
    CHECK(options.proxy == "http://user@proxy.example.org:3128");
    CHECK(options.proxy_password == "heslo-ktere-je-delsi-nez-sso-buffer-0123456789");
    CHECK(static_cast<bool>(options.on_proxy));
}

}  // namespace

TEST_CASE("transport options: kopie, presun a prirazeni zachovaji vsechna pole") {
    const TransportOptions original = sample();
    checkSame(original);
    TransportOptions copied(original);
    checkSame(copied);
    TransportOptions moved(std::move(copied));
    checkSame(moved);
    TransportOptions assigned;
    assigned.proxy_password = "stare";
    assigned.wipeProxyPassword();   // pred prirazenim pres ulozene heslo (stary buffer se jinak nenuluje)
    assigned = original;
    checkSame(assigned);
    TransportOptions move_assigned;
    move_assigned = std::move(assigned);      // presun je kopie: zdroj si heslo nechava
    checkSame(move_assigned);
}

TEST_CASE("transport options: wipeProxyPassword vynuluje cely buffer hesla") {
    TransportOptions options = sample();
    const size_t capacity = options.proxy_password.capacity();
    options.wipeProxyPassword();
    CHECK(options.proxy_password.empty());
    CHECK(options.proxy_password.capacity() == capacity);   // bez realokace: nuly zustaly v tomtez bufferu
    const char* data = options.proxy_password.data();
    for (size_t index = 0; index < capacity; ++index) CHECK(data[index] == '\0');
}
