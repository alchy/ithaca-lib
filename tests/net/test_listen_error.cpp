// @component net-tests
// @purpose   Test naslouchani s volbami (TcpListener::listen + ListenOptions): druh chyby obsazeneho portu, neplatne a cizi adresy, jmena, dual-stack "::" a cista funkce listenErrorFromSystem a popisovac naslouchani pro cizi smycku (handle + accept(0)).
// @depends   net
#include <doctest.h>

#include <ithaca/net/socket.h>

#include <cerrno>
#include <string>

#if defined(_WIN32)
#  include <winsock2.h>
#else
#  include <poll.h>
#  include <unistd.h>
#endif

using namespace ithaca;
using namespace ithaca::net;

namespace {

// Spoji se na host:port a vrati, zda naslouchani spojeni prijalo.
bool connectsAndAccepts(TcpListener& listener, const std::string& host) {
    ConnectOptions options;
    options.timeout_ms = 3000;
    Result<TcpSocket> client = TcpSocket::connect(host, listener.port(), options);
    if (!client.ok()) return false;
    Result<TcpSocket> accepted = listener.accept(3000);
    return accepted.ok();
}

}  // namespace

TEST_CASE("net listen: listenErrorFromSystem - cista funkce prevodu kodu systemu") {
    CHECK(listenErrorFromSystem(0) == ListenError::None);
#if defined(_WIN32)
    CHECK(listenErrorFromSystem(WSAEADDRINUSE) == ListenError::AddressInUse);
    CHECK(listenErrorFromSystem(WSAEACCES) == ListenError::PermissionDenied);
    CHECK(listenErrorFromSystem(WSAEADDRNOTAVAIL) == ListenError::AddressUnavailable);
    CHECK(listenErrorFromSystem(WSAEAFNOSUPPORT) == ListenError::AddressUnavailable);
    CHECK(listenErrorFromSystem(WSAENOBUFS) == ListenError::Other);
#else
    CHECK(listenErrorFromSystem(EADDRINUSE) == ListenError::AddressInUse);
    CHECK(listenErrorFromSystem(EACCES) == ListenError::PermissionDenied);
    CHECK(listenErrorFromSystem(EPERM) == ListenError::PermissionDenied);
    CHECK(listenErrorFromSystem(EADDRNOTAVAIL) == ListenError::AddressUnavailable);
    CHECK(listenErrorFromSystem(EAFNOSUPPORT) == ListenError::AddressUnavailable);
    CHECK(listenErrorFromSystem(ENOBUFS) == ListenError::Other);
    CHECK(listenErrorFromSystem(EMFILE) == ListenError::Other);
#endif
}

TEST_CASE("net listen: uspech = None a port od systemu; druhe naslouchani na tentyz port = AddressInUse") {
    ListenError         why = ListenError::Other;
    Result<TcpListener> first = TcpListener::listen("127.0.0.1", 0, ListenOptions{}, &why);
    REQUIRE(first.ok());
    CHECK(why == ListenError::None);
    CHECK(first.value().port() != 0);
    CHECK(connectsAndAccepts(first.value(), "127.0.0.1"));

    Result<TcpListener> second = TcpListener::listen("127.0.0.1", first.value().port(), ListenOptions{}, &why);
    REQUIRE_FALSE(second.ok());
    CHECK(second.error().code == ErrorCode::Io);
    CHECK(why == ListenError::AddressInUse);
    CHECK(second.error().message.find("127.0.0.1") == std::string::npos);   // text bez adresy

    // nullptr pro druh chyby je dovolen.
    CHECK_FALSE(TcpListener::listen("127.0.0.1", first.value().port(), ListenOptions{}, nullptr).ok());
}

TEST_CASE("net listen: adresa, ktera neni rozhrani pocitace (192.0.2.1), prazdna a jmeno bez resolve_name = AddressUnavailable") {
    ListenError why = ListenError::None;
    if (TcpListener::listen("192.0.2.1", 0, ListenOptions{}, &why).ok()) {
        MESSAGE("system dovoli naslouchat na cizi adrese (ip_nonlocal_bind) - kontrola preskocena");
    } else {
        CHECK(why == ListenError::AddressUnavailable);
    }

    why = ListenError::None;
    Result<TcpListener> empty = TcpListener::listen("", 0, ListenOptions{}, &why);
    REQUIRE_FALSE(empty.ok());
    CHECK(empty.error().code == ErrorCode::InvalidArgument);
    CHECK(why == ListenError::AddressUnavailable);

    why = ListenError::None;
    Result<TcpListener> name = TcpListener::listen("localhost", 0, ListenOptions{}, &why);
    REQUIRE_FALSE(name.ok());
    CHECK(name.error().code == ErrorCode::InvalidArgument);
    CHECK(why == ListenError::AddressUnavailable);
    // Neprelozitelne jmeno s resolve_name test nema: dotaz DNS by sel mimo pocitac.
}

