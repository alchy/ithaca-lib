// @component artifact-tests
// @purpose   Test ThrottledWriter s falesnymi hodinami: odstup zapisu, odlozeny posledni stav, final, chyby.
// @depends   artifact, io
#include <doctest.h>

#include <ithaca/artifact/throttled_writer.h>
#include <ithaca/io/mem_vfs.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

const std::string kPath = "/project/fit/fit.artifact.json";

// Stav "sluzby": cislo iterace, ktere se zapisuje do artefaktu, a pocitadlo volani make.
struct Service {
    int iteration = 0;
    int make_calls = 0;

    artifact::ThrottledWriter::MakeFn make() {
        return [this](artifact::Header& header, std::vector<artifact::Attachment>& attachments) {
            ++make_calls;
            header.format = "ithaca-head-fit";
            header.version = 1;
            header.data["iteration"] = iteration;   // cte se stav platny V OKAMZIKU ZAPISU
            const std::string text = "iterace " + std::to_string(iteration);
            attachments.push_back(artifact::bytesAttachment("state", ".txt", std::vector<uint8_t>(text.begin(), text.end())));
            return okStatus();
        };
    }
};

int iterationOnDisk(io::MemVfs& vfs) { return artifact::readHeader(vfs, kPath).value().data["iteration"].get<int>(); }

}  // namespace

TEST_CASE("throttled_writer: vychozi odstup jsou 2 sekundy") {
    CHECK(artifact::ThrottledWriter::kDefaultIntervalMs == 2000);
}

TEST_CASE("throttled_writer: prvni nabidka se zapise hned, dalsi az po odstupu") {
    io::MemVfs vfs;
    uint64_t now_ms = 1000;
    Service service;
    artifact::ThrottledWriter writer(vfs, kPath, 2000, [&] { return now_ms; });
    CHECK(writer.revision() == 0u);
    CHECK_FALSE(writer.pending());

    service.iteration = 1;
    REQUIRE(writer.offer(service.make()).ok());
    CHECK(writer.revision() == 1u);
    CHECK(writer.writeCount() == 1u);
    CHECK_FALSE(writer.pending());
    CHECK(iterationOnDisk(vfs) == 1);
    CHECK(artifact::readHeader(vfs, kPath).value().status == artifact::State::Draft);

    // 50 iteraci behem 1,9 s: nic se nezapise a make se nevola (data se zbytecne nepripravuji).
    for (int i = 2; i <= 51; ++i) {
        now_ms += 38;
        service.iteration = i;
        REQUIRE(writer.offer(service.make()).ok());
    }
    CHECK(now_ms == 1000 + 50 * 38);
    CHECK(writer.writeCount() == 1u);
    CHECK(service.make_calls == 1);
    CHECK(writer.pending());
    CHECK(iterationOnDisk(vfs) == 1);

    // Tesne pred uplynutim odstupu tick nezapise, presne na hranici ano.
    now_ms = 1000 + 1999;
    REQUIRE(writer.tick().ok());
    CHECK(writer.writeCount() == 1u);
    now_ms = 1000 + 2000;
    REQUIRE(writer.tick().ok());
    CHECK(writer.writeCount() == 2u);
    CHECK(writer.revision() == 2u);
    CHECK_FALSE(writer.pending());
    CHECK(iterationOnDisk(vfs) == 51);   // zapsal se POSLEDNI stav, ne prvni odlozeny
    CHECK(service.make_calls == 2);

    // Bez odlozeneho stavu tick nic nedela, ani po dlouhe dobe.
    now_ms += 60000;
    REQUIRE(writer.tick().ok());
    CHECK(writer.writeCount() == 2u);
}

TEST_CASE("throttled_writer: nabidka po uplynuti odstupu se zapise hned") {
    io::MemVfs vfs;
    uint64_t now_ms = 0;
    Service service;
    artifact::ThrottledWriter writer(vfs, kPath, 2000, [&] { return now_ms; });
    for (int i = 1; i <= 5; ++i) {
        service.iteration = i;
        REQUIRE(writer.offer(service.make()).ok());
        CHECK(writer.writeCount() == static_cast<uint64_t>(i));
        CHECK(iterationOnDisk(vfs) == i);
        now_ms += 2000;
    }
}

