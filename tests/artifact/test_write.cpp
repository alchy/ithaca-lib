// @component artifact-tests
// @purpose   Test zapisu artefaktu: revize, poradi zapisu, selhani uprostred, uklid priloh, opakovane pouziti, kontrola otisku.
// @depends   artifact, io
#include <doctest.h>

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/ndarray.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

const std::string kPath = "/project/eye/eye.artifact.json";

artifact::Header eyeHeader(int counter = 0) {
    artifact::Header header;
    header.format = "ithaca-eye-fit";
    header.version = 2;
    header.producer.module = "eye";
    header.producer.module_version = "0.3.0";
    header.producer.app = "ithaca-editor";
    header.data["counter"] = counter;
    return header;
}

// Priloha "values": binarni JSON s polem float32, vsechny prvky maji hodnotu `value`.
artifact::Attachment valuesAttachment(float value, std::string key = {}) {
    const std::vector<float> values(100, value);
    io::Json json;
    json["values"] = io::arrayToJson(io::makeArray<float>({100}, values.data(), values.size())).take();
    return artifact::jsonAttachment("values", std::move(json), std::move(key));
}

artifact::Attachment noteAttachment(const std::string& text) {
    return artifact::bytesAttachment("note", ".txt", std::vector<uint8_t>(text.begin(), text.end()));
}

// Jmena souboru ve slozce artefaktu, serazena.
std::vector<std::string> filesIn(io::MemVfs& vfs, const std::string& dir) {
    std::vector<std::string> names;
    for (const io::DirEntry& entry : vfs.list(dir)) names.push_back(entry.name);
    std::sort(names.begin(), names.end());
    return names;
}

float firstValue(const artifact::Snapshot& snapshot) {
    io::Json json = artifact::readJsonAttachment(snapshot, "values").take();
    const io::NdArray array = io::arrayFromJson(std::move(json["values"])).take();
    return io::arrayValues<float>(array).value().front();
}

}  // namespace

TEST_CASE("write: prvni zapis vytvori revizi 1 s prilohami a vse jde precist zpet") {
    io::MemVfs vfs;
    const Result<artifact::Header> written = artifact::write(vfs, kPath, eyeHeader(7), {valuesAttachment(1.5f), noteAttachment("ahoj")});
    REQUIRE(written.ok());
    CHECK(written.value().revision == 1u);
    CHECK(written.value().status == artifact::State::Draft);
    CHECK(written.value().fingerprint.rfind("r1-", 0) == 0);
    CHECK(written.value().updated.size() == 20u);              // 2026-12-06T10:21:44Z
    CHECK_FALSE(written.value().producer.lib.empty());         // doplnena verze knihovny
    REQUIRE(written.value().files.size() == 2u);
    CHECK(written.value().files[0].path == "eye.r1.values.msgpack");
    CHECK(written.value().files[1].path == "eye.r1.note.txt");
    CHECK(written.value().files[1].bytes == 4u);
    CHECK(written.value().files[1].fingerprint.size() == 8u);

    CHECK(filesIn(vfs, "/project/eye") == std::vector<std::string>{"eye.artifact.json", "eye.r1.note.txt", "eye.r1.values.msgpack"});

    // Hlavicka na disku je citelny text s poli v danem poradi.
    const std::string text = vfs.text(kPath);
    CHECK(text.rfind("{\n  \"artifact\": 1,\n  \"format\": \"ithaca-eye-fit\",\n  \"version\": 2,\n  \"revision\": 1,", 0) == 0);

    const Result<artifact::Header> header = artifact::readHeader(vfs, kPath);
    REQUIRE(header.ok());
    CHECK(artifact::headerToJson(header.value()) == artifact::headerToJson(written.value()));
    CHECK(header.value().data["counter"] == 7);

    const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
    REQUIRE(snapshot.ok());
    CHECK(firstValue(snapshot.value()) == 1.5f);
    const Result<std::vector<uint8_t>> note = artifact::readAttachmentBytes(snapshot.value(), "note");
    REQUIRE(note.ok());
    CHECK(std::string(note.value().begin(), note.value().end()) == "ahoj");
    CHECK(artifact::readJsonAttachment(snapshot.value(), "note").error().code == ErrorCode::Unsupported);
    CHECK(artifact::readJsonAttachment(snapshot.value(), "neni").error().code == ErrorCode::NotFound);
    CHECK(artifact::readAttachmentBytes(snapshot.value(), "note", 3).error().code == ErrorCode::InvalidArgument);
    CHECK(snapshot.value().find("neni") == nullptr);

    CHECK(artifact::validate(vfs, kPath).ok());
    const artifact::ArtifactType expected{"ithaca-eye-fit", 1, 2};
    CHECK(artifact::validate(vfs, kPath, &expected).ok());
    const artifact::ArtifactType newer{"ithaca-eye-fit", 3, 3};
    CHECK(artifact::validate(vfs, kPath, &newer).code == ErrorCode::Format);
}