TEST_CASE("net listen: resolve_name dovoli jmeno (localhost)") {
    ListenOptions options;
    options.resolve_name = true;
    ListenError         why = ListenError::Other;
    Result<TcpListener> listener = TcpListener::listen("localhost", 0, options, &why);
    REQUIRE(listener.ok());
    CHECK(why == ListenError::None);
    CHECK(listener.value().port() != 0);
}

TEST_CASE("net listen: \"::\" s dual_stack prijme i IPv4; bez dual_stack jen IPv6") {
    // Smycka IPv6 musi fungovat (kontejner s vypnutym IPv6 ji nema, i kdyz bind "::" projde).
    {
        ListenOptions       probe_options;
        probe_options.dual_stack = false;
        Result<TcpListener> probe = TcpListener::listen("::1", 0, probe_options, nullptr);
        if (!probe.ok() || !connectsAndAccepts(probe.value(), "::1")) {
            MESSAGE("smycka IPv6 neni na tomto stroji k dispozici - test preskocen");
            return;
        }
    }
    ListenError         why = ListenError::None;
    Result<TcpListener> dual = TcpListener::listen("::", 0, ListenOptions{}, &why);
    REQUIRE(dual.ok());
    CHECK(connectsAndAccepts(dual.value(), "127.0.0.1"));
    CHECK(connectsAndAccepts(dual.value(), "::1"));

    ListenOptions only_v6;
    only_v6.dual_stack = false;
    Result<TcpListener> v6 = TcpListener::listen("::", 0, only_v6, &why);
    REQUIRE(v6.ok());
    CHECK(connectsAndAccepts(v6.value(), "::1"));
    CHECK_FALSE(connectsAndAccepts(v6.value(), "127.0.0.1"));
}

#if defined(__linux__)
TEST_CASE("net listen: nizky port bez prav = PermissionDenied (Linux, ne root)") {
    if (geteuid() == 0) {
        MESSAGE("bezi jako root - nizky port je povoleny, test preskocen");
        return;
    }
    ListenError why = ListenError::None;
    Result<TcpListener> low = TcpListener::listen("127.0.0.1", 1, ListenOptions{}, &why);
    if (low.ok()) {
        MESSAGE("system povoluje nizke porty (net.ipv4.ip_unprivileged_port_start) - test preskocen");
        return;
    }
    CHECK(why == ListenError::PermissionDenied);
}
#endif

namespace {

// Ceka nejdele timeout_ms, az popisovac hlasi cteni (cizi smycka udalosti).
bool readable(SocketHandle handle, int timeout_ms) {
#if defined(_WIN32)
    WSAPOLLFD watch{static_cast<SOCKET>(handle), POLLRDNORM, 0};
    return WSAPoll(&watch, 1, timeout_ms) == 1;
#else
    pollfd watch{static_cast<int>(handle), POLLIN, 0};
    return ::poll(&watch, 1, timeout_ms) == 1;
#endif
}

}  // namespace

TEST_CASE("net listen: handle() pro cizi smycku - cteni = spojeni ceka, accept(0) ho prevezme; bez spojeni Timeout; po close kNoSocket") {
    Result<TcpListener> listener = TcpListener::listen("127.0.0.1", 0);
    REQUIRE(listener.ok());
    const SocketHandle handle = listener.value().handle();
    REQUIRE(handle != kNoSocket);
    CHECK_FALSE(readable(handle, 0));
    Result<TcpSocket> none = listener.value().accept(0);
    REQUIRE_FALSE(none.ok());
    CHECK(none.error().code == ErrorCode::Timeout);

    ConnectOptions options;
    options.timeout_ms = 3000;
    Result<TcpSocket> client = TcpSocket::connect("127.0.0.1", listener.value().port(), options);
    REQUIRE(client.ok());
    REQUIRE(readable(handle, 3000));
    Result<TcpSocket> accepted = listener.value().accept(0);
    REQUIRE(accepted.ok());
    CHECK(accepted.value().handle() != kNoSocket);

    listener.value().close();
    CHECK(listener.value().handle() == kNoSocket);
}
