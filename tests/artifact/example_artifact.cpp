// @component artifact-tests
// @purpose   Prekladany priklad ze stranky docs/api/artifact.md (kod mezi znackami je v dokumentaci).
// @depends   artifact, io, core
#include <doctest.h>

#include <ithaca/io/mem_vfs.h>

// [example]
#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/throttled_writer.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/core/result.h>
#include <ithaca/io/ndarray.h>

#include <string>
#include <utility>
#include <vector>

// Dva moduly spojene JEN souborem. Modul "tracking" prubezne zapisuje body obliceje, modul
// "fit" jeho vystup sleduje, cte a zapisuje vlastni vysledek s odkazem na vstup.

// --- modul A: zapisovatel ---------------------------------------------------------------------

// Stav sluzby modulu tracking (uvnitr modulu se predava v pameti).
struct TrackingState {
    std::vector<float> points_xy;   // x0, y0, x1, y1, ...
    int frames_done = 0;
};

// Pripravi hlavicku a prilohu z aktualniho stavu. Vola se jen kdyz se opravdu zapisuje.
ithaca::artifact::ThrottledWriter::MakeFn makeTrackingArtifact(const TrackingState& state) {
    return [&state](ithaca::artifact::Header& header, std::vector<ithaca::artifact::Attachment>& attachments) -> ithaca::Status {
        namespace io = ithaca::io;
        header.format = "ithaca-head-tracking";
        header.version = 1;
        header.producer.module = "tracking";
        header.producer.app = "ithaca-editor";
        header.data["frames_done"] = state.frames_done;   // jen mala metadata

        // Velka data patri do prilohy: pole {dtype, shape, data} v binarnim JSON.
        io::NdArray points = io::makeArray<float>({state.points_xy.size() / 2, 2}, state.points_xy.data(), state.points_xy.size());
        ithaca::Result<io::Json> points_json = io::arrayToJson(std::move(points));
        if (!points_json.ok()) return points_json.error();
        io::Json body;
        body["points"] = points_json.take();
        attachments.push_back(ithaca::artifact::jsonAttachment("points", std::move(body)));
        return ithaca::okStatus();
    };
}

// Jedna iterace sluzby: spocita dalsi snimek a nabidne stav k zapisu. Zapisovac sam ohlida,
// aby se nezapisovalo casteji nez jednou za 2 s.
ithaca::Status trackingIteration(TrackingState& state, ithaca::artifact::ThrottledWriter& writer) {
    state.frames_done += 1;
    state.points_xy.push_back(static_cast<float>(state.frames_done));
    state.points_xy.push_back(static_cast<float>(state.frames_done) * 0.5f);
    return writer.offer(makeTrackingArtifact(state));
}

// --- modul B: ctenar ----------------------------------------------------------------------------

// Zpracuje jednu zmenu vstupu: overi format, precte prilohu z TEZE revize jako hlavicku a zapise
// vlastni vystup. Rozpracovany vstup -> rozpracovany vystup.
ithaca::Status fitFromTracking(ithaca::io::Vfs& vfs, const std::string& tracking_path, const std::string& fit_path) {
    namespace artifact = ithaca::artifact;
    namespace io = ithaca::io;

    // Hlavicka + otevrene prilohy z jedne revize (i kdyz zapisovatel prave prepisuje).
    ithaca::Result<artifact::Snapshot> input = artifact::open(vfs, tracking_path);
    if (!input.ok()) return input.error();

    // Jiny format nebo neznama verze = jasna chyba, ne tichy nesmysl.
    const artifact::ArtifactType expected{"ithaca-head-tracking", 1, 1};
    ithaca::Status status = artifact::checkType(input.value().header, expected);
    if (!status.ok()) return status;

    ithaca::Result<io::Json> body = artifact::readJsonAttachment(input.value(), "points");
    if (!body.ok()) return body.error();
    if (!body.value().contains("points")) return ithaca::makeError(ithaca::ErrorCode::Format, "tracking artifact has no points");
    ithaca::Result<io::NdArray> points = io::arrayFromJson(std::move(body.value()["points"]));
    if (!points.ok()) return points.error();

    // Vypocet modulu (tady jen pocet bodu).
    artifact::Header output;
    output.format = "ithaca-head-fit";
    output.version = 1;
    output.producer.module = "fit";
    output.status = input.value().header.status;   // draft vstup -> draft vystup
    output.inputs.push_back(artifact::makeInputRef("tracking", tracking_path, input.value().header));
    output.data["points_used"] = points.value().shape.empty() ? 0 : points.value().shape[0];

    ithaca::Result<artifact::Header> written = artifact::write(vfs, fit_path, std::move(output));
    return written.ok() ? ithaca::okStatus() : written.error();
}