TEST_CASE("write: poradi zapisu je prilohy -> hlavicka (hlavicka vzdy posledni)") {
    io::MemVfs vfs;
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("a")}).ok());
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(2), {valuesAttachment(2.0f), noteAttachment("b")}).ok());
    const std::vector<std::string> expected = {
        "/project/eye/eye.r1.values.msgpack", "/project/eye/eye.r1.note.txt", kPath,
        "/project/eye/eye.r2.values.msgpack", "/project/eye/eye.r2.note.txt", kPath,
    };
    CHECK(vfs.commitLog() == expected);
}

TEST_CASE("write: v kazdem okamziku zapisu vidi ctenar celou starou nebo celou novou revizi") {
    io::MemVfs vfs;
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("jedna")}).ok());

    // Kontrola bezi uvnitr zapisu revize 2, mezi prejmenovanim prvni prilohy a hlavicky: artefakt
    // se v te chvili otevre jako ctenar a musi byt cely z revize 1 (hlavicka i obe prilohy).
    int checks = 0;
    const auto check_old_revision = [&] {
        const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
        REQUIRE(snapshot.ok());
        CHECK(snapshot.value().header.revision == 1u);
        CHECK(snapshot.value().header.data["counter"] == 1);
        CHECK(firstValue(snapshot.value()) == 1.0f);
        const std::vector<uint8_t> note = artifact::readAttachmentBytes(snapshot.value(), "note").take();
        CHECK(std::string(note.begin(), note.end()) == "jedna");
        CHECK(artifact::validate(vfs, kPath).ok());
        ++checks;
    };
    artifact::Attachment values = valuesAttachment(2.0f);
    artifact::Attachment note = noteAttachment("dve");
    const auto note_write = note.write;
    note.write = [&, note_write](io::IFileWriter& writer) {
        check_old_revision();   // priloha "values" revize 2 uz je na disku, hlavicka je stale revize 1
        return note_write(writer);
    };
    const Result<artifact::Header> second = artifact::write(vfs, kPath, eyeHeader(2), {values, note});
    REQUIRE(second.ok());
    CHECK(checks == 1);

    const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
    REQUIRE(snapshot.ok());
    CHECK(snapshot.value().header.revision == 2u);
    CHECK(firstValue(snapshot.value()) == 2.0f);
}

