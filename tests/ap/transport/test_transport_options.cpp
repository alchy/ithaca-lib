// @component ap_transport-tests
// @purpose   TransportOptions: kopie, presun a prirazeni zachovaji vsechna pole; heslo proxy se pri zaniku, prirazeni a wipeProxyPassword vynuluje (NEON-27).
// @depends   ap_transport

#include <doctest.h>

#include <ithaca/ap/transport/transport_options.h>

#include <string>
#include <utility>

using ithaca::ap::transport::TransportOptions;

namespace {

TransportOptions sample() {
    TransportOptions options;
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
    assigned = original;
    checkSame(assigned);
    TransportOptions move_assigned;
    move_assigned = std::move(assigned);
    checkSame(move_assigned);
    CHECK(assigned.proxy_password.empty());   // zdroj presunu je vynulovany a prazdny
    move_assigned = move_assigned;            // samoprirazeni nic nezmeni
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