TEST_CASE("throttled_writer: za 10 sekund prace s iteraci kazdych 100 ms vznikne 6 prubeznych zapisu a posledni stav je na disku") {
    io::MemVfs vfs;
    uint64_t now_ms = 0;
    Service service;
    artifact::ThrottledWriter writer(vfs, kPath, 2000, [&] { return now_ms; });
    for (int i = 1; i <= 100; ++i) {
        service.iteration = i;
        REQUIRE(writer.offer(service.make()).ok());
        now_ms += 100;
        REQUIRE(writer.tick().ok());
    }
    CHECK(writer.writeCount() == 6u);   // casy 0, 2000, 4000, 6000, 8000 a 10000 (misto 100 zapisu)
    REQUIRE(writer.flushFinal(service.make()).ok());
    CHECK(writer.writeCount() == 7u);
    CHECK(iterationOnDisk(vfs) == 100);
    CHECK(artifact::readHeader(vfs, kPath).value().status == artifact::State::Final);
    CHECK(artifact::validate(vfs, kPath).ok());
}

TEST_CASE("throttled_writer: flush zapise odlozeny stav hned, flushFinal vzdy a se statusem final") {
    io::MemVfs vfs;
    uint64_t now_ms = 0;
    Service service;
    artifact::ThrottledWriter writer(vfs, kPath, 2000, [&] { return now_ms; });

    REQUIRE(writer.flush().ok());          // nic neceka -> nic se nestane
    CHECK(writer.writeCount() == 0u);

    service.iteration = 1;
    REQUIRE(writer.offer(service.make()).ok());
    service.iteration = 2;
    now_ms = 10;
    REQUIRE(writer.offer(service.make()).ok());
    CHECK(writer.pending());
    REQUIRE(writer.flush().ok());
    CHECK_FALSE(writer.pending());
    CHECK(iterationOnDisk(vfs) == 2);
    CHECK(artifact::readHeader(vfs, kPath).value().status == artifact::State::Draft);

    service.iteration = 3;
    now_ms = 20;
    REQUIRE(writer.offer(service.make()).ok());   // odlozeno
    service.iteration = 4;
    REQUIRE(writer.flushFinal(service.make()).ok());
    CHECK_FALSE(writer.pending());                // odlozeny stav nahrazen konecnym
    CHECK(iterationOnDisk(vfs) == 4);
    CHECK(writer.lastHeader().status == artifact::State::Final);
    CHECK(writer.lastHeader().revision == writer.revision());
    CHECK(writer.revision() == 3u);
}

TEST_CASE("throttled_writer: chyba z make nebo ze zapisu se vrati a stav zustane odlozeny") {
    io::MemVfs vfs;
    uint64_t now_ms = 0;
    Service service;
    artifact::ThrottledWriter writer(vfs, kPath, 2000, [&] { return now_ms; });

    // Chyba z make.
    const Status failed = writer.offer([](artifact::Header&, std::vector<artifact::Attachment>&) {
        return makeError(ErrorCode::Cancelled, "nothing to write yet");
    });
    CHECK(failed.code == ErrorCode::Cancelled);
    CHECK(writer.writeCount() == 0u);
    CHECK(writer.pending());

    // Chyba disku: hlavicka nejde zapsat.
    vfs.setCommitHook([](const std::string& path) { return path != kPath; });
    service.iteration = 1;
    CHECK(writer.offer(service.make()).code == ErrorCode::Io);
    CHECK(writer.pending());
    CHECK(writer.revision() == 0u);

    // Disk se vzpamatuje: dalsi tick stav zapise (odstup se pocita od posledniho USPESNEHO zapisu).
    vfs.setCommitHook(nullptr);
    REQUIRE(writer.tick().ok());
    CHECK_FALSE(writer.pending());
    CHECK(iterationOnDisk(vfs) == 1);

    CHECK(writer.offer(nullptr).code == ErrorCode::InvalidArgument);
    CHECK(writer.flushFinal(nullptr).code == ErrorCode::InvalidArgument);
    REQUIRE(writer.flush().ok());   // uklid pred koncem testu (nic neceka)
}

TEST_CASE("throttled_writer: nulovy odstup zapisuje kazdou nabidku") {
    io::MemVfs vfs;
    Service service;
    artifact::ThrottledWriter writer(vfs, kPath, 0, [] { return uint64_t{5}; });
    for (int i = 1; i <= 3; ++i) {
        service.iteration = i;
        REQUIRE(writer.offer(service.make()).ok());
    }
    CHECK(writer.writeCount() == 3u);
}