TEST_CASE("write: selhani zapisu prilohy nebo hlavicky necha platit predchozi revizi") {
    for (const std::string failing : {"eye.r2.values.msgpack", "eye.r2.note.txt", "eye.artifact.json"}) {
        CAPTURE(failing);
        io::MemVfs vfs;
        REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("jedna")}).ok());

        vfs.setCommitHook([&](const std::string& path) { return path != "/project/eye/" + failing; });
        const Result<artifact::Header> second = artifact::write(vfs, kPath, eyeHeader(2), {valuesAttachment(2.0f), noteAttachment("dve")});
        REQUIRE_FALSE(second.ok());
        CHECK(second.error().code == ErrorCode::Io);
        vfs.setCommitHook(nullptr);

        // Predchozi revize je cela a projde uplnou kontrolou.
        const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
        REQUIRE(snapshot.ok());
        CHECK(snapshot.value().header.revision == 1u);
        CHECK(firstValue(snapshot.value()) == 1.0f);
        CHECK(artifact::validate(vfs, kPath).ok());

        // Dalsi zapis uspeje, nepouzije cislo nepovedene revize znovu a uklidi po ni sirotky.
        const Result<artifact::Header> third = artifact::write(vfs, kPath, eyeHeader(3), {valuesAttachment(3.0f), noteAttachment("tri")});
        REQUIRE(third.ok());
        CHECK(third.value().revision >= 2u);
        const std::string r = "eye.r" + std::to_string(third.value().revision);
        CHECK(filesIn(vfs, "/project/eye") == std::vector<std::string>{"eye.artifact.json", "eye.r1.note.txt", "eye.r1.values.msgpack",
                                                                       r + ".note.txt", r + ".values.msgpack"});
        CHECK(artifact::validate(vfs, kPath).ok());
    }
}

TEST_CASE("write: chyba z funkce prilohy zapis zrusi a nic po ni nezbyde") {
    io::MemVfs vfs;
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {noteAttachment("jedna")}).ok());
    artifact::Attachment broken;
    broken.name = "broken";
    broken.extension = ".bin";
    broken.write = [](io::IFileWriter& writer) {
        writer.write("pulka", 5);
        return makeError(ErrorCode::Cancelled, "user cancelled");
    };
    const Result<artifact::Header> second = artifact::write(vfs, kPath, eyeHeader(2), {noteAttachment("dve"), broken});
    REQUIRE_FALSE(second.ok());
    CHECK(second.error().code == ErrorCode::Cancelled);
    CHECK(second.error().message.find("broken") != std::string::npos);
    CHECK(artifact::readHeader(vfs, kPath).value().revision == 1u);
    CHECK(artifact::validate(vfs, kPath).ok());
}

TEST_CASE("write: uklid drzi prilohy aktualni a predchozi revize, starsi maze") {
    io::MemVfs vfs;
    for (int round = 1; round <= 4; ++round) {
        REQUIRE(artifact::write(vfs, kPath, eyeHeader(round), {noteAttachment("text " + std::to_string(round))}).ok());
    }
    // Po revizi 4 zustavaji prilohy revizi 3 a 4: ctenar s hlavickou revize 3 je jeste najde.
    CHECK(filesIn(vfs, "/project/eye") == std::vector<std::string>{"eye.artifact.json", "eye.r3.note.txt", "eye.r4.note.txt"});

    // Cizi soubory ve slozce a prilohy jineho artefaktu se nemazou.
    vfs.addText("/project/eye/poznamky.txt", "moje");
    vfs.addText("/project/eye/eye2.r1.note.txt", "jiny artefakt");
    vfs.addText("/project/eye/eye.rX.note.txt", "nepatri do vzoru");
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(5), {noteAttachment("text 5")}).ok());
    CHECK(filesIn(vfs, "/project/eye") == std::vector<std::string>{"eye.artifact.json", "eye.r4.note.txt", "eye.r5.note.txt",
                                                                   "eye.rX.note.txt", "eye2.r1.note.txt", "poznamky.txt"});
}