// Smycka modulu B: vyzvedne zmeny (neblokuje - smi se volat i z GUI vlakna) a na kazdou reaguje.
// Vraci pocet zpracovanych zmen.
int fitPump(ithaca::io::Vfs& vfs, ithaca::artifact::Watcher& watcher, const std::string& fit_path) {
    int handled = 0;
    ithaca::artifact::Change change;
    while (watcher.poll(change)) {
        if (change.kind != ithaca::artifact::ChangeKind::Updated) continue;   // smazany / poskozeny vstup: neni z ceho pocitat
        if (fitFromTracking(vfs, change.path, fit_path).ok()) ++handled;
    }
    return handled;
}

// Je vystup modulu B aktualni? Jen z hlavicek, nic se nepocita.
ithaca::artifact::Freshness fitFreshness(ithaca::io::Vfs& vfs, const std::string& tracking_path, const std::string& fit_path) {
    namespace artifact = ithaca::artifact;
    const ithaca::Result<artifact::Header> output = artifact::readHeader(vfs, fit_path);
    const ithaca::Result<artifact::Header> tracking = artifact::readHeader(vfs, tracking_path);
    return artifact::freshness(output.ok() ? &output.value() : nullptr,
                               {{"tracking", tracking.ok() ? &tracking.value() : nullptr}});
}
// [/example]

TEST_CASE("priklad artifact: dva moduly spojene jen souborem") {
    namespace artifact = ithaca::artifact;
    ithaca::io::MemVfs vfs;
    const std::string tracking_path = "/project/tracking/tracking.artifact.json";
    const std::string fit_path = "/project/fit/fit.artifact.json";

    uint64_t now_ms = 0;
    TrackingState state;
    artifact::ThrottledWriter writer(vfs, tracking_path, 2000, [&] { return now_ms; });
    artifact::Watcher watcher(vfs, 3600 * 1000);   // v testu se pta jen na vyzadani (scanNow)
    watcher.watch(tracking_path);

    CHECK(fitFreshness(vfs, tracking_path, fit_path) == artifact::Freshness::Missing);

    // Prvni iterace se zapise hned; modul B na ni zareaguje.
    REQUIRE(trackingIteration(state, writer).ok());
    watcher.scanNow();
    CHECK(fitPump(vfs, watcher, fit_path) == 1);
    CHECK(fitFreshness(vfs, tracking_path, fit_path) == artifact::Freshness::Fresh);
    CHECK(artifact::readHeader(vfs, fit_path).value().data["points_used"] == 1);
    CHECK(artifact::readHeader(vfs, fit_path).value().status == artifact::State::Draft);

    // Dalsi iterace behem 2 s se nezapisuji: modul B nema co delat a jeho vystup je stale aktualni.
    for (int i = 0; i < 5; ++i) {
        now_ms += 100;
        REQUIRE(trackingIteration(state, writer).ok());
    }
    watcher.scanNow();
    CHECK(fitPump(vfs, watcher, fit_path) == 0);
    CHECK(writer.revision() == 1u);

    // Po 2 s se zapise posledni stav; vystup B je do prepoctu zastaraly.
    now_ms = 2000;
    REQUIRE(writer.tick().ok());
    CHECK(writer.revision() == 2u);
    CHECK(fitFreshness(vfs, tracking_path, fit_path) == artifact::Freshness::Stale);
    watcher.scanNow();
    CHECK(fitPump(vfs, watcher, fit_path) == 1);
    CHECK(fitFreshness(vfs, tracking_path, fit_path) == artifact::Freshness::Fresh);
    CHECK(artifact::readHeader(vfs, fit_path).value().data["points_used"] == 6);

    // Konec prace modulu A: final. Modul B vyda take final.
    REQUIRE(writer.flushFinal(makeTrackingArtifact(state)).ok());
    watcher.scanNow();
    CHECK(fitPump(vfs, watcher, fit_path) == 1);
    CHECK(artifact::readHeader(vfs, fit_path).value().status == artifact::State::Final);
    CHECK(artifact::validate(vfs, tracking_path).ok());
    CHECK(artifact::validate(vfs, fit_path).ok());

    // Soubor jineho formatu na miste vstupu -> jasna chyba.
    artifact::Header other;
    other.format = "ithaca-something-else";
    other.version = 1;
    REQUIRE(artifact::write(vfs, tracking_path, other).ok());
    const ithaca::Status wrong = fitFromTracking(vfs, tracking_path, fit_path);
    CHECK(wrong.code == ithaca::ErrorCode::Format);
    CHECK(fitFreshness(vfs, tracking_path, fit_path) == artifact::Freshness::Invalid);
}
