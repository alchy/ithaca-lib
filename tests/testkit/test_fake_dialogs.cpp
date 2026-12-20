// @component testkit-tests
// @purpose   Test vyberu souboru s druhem, typem MIME a velikosti (view::Dialogs::openFileTyped / takeFiles, S19-15) nad testkit::FakeDialogs.
// @depends   testkit, view
// @thread    gui
#include <doctest.h>

#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/view/dialogs.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace ithaca;

TEST_CASE("dialogy: typ MIME podle pripony") {
    CHECK(view::mimeTypeForPath("/a/b/foto.PNG") == "image/png");
    CHECK(view::mimeTypeForPath("C:\\hudba\\pisen.mp3") == "audio/mpeg");
    CHECK(view::mimeTypeForPath("zvuk.opus") == "audio/ogg");
    CHECK(view::mimeTypeForPath("bez_pripony") == "application/octet-stream");
    CHECK(view::mimeTypeForPath("/slozka.d/soubor") == "application/octet-stream");   // tecka jen ve slozce
    CHECK(view::mimeTypeForPath("archiv.tar.xyz") == "application/octet-stream");
}

TEST_CASE("dialogy: openFileTyped zaznamena druh, takeFiles vyda hotovy vysledek prave jednou") {
    testkit::FakeDialogs dialogs;
    view::FileDialogRequest request;
    request.filters = {{"Obrazky", "png;jpg"}};
    request.start_dir = "/tmp";
    request.many = true;
    request.category = view::FileCategory::Image;
    const view::DialogId id = dialogs.openFileTyped(request);
    REQUIRE(id != 0);
    REQUIRE(dialogs.requests.size() == 1);
    CHECK(dialogs.requests[0].kind == "openFileTyped");
    CHECK(dialogs.requests[0].category == view::FileCategory::Image);
    CHECK(dialogs.requests[0].many);
    CHECK(dialogs.requests[0].filters.size() == 1);

    std::vector<view::PickedFileInfo> files;
    CHECK_FALSE(dialogs.takeFiles(id, files));          // uzivatel jeste nevybral
    dialogs.finishFiles(id, {{"/tmp/a.png", "image/png", 1234}});
    REQUIRE(dialogs.takeFiles(id, files));
    REQUIRE(files.size() == 1);
    CHECK(files[0].path == "/tmp/a.png");
    CHECK(files[0].mime_type == "image/png");
    CHECK(files[0].size_bytes == 1234);
    CHECK_FALSE(dialogs.takeFiles(id, files));          // podruhe uz ne
}

TEST_CASE("dialogy: vychozi takeFiles doplni velikost ze souboru a typ podle pripony") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ithaca-test-fake-dialogs";
    std::filesystem::create_directories(dir);
    const std::filesystem::path file = dir / u8"zvuk-\u010de\u0161tina.wav";   // cesta mimo ASCII
    {
        std::ofstream out(file, std::ios::binary);
        out << std::string(321, 'x');
    }
    const std::u8string u8 = file.u8string();
    const std::string path(reinterpret_cast<const char*>(u8.data()), u8.size());

    testkit::FakeDialogs dialogs;
    const view::DialogId id = dialogs.openFileTyped({});
    CHECK(dialogs.requests[0].category == view::FileCategory::Any);
    dialogs.finish(id, {path, (dir / "neexistuje.png").string()});
    std::vector<view::PickedFileInfo> files;
    REQUIRE(dialogs.takeFiles(id, files));
    REQUIRE(files.size() == 2);
    CHECK(files[0].path == path);
    CHECK(files[0].mime_type == "audio/wav");
    CHECK(files[0].size_bytes == 321);
    CHECK(files[1].mime_type == "image/png");
    CHECK(files[1].size_bytes == 0);                    // soubor neexistuje: velikost 0, bez chyby

    // Zruseni: prazdny seznam.
    const view::DialogId cancelled = dialogs.openFileTyped({});
    dialogs.finish(cancelled, {});
    REQUIRE(dialogs.takeFiles(cancelled, files));
    CHECK(files.empty());

    std::filesystem::remove_all(dir);
}