TEST_CASE("write: nezmenena priloha se neprepisuje a prezije uklid (odkaz, ne cislo revize)") {
    io::MemVfs vfs;
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("a")}).ok());
    // Ctyri dalsi revize: "values" ma porad stejny obsah, "note" se meni.
    for (int round = 2; round <= 5; ++round) {
        const Result<artifact::Header> written =
            artifact::write(vfs, kPath, eyeHeader(round), {valuesAttachment(1.0f), noteAttachment(std::string(1, static_cast<char>('a' + round)))});
        REQUIRE(written.ok());
        CHECK(written.value().files[0].path == "eye.r1.values.msgpack");   // stale stary soubor
        CHECK(written.value().files[1].path == "eye.r" + std::to_string(round) + ".note.txt");
    }
    CHECK(filesIn(vfs, "/project/eye") ==
          std::vector<std::string>{"eye.artifact.json", "eye.r1.values.msgpack", "eye.r4.note.txt", "eye.r5.note.txt"});
    CHECK(artifact::validate(vfs, kPath).ok());
    // Soubor prilohy se zapsal jen jednou.
    const std::vector<std::string> log = vfs.commitLog();
    CHECK(std::count(log.begin(), log.end(), "/project/eye/eye.r1.values.msgpack") == 1);

    // Zmena obsahu -> novy soubor; stary zustane jeste jednu revizi.
    const Result<artifact::Header> changed = artifact::write(vfs, kPath, eyeHeader(6), {valuesAttachment(9.0f), noteAttachment("z")});
    REQUIRE(changed.ok());
    CHECK(changed.value().files[0].path == "eye.r6.values.msgpack");
    CHECK(vfs.file("/project/eye/eye.r1.values.msgpack") != nullptr);
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(7), {valuesAttachment(9.0f), noteAttachment("y")}).ok());
    CHECK(vfs.file("/project/eye/eye.r1.values.msgpack") == nullptr);
}

TEST_CASE("write: stejny klic obsahu = funkce prilohy se vubec nezavola") {
    io::MemVfs vfs;
    int calls = 0;
    const auto canvas = [&](const std::string& key) {
        artifact::Attachment attachment;
        attachment.name = "canvas";
        attachment.extension = ".bin";
        attachment.key = key;
        attachment.write = [&calls, key](io::IFileWriter& writer) -> Status {
            ++calls;
            const std::vector<uint8_t> pixels(4096, key == "v1" ? 200 : 100);   // obsah zavisi na klici
            return writer.write(pixels.data(), pixels.size()) ? okStatus() : makeError(ErrorCode::Io, "write failed");
        };
        return attachment;
    };
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {canvas("v1")}).ok());
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(2), {canvas("v1")}).ok());
    const Result<artifact::Header> third = artifact::write(vfs, kPath, eyeHeader(3), {canvas("v1")});
    REQUIRE(third.ok());
    CHECK(calls == 1);
    CHECK(third.value().revision == 3u);
    CHECK(third.value().files[0].path == "eye.r1.canvas.bin");
    CHECK(third.value().files[0].key == "v1");
    CHECK(artifact::validate(vfs, kPath).ok());

    REQUIRE(artifact::write(vfs, kPath, eyeHeader(4), {canvas("v2")}).ok());
    CHECK(calls == 2);

    // Klic sedi, ale soubor nekdo smazal -> zapise se znovu.
    REQUIRE(vfs.remove("/project/eye/eye.r4.canvas.bin"));
    const Result<artifact::Header> fifth = artifact::write(vfs, kPath, eyeHeader(5), {canvas("v2")});
    REQUIRE(fifth.ok());
    CHECK(calls == 3);
    CHECK(fifth.value().files[0].path == "eye.r5.canvas.bin");
}

TEST_CASE("write: priloha, ktera prepisuje uz zapsane bajty (writeAt), ma otisk skutecneho obsahu") {
    io::MemVfs vfs;
    // Typicky tvar: hlavicka s delkou se doplni az po zapsani tela. Prubezne pocitany otisk
    // tim prestane platit a write() ho musi spocitat znovu z hotoveho souboru.
    artifact::Attachment patched;
    patched.name = "patched";
    patched.extension = ".bin";
    patched.write = [](io::IFileWriter& writer) -> Status {
        if (!writer.write("0000telo", 8)) return makeError(ErrorCode::Io, "write failed");
        if (!writer.writeAt(0, "LEN8", 4)) return makeError(ErrorCode::Io, "writeAt failed");
        return okStatus();
    };
    const Result<artifact::Header> written = artifact::write(vfs, kPath, eyeHeader(1), {patched, noteAttachment("LEN8telo")});
    REQUIRE(written.ok());
    CHECK(vfs.text("/project/eye/eye.r1.patched.bin") == "LEN8telo");
    // Stejny obsah zapsany najednou ma stejny otisk.
    CHECK(written.value().files[0].fingerprint == written.value().files[1].fingerprint);
    CHECK(written.value().files[0].bytes == 8u);
    CHECK(artifact::validate(vfs, kPath).ok());
}

