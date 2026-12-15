// @component apssh_local_ui-tests
// @purpose   Test mistniho weboveho rozhrani bez sluzby aplikace: bearer token, vlastni sluzba a stranka jine aplikace s ochranou pozadavku, vyjimka sluzby (500) a spoustec prohlizece.
// @depends   apssh_local_web
//
// Sluzbu a stranku `apssh gui` (LocalService, apsshPage) zkousi aplikace apssh (apssh/tests/local_ui).
#include <doctest.h>

#include "../../io/io_test_dir.h"

#include <ithaca/apssh/local_ui/local_ui.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

using namespace ithaca;
using namespace ithaca::apssh;
using namespace ithaca::apssh::local_ui;

namespace {

constexpr const char* kToken = "test-token-0123456789abcdef";

bool hasError(const HttpResponse& response, std::string_view code) {
    return response.body.find("\"error\":\"" + std::string(code) + "\"") != std::string::npos;
}

}  // namespace

TEST_CASE("local_ui: bearer token se porovnava cely a jen v hlavicce Authorization") {
    CHECK(bearerMatches("Bearer abcdefghijklmnop", "abcdefghijklmnop"));
    CHECK(bearerMatches("Bearer  abcdefghijklmnop ", "abcdefghijklmnop"));
    CHECK_FALSE(bearerMatches("Bearer abcdefghijklmno", "abcdefghijklmnop"));
    CHECK_FALSE(bearerMatches("Bearer abcdefghijklmnopq", "abcdefghijklmnop"));
    CHECK_FALSE(bearerMatches("Bearer abcdefghijklmnoX", "abcdefghijklmnop"));
    CHECK_FALSE(bearerMatches("bearer abcdefghijklmnop", "abcdefghijklmnop"));
    CHECK_FALSE(bearerMatches("abcdefghijklmnop", "abcdefghijklmnop"));
    CHECK_FALSE(bearerMatches("Bearer ", ""));
}

namespace {

// Jina aplikace: vlastni sluzba za rozhranim a vlastni stranka.
struct EchoBackend : UiBackend {
    std::string             last;
    std::function<void()>   on_change;
    std::string snapshot() override { return R"({"echo":true})"; }
    Reply action(std::string_view name, std::string_view body) override {
        if (name != "echo") return Reply{404, errorBody("unknown_action", "Unknown action.")};
        last = std::string(body);
        return Reply{200, R"({"done":true})"};
    }
    void setOnChange(std::function<void()> callback) override { on_change = std::move(callback); }
};

const unsigned char kPage[] = "<!DOCTYPE html><title>jina</title>";

}  // namespace

TEST_CASE("local_ui: jina aplikace dava vlastni sluzbu a stranku, ochrana zustava") {
    EchoBackend backend;
    const Asset assets[] = {{"/", "text/html; charset=utf-8", kPage, sizeof(kPage) - 1}};
    LocalUi::Options options;
    options.token = kToken;
    options.assets = assets;
    options.asset_count = 1;
    Result<std::unique_ptr<LocalUi>> started = LocalUi::start(backend, options);
    REQUIRE_MESSAGE(started.ok(), errorText(started.error()));
    std::unique_ptr<LocalUi> ui = started.take();
    CHECK(backend.on_change != nullptr);
    LocalUi::Options no_page;
    CHECK(LocalUi::start(backend, no_page).error().code == ErrorCode::InvalidArgument);   // stranka je povinna
    const std::string host = "127.0.0.1:" + std::to_string(ui->port());
    auto request = [&](std::string method, std::string path, std::string body, bool token) {
        HttpRequest out;
        out.method = std::move(method);
        out.path = std::move(path);
        out.target = out.path;
        out.body = std::move(body);
        out.headers.emplace_back("host", host);
        if (token) out.headers.emplace_back("authorization", std::string("Bearer ") + kToken);
        if (out.method == "POST") out.headers.emplace_back("content-type", "application/json");
        return out;
    };
    const HttpResponse page = ui->handle(request("GET", "/", {}, false));
    CHECK(page.status == 200);
    CHECK(page.body == reinterpret_cast<const char*>(kPage));
    CHECK(ui->handle(request("GET", "/app.js", {}, false)).status == 404);   // stranka apssh tu neni
    CHECK(ui->handle(request("GET", "/api/state", {}, true)).body == R"({"echo":true})");
    CHECK(ui->handle(request("GET", "/api/state", {}, false)).status == 401);
    CHECK(ui->handle(request("POST", "/api/echo", R"({"a":1})", true)).status == 200);
    CHECK(backend.last == R"({"a":1})");
    HttpRequest foreign = request("POST", "/api/echo", "{}", true);
    foreign.headers.emplace_back("origin", "http://203.0.113.9");
    CHECK(ui->handle(foreign).status == 403);
    CHECK(ui->handle(request("POST", "/api/nothing", "{}", true)).status == 404);
    ui->stop();
    CHECK(backend.on_change == nullptr);
}