TEST_CASE("dialogy: vychozi openFileTyped jde pres openFile") {
    // Implementace, ktera prepisuje jen puvodni ctyri metody (napr. starsi adapter).
    struct OldDialogs final : view::Dialogs {
        std::vector<std::string> calls;
        view::DialogId openFile(const std::vector<view::FileFilter>& filters, const std::string& start, bool many) override {
            calls.push_back("openFile:" + start + ":" + (many ? "many" : "one") + ":" + std::to_string(filters.size()));
            return 7;
        }
        view::DialogId openFolder(const std::string&) override { return 0; }
        view::DialogId saveFile(const std::vector<view::FileFilter>&, const std::string&) override { return 0; }
        bool take(view::DialogId id, std::vector<std::string>& paths) override {
            if (id != 7) return false;
            paths = {"x.flac"};
            return true;
        }
    } dialogs;
    view::FileDialogRequest request;
    request.start_dir = "/home";
    request.category = view::FileCategory::Audio;
    CHECK(dialogs.openFileTyped(request) == 7);
    REQUIRE(dialogs.calls.size() == 1);
    CHECK(dialogs.calls[0] == "openFile:/home:one:0");
    std::vector<view::PickedFileInfo> files;
    REQUIRE(dialogs.takeFiles(7, files));
    REQUIRE(files.size() == 1);
    CHECK(files[0].mime_type == "audio/flac");
    CHECK_FALSE(dialogs.takeFiles(8, files));
}

namespace {

// Kopie prikladu z docs/api/view.md (vyber obrazku s typem a velikosti).
struct AvatarPicker {
    ithaca::view::DialogId pending = 0;

    // Vraci false, kdyz dialog nejde otevrit (stranka ukaze chybu).
    bool open(ithaca::view::Dialogs& dialogs) {
        ithaca::view::FileDialogRequest request;
        request.filters = {{"Obrazky", "png;jpg;jpeg"}};
        request.category = ithaca::view::FileCategory::Image;   // napoveda pro platformu
        pending = dialogs.openFileTyped(request);                // 0 = dialog nejde otevrit
        return pending != 0;
    }

    // Vola se kazdy snimek. Vraci true, kdyz je vybrany soubor do 5 MiB. Zruseni, prazdny nebo
    // necitelny soubor a soubor nad 5 MiB vraci false; skutecna stranka je rozlisi pro uzivatele.
    bool poll(ithaca::view::Dialogs& dialogs, ithaca::view::PickedFileInfo& out) {
        std::vector<ithaca::view::PickedFileInfo> files;
        if (pending == 0 || !dialogs.takeFiles(pending, files)) return false;
        pending = 0;
        if (files.empty()) return false;                         // uzivatel zrusil
        if (files[0].size_bytes == 0 || files[0].size_bytes > 5u * 1024u * 1024u) return false;
        out = files[0];                                          // path, mime_type ("image/png"), size_bytes
        return true;
    }
};

}  // namespace

TEST_CASE("dialogy: priklad z dokumentace (AvatarPicker)") {
    testkit::FakeDialogs dialogs;
    AvatarPicker picker;
    REQUIRE(picker.open(dialogs));
    view::PickedFileInfo picked;
    CHECK_FALSE(picker.poll(dialogs, picked));
    dialogs.finishFiles(picker.pending, {{"/tmp/ja.png", "image/png", 2048}});
    REQUIRE(picker.poll(dialogs, picked));
    CHECK(picked.mime_type == "image/png");
    CHECK(picker.pending == 0);

    REQUIRE(picker.open(dialogs));
    dialogs.finishFiles(picker.pending, {{"/tmp/velky.png", "image/png", 6u * 1024u * 1024u}});
    CHECK_FALSE(picker.poll(dialogs, picked));          // nad 5 MiB
}