TEST_CASE("write: otisk hlavicky se meni s obsahem i s revizi") {
    io::MemVfs vfs;
    const artifact::Header first = artifact::write(vfs, kPath, eyeHeader(1), {noteAttachment("a")}).take();
    const artifact::Header second = artifact::write(vfs, kPath, eyeHeader(1), {noteAttachment("a")}).take();
    const artifact::Header third = artifact::write(vfs, kPath, eyeHeader(2), {noteAttachment("a")}).take();
    // Stejny obsah, jina revize: cast za pomlckou je stejna.
    CHECK(first.fingerprint != second.fingerprint);
    CHECK(first.fingerprint.substr(first.fingerprint.find('-')) == second.fingerprint.substr(second.fingerprint.find('-')));
    // Jina data: jina i cast za pomlckou.
    CHECK(second.fingerprint.substr(second.fingerprint.find('-')) != third.fingerprint.substr(third.fingerprint.find('-')));
}

TEST_CASE("write: neplatne vstupy se odmitnou driv, nez se cokoli zapise") {
    io::MemVfs vfs;
    artifact::Header no_format = eyeHeader();
    no_format.format.clear();
    CHECK(artifact::write(vfs, kPath, no_format).error().code == ErrorCode::InvalidArgument);
    artifact::Header no_version = eyeHeader();
    no_version.version = 0;
    CHECK(artifact::write(vfs, kPath, no_version).error().code == ErrorCode::InvalidArgument);
    artifact::Header bad_data = eyeHeader();
    bad_data.data = io::Json::array();
    CHECK(artifact::write(vfs, kPath, bad_data).error().code == ErrorCode::InvalidArgument);
    artifact::Header big_data = eyeHeader();
    big_data.data["text"] = std::string(artifact::kHeaderSizeLimit, 'x');
    CHECK(artifact::write(vfs, kPath, big_data).error().code == ErrorCode::InvalidArgument);

    artifact::Attachment bad_name = noteAttachment("x");
    bad_name.name = "../utek";
    CHECK(artifact::write(vfs, kPath, eyeHeader(), {bad_name}).error().code == ErrorCode::InvalidArgument);
    artifact::Attachment bad_extension = noteAttachment("x");
    bad_extension.extension = "/txt";
    CHECK(artifact::write(vfs, kPath, eyeHeader(), {bad_extension}).error().code == ErrorCode::InvalidArgument);
    CHECK(artifact::write(vfs, kPath, eyeHeader(), {noteAttachment("x"), noteAttachment("y")}).error().code == ErrorCode::InvalidArgument);
    artifact::Attachment no_function = noteAttachment("x");
    no_function.write = nullptr;
    CHECK(artifact::write(vfs, kPath, eyeHeader(), {no_function}).error().code == ErrorCode::InvalidArgument);

    CHECK(vfs.commitLog().empty());
    CHECK(artifact::readHeader(vfs, kPath).error().code == ErrorCode::NotFound);

    // Artefakt bez priloh je v poradku.
    CHECK(artifact::write(vfs, kPath, eyeHeader()).ok());
}