namespace {

// Sluzba, ktera vyhazuje (napr. neplatne UTF-8 pri skladani JSON).
struct ThrowingBackend : UiBackend {
    std::string snapshot() override { throw std::runtime_error("snapshot"); }
    Reply       action(std::string_view, std::string_view) override { throw std::runtime_error("action"); }
    void        setOnChange(std::function<void()>) override {}
};

}  // namespace

TEST_CASE("local_ui: vyjimka sluzby da 500, ne pad serveru") {
    ThrowingBackend backend;
    const Asset assets[] = {{"/", "text/html; charset=utf-8", kPage, sizeof(kPage) - 1}};
    LocalUi::Options options;
    options.token = kToken;
    options.assets = assets;
    options.asset_count = 1;
    Result<std::unique_ptr<LocalUi>> started = LocalUi::start(backend, options);
    REQUIRE_MESSAGE(started.ok(), errorText(started.error()));
    std::unique_ptr<LocalUi> ui = started.take();
    auto request = [&](std::string method, std::string path, std::string body) {
        HttpRequest out;
        out.method = std::move(method);
        out.path = std::move(path);
        out.target = out.path;
        out.body = std::move(body);
        out.headers.emplace_back("host", "127.0.0.1:" + std::to_string(ui->port()));
        out.headers.emplace_back("authorization", std::string("Bearer ") + kToken);
        if (out.method == "POST") out.headers.emplace_back("content-type", "application/json");
        return out;
    };
    const HttpResponse state = ui->handle(request("GET", "/api/state", {}));
    CHECK(state.status == 500);
    CHECK(hasError(state, "internal"));
    const HttpResponse action = ui->handle(request("POST", "/api/echo", "{}"));
    CHECK(action.status == 500);
    CHECK(hasError(action, "internal"));
    CHECK(ui->handle(request("GET", "/api/events", {})).stream != nullptr);   // proud bez prvniho snimku
    ui->stop();
}

TEST_CASE("local_ui: spoustec prohlizece nese odkaz jen v souboru vlastnika") {
    test_support::TempDir dir{"apssh-launcher"};
    const std::string     path = (dir.path / "apssh.launch.html").string();
    const std::string     url = "http://127.0.0.1:8123/#token=" + std::string(kToken);
    REQUIRE(writeLauncher(path, url).ok());
    std::ifstream in(dir.path / "apssh.launch.html", std::ios::binary);
    const std::string page((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    CHECK(page.find("http-equiv=\"refresh\" content=\"0;url=" + url + "\"") != std::string::npos);
    CHECK(page.find("no-referrer") != std::string::npos);
#if !defined(_WIN32)
    CHECK((std::filesystem::status(dir.path / "apssh.launch.html").permissions() & std::filesystem::perms::all) ==
          (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write));
#endif
    REQUIRE(writeLauncher(path, url).ok());   // znovu: stary soubor se nahradi
    // Jen odkaz LocalUi: nic, co by v HTML vybehlo z atributu, a nic mimo 127.0.0.1.
    CHECK(writeLauncher(path, "http://127.0.0.1:8123/#token=a\"><script>").code == ErrorCode::InvalidArgument);
    CHECK(writeLauncher(path, "http://203.0.113.9/#token=abc").code == ErrorCode::InvalidArgument);
    CHECK(writeLauncher(path, "http://127.0.0.1:8123/").code == ErrorCode::InvalidArgument);
    CHECK_FALSE(writeLauncher((dir.path / "missing" / "x.html").string(), url).ok());
}