TEST_CASE("write: poskozena hlavicka - novy zapis navaze cislem revize podle jmen priloh") {
    io::MemVfs vfs;
    for (int round = 1; round <= 3; ++round) REQUIRE(artifact::write(vfs, kPath, eyeHeader(round), {noteAttachment("x" + std::to_string(round))}).ok());
    vfs.addText(kPath, "{ poskozeno");
    CHECK(artifact::readHeader(vfs, kPath).error().code == ErrorCode::Format);
    CHECK(artifact::open(vfs, kPath).error().code == ErrorCode::Format);
    CHECK(artifact::validate(vfs, kPath).code == ErrorCode::Format);

    const Result<artifact::Header> repaired = artifact::write(vfs, kPath, eyeHeader(4), {noteAttachment("x4")});
    REQUIRE(repaired.ok());
    CHECK(repaired.value().revision == 4u);
    CHECK(artifact::validate(vfs, kPath).ok());
}

TEST_CASE("validate: poskozena, zkracena a chybejici priloha i rucne zmenena hlavicka") {
    io::MemVfs vfs;
    REQUIRE(artifact::write(vfs, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("ahoj svete")}).ok());
    const std::string note_path = "/project/eye/eye.r1.note.txt";
    const std::string header_text = vfs.text(kPath);
    REQUIRE(artifact::validate(vfs, kPath).ok());

    // Jeden zmeneny bajt (stejna velikost): readHeader i open projdou, validate ne.
    vfs.addText(note_path, "ahoj svetE");
    CHECK(artifact::readHeader(vfs, kPath).ok());
    CHECK(artifact::open(vfs, kPath).ok());
    const Status damaged = artifact::validate(vfs, kPath);
    CHECK(damaged.code == ErrorCode::Format);
    CHECK(damaged.message.find("eye.r1.note.txt is damaged") != std::string::npos);

    // Zkracena priloha: pozna to uz open (velikost nesedi s hlavickou).
    vfs.addText(note_path, "ahoj");
    const Result<artifact::Snapshot> truncated = artifact::open(vfs, kPath);
    CHECK(truncated.error().code == ErrorCode::Format);
    CHECK(truncated.error().message.find("has 4 bytes, the header says 10") != std::string::npos);

    // Chybejici priloha.
    REQUIRE(vfs.remove(note_path));
    const Result<artifact::Snapshot> missing = artifact::open(vfs, kPath);
    CHECK(missing.error().code == ErrorCode::NotFound);
    CHECK(missing.error().message.find("eye.r1.note.txt") != std::string::npos);
    CHECK(artifact::validate(vfs, kPath).code == ErrorCode::NotFound);

    // Rucne zmenena data v hlavicce (prilohy v poradku): otisk hlavicky nesedi.
    vfs.addText(note_path, "ahoj svete");
    REQUIRE(artifact::validate(vfs, kPath).ok());
    std::string edited = header_text;
    const size_t at = edited.find("\"counter\": 1");
    REQUIRE(at != std::string::npos);
    edited.replace(at, 12, "\"counter\": 2");
    vfs.addText(kPath, edited);
    const Status changed = artifact::validate(vfs, kPath);
    CHECK(changed.code == ErrorCode::Format);
    CHECK(changed.message.find("header was changed") != std::string::npos);

    // Poskozeny binarni JSON v priloze: cteni prilohy vrati Format.
    vfs.addText(kPath, header_text);
    const std::string values_path = "/project/eye/eye.r1.values.msgpack";
    std::vector<uint8_t> bytes = *vfs.file(values_path);
    bytes[0] = 0xc1;   // v MessagePacku nepouzity kod
    vfs.addFile(values_path, bytes);
    const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
    REQUIRE(snapshot.ok());
    CHECK(artifact::readJsonAttachment(snapshot.value(), "values").error().code == ErrorCode::Format);
}

namespace {

// Vfs, ktery po otevreni hlavicky pro cteni zavola funkci - tim se da presne nacasovat
// zapisovatel mezi ctenarovo cteni hlavicky a otevreni priloh.
class InterleavingVfs final : public io::Vfs {
public:
    explicit InterleavingVfs(io::MemVfs& inner) : inner_(inner) {}
    std::function<void()> after_header_read;

    std::shared_ptr<io::IFileHandle> openRead(const std::string& path, std::string* err = nullptr) override {
        std::shared_ptr<io::IFileHandle> handle = inner_.openRead(path, err);
        if (path == kPath && after_header_read) {
            const std::function<void()> callback = std::move(after_header_read);
            after_header_read = nullptr;   // jen jednou
            callback();
        }
        return handle;
    }
    io::Stat stat(const std::string& path) override { return inner_.stat(path); }
    std::vector<io::DirEntry> list(const std::string& dir) override { return inner_.list(dir); }
    std::unique_ptr<io::IFileWriter> openWrite(const std::string& path, std::string* err = nullptr) override { return inner_.openWrite(path, err); }
    bool makeDirs(const std::string& dir) override { return inner_.makeDirs(dir); }
    bool remove(const std::string& path) override { return inner_.remove(path); }
    std::string parent(const std::string& path) override { return inner_.parent(path); }
    std::string filename(const std::string& path) override { return inner_.filename(path); }
    std::string join(const std::string& dir, const std::string& name) override { return inner_.join(dir, name); }
    std::string normalize(const std::string& path) override { return inner_.normalize(path); }
    bool isUnder(const std::string& root, const std::string& path) override { return inner_.isUnder(root, path); }
    std::string cwd() override { return inner_.cwd(); }

private:
    io::MemVfs& inner_;
};

}  // namespace

TEST_CASE("open: zapisovatel postoupi o dve revize mezi ctenim hlavicky a priloh -> ctenar dostane novou revizi") {
    io::MemVfs memory;
    InterleavingVfs vfs(memory);
    REQUIRE(artifact::write(memory, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("jedna")}).ok());

    // Ctenar precte hlavicku revize 1; nez otevre prilohy, probehnou revize 2 a 3 a prilohy
    // revize 1 se uklidi.
    vfs.after_header_read = [&] {
        REQUIRE(artifact::write(memory, kPath, eyeHeader(2), {valuesAttachment(2.0f), noteAttachment("dve")}).ok());
        REQUIRE(artifact::write(memory, kPath, eyeHeader(3), {valuesAttachment(3.0f), noteAttachment("tri")}).ok());
        REQUIRE(memory.file("/project/eye/eye.r1.note.txt") == nullptr);
    };
    const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
    REQUIRE(snapshot.ok());
    CHECK(snapshot.value().header.revision == 3u);
    CHECK(firstValue(snapshot.value()) == 3.0f);
    const std::vector<uint8_t> note = artifact::readAttachmentBytes(snapshot.value(), "note").take();
    CHECK(std::string(note.begin(), note.end()) == "tri");
}

TEST_CASE("open: zapisovatel postoupi o jednu revizi -> ctenar dokonci starou revizi celou") {
    io::MemVfs memory;
    InterleavingVfs vfs(memory);
    REQUIRE(artifact::write(memory, kPath, eyeHeader(1), {valuesAttachment(1.0f), noteAttachment("jedna")}).ok());
    vfs.after_header_read = [&] {
        REQUIRE(artifact::write(memory, kPath, eyeHeader(2), {valuesAttachment(2.0f), noteAttachment("dve")}).ok());
    };
    const Result<artifact::Snapshot> snapshot = artifact::open(vfs, kPath);
    REQUIRE(snapshot.ok());
    CHECK(snapshot.value().header.revision == 1u);
    CHECK(firstValue(snapshot.value()) == 1.0f);

    // Otevrene prilohy ziji dal, i kdyz je zapisovatel mezitim smaze.
    REQUIRE(artifact::write(memory, kPath, eyeHeader(3), {valuesAttachment(3.0f), noteAttachment("tri")}).ok());
    REQUIRE(memory.file("/project/eye/eye.r1.note.txt") == nullptr);
    const std::vector<uint8_t> note = artifact::readAttachmentBytes(snapshot.value(), "note").take();
    CHECK(std::string(note.begin(), note.end()) == "jedna");
}
