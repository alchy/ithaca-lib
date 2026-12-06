// @component artifact-tests
// @purpose   Protejsek krizoveho testu soubehu v C++: zapisovatel nebo ctenar artefaktu nad skutecnymi soubory (druhou stranu dela Python).
// @depends   artifact, io
//
// Test soubehu dvou PROCESU a dvou IMPLEMENTACI: jeden proces artefakt prepisuje, druhy ho cte.
// Stejny protokol ma python/tests/cross_peer.py; dvojici spousti python/tests/cross_run.py.
//
//   ithaca_artifact_cross_peer write <slozka> <stop-soubor>
//       Prepisuje <slozka>/shared.artifact.json: kolo r ma v hlavicce data.round = r a ve trech
//       prilohach totez cislo. Kdyz se objevi stop-soubor, zapise posledni revizi se stavem
//       final a skonci.
//   ithaca_artifact_cross_peer read <slozka> <stop-soubor> <min-cteni>
//       Cte artefakt pres artifact::open a u kazdeho cteni overi, ze hlavicka i VSECHNY prilohy
//       jsou z tehoz kola a sedi otisky. Po <min-cteni> shodnych ctenich z dost ruznych revizi
//       vytvori stop-soubor a docte do stavu final.
// Navratovy kod: 0 = v poradku, 1 = nekonzistentni cteni nebo chyba, 3 = vyprsel cas.
#include <ithaca/artifact/artifact.h>
#include <ithaca/io/hash.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace ithaca;

namespace {

constexpr int kTimeoutSeconds = 90;
// Ctenar chce videt aspon tolik ruznych revizi (jinak by test prosel i nad stojicim souborem).
constexpr size_t kMinDistinctRevisions = 100;

using Clock = std::chrono::steady_clock;

bool timedOut(Clock::time_point start) { return Clock::now() - start > std::chrono::seconds(kTimeoutSeconds); }

void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// Delka pole "a" v danem kole (meni se, aby se menila i velikost prilohy).
size_t lengthA(uint64_t round) { return static_cast<size_t>(round % 7) + 1; }

// Text holeho souboru "raw" v danem kole.
std::string rawText(uint64_t round) {
    std::string text;
    for (int i = 0; i < 4; ++i) text += std::to_string(round) + "\n";
    return text;
}

Status writeRound(io::Vfs& vfs, const std::string& path, uint64_t round, bool final_state) {
    artifact::Header header;
    header.format = "ithaca-cross-test";
    header.version = 1;
    header.status = final_state ? artifact::State::Final : artifact::State::Draft;
    header.producer.module = "cross-peer-cpp";
    header.data["round"] = round;

    const std::vector<int32_t> values_a(lengthA(round), static_cast<int32_t>(round));
    io::Json a = io::Json::object();
    a["round"] = round;
    a["values"] = io::arrayToJson(io::makeArray<int32_t>({values_a.size()}, values_a.data(), values_a.size())).take();
    const std::vector<double> values_b(64, static_cast<double>(round));
    io::Json b = io::Json::object();
    b["values"] = io::arrayToJson(io::makeArray<double>({values_b.size()}, values_b.data(), values_b.size())).take();
    const std::string raw = rawText(round);

    const Result<artifact::Header> written = artifact::write(
        vfs, path, header,
        {artifact::jsonAttachment("a", std::move(a)), artifact::jsonAttachment("b", std::move(b)),
         artifact::bytesAttachment("raw", ".bin", std::vector<uint8_t>(raw.begin(), raw.end()))});
    return written.ok() ? okStatus() : written.error();
}

int runWriter(const std::string& dir, const std::string& stop_file) {
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = vfs.join(dir, "shared.artifact.json");
    const Clock::time_point start = Clock::now();
    uint64_t round = 0;
    while (vfs.stat(stop_file).kind != io::FileKind::File) {
        if (timedOut(start)) {
            std::fprintf(stderr, "writer: timeout after %llu rounds\n", static_cast<unsigned long long>(round));
            return 3;
        }
        const Status status = writeRound(vfs, path, ++round, false);
        if (!status.ok()) {
            std::fprintf(stderr, "writer: %s\n", errorText(status).c_str());
            return 1;
        }
        sleepMs(1);
    }
    const Status status = writeRound(vfs, path, ++round, true);
    if (!status.ok()) {
        std::fprintf(stderr, "writer: %s\n", errorText(status).c_str());
        return 1;
    }
    std::printf("writer(cpp): rounds=%llu\n", static_cast<unsigned long long>(round));
    return 0;
}

// Overi jedno otevrene cteni; prazdny retezec = v poradku, jinak popis nesouladu.
std::string checkSnapshot(const artifact::Snapshot& snapshot) {
    const artifact::Header& header = snapshot.header;
    if (!header.data.contains("round") || !header.data["round"].is_number_integer()) return "header has no data.round";
    const uint64_t round = header.data["round"].get<uint64_t>();
    const std::string at = " (revision " + std::to_string(header.revision) + ", round " + std::to_string(round) + ")";
    if (header.files.size() != 3u) return "header lists " + std::to_string(header.files.size()) + " attachments" + at;
    if (artifact::contentFingerprint(header) != header.fingerprint) return "header fingerprint does not match" + at;

    // Otisky priloh: bajty, ktere ctenar opravdu precetl, musi odpovidat hlavicce.
    for (const artifact::OpenFile& file : snapshot.files) {
        uint32_t crc = 0;
        if (!io::crcOfHandle(*file.handle, crc)) return "cannot read " + file.ref.path + at;
        if (io::hashHex(crc) != file.ref.fingerprint) return "attachment " + file.ref.path + " does not match its fingerprint" + at;
    }

    Result<io::Json> a = artifact::readJsonAttachment(snapshot, "a");
    if (!a.ok()) return errorText(a.error()) + at;
    if (a.value().value("round", uint64_t{0}) != round) return "attachment a is from another round" + at;
    Result<io::NdArray> a_array = io::arrayFromJson(std::move(a.value()["values"]));
    if (!a_array.ok()) return errorText(a_array.error()) + at;
    const Result<std::vector<int32_t>> a_values = io::arrayValues<int32_t>(a_array.value());
    if (!a_values.ok() || a_values.value().size() != lengthA(round)) return "attachment a has a wrong length" + at;
    for (const int32_t value : a_values.value()) {
        if (value != static_cast<int32_t>(round)) return "attachment a holds values of another round" + at;
    }

    Result<io::Json> b = artifact::readJsonAttachment(snapshot, "b");
    if (!b.ok()) return errorText(b.error()) + at;
    Result<io::NdArray> b_array = io::arrayFromJson(std::move(b.value()["values"]));
    if (!b_array.ok()) return errorText(b_array.error()) + at;
    const Result<std::vector<double>> b_values = io::arrayValues<double>(b_array.value());
    if (!b_values.ok() || b_values.value().size() != 64u) return "attachment b has a wrong length" + at;
    for (const double value : b_values.value()) {
        if (value != static_cast<double>(round)) return "attachment b holds values of another round" + at;
    }

    const Result<std::vector<uint8_t>> raw = artifact::readAttachmentBytes(snapshot, "raw");
    if (!raw.ok()) return errorText(raw.error()) + at;
    if (std::string(raw.value().begin(), raw.value().end()) != rawText(round)) return "attachment raw is from another round" + at;
    return {};
}

int runReader(const std::string& dir, const std::string& stop_file, size_t min_reads) {
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = vfs.join(dir, "shared.artifact.json");
    const Clock::time_point start = Clock::now();
    size_t reads = 0;
    size_t busy = 0;
    uint64_t last_revision = 0;
    std::set<uint64_t> revisions;
    bool stop_requested = false;

    for (;;) {
        if (timedOut(start)) {
            std::fprintf(stderr, "reader: timeout (reads=%zu, distinct revisions=%zu, busy=%zu)\n", reads, revisions.size(), busy);
            return 3;
        }
        const Result<artifact::Snapshot> snapshot = artifact::open(vfs, path);
        if (!snapshot.ok()) {
            // Hlavicka jeste neni (zapisovatel nezacal) nebo zapisovatel predbiha: zkusit znovu.
            const bool not_yet = snapshot.error().code == ErrorCode::NotFound && reads == 0;
            if (not_yet || snapshot.error().code == ErrorCode::Busy) {
                if (!not_yet) ++busy;
                sleepMs(1);
                continue;
            }
            std::fprintf(stderr, "reader: INCONSISTENT: %s\n", errorText(snapshot.error()).c_str());
            return 1;
        }
        const std::string problem = checkSnapshot(snapshot.value());
        if (!problem.empty()) {
            std::fprintf(stderr, "reader: INCONSISTENT: %s\n", problem.c_str());
            return 1;
        }
        const uint64_t revision = snapshot.value().header.revision;
        if (revision < last_revision) {
            std::fprintf(stderr, "reader: INCONSISTENT: revision went back from %llu to %llu\n",
                         static_cast<unsigned long long>(last_revision), static_cast<unsigned long long>(revision));
            return 1;
        }
        last_revision = revision;
        revisions.insert(revision);
        ++reads;

        if (!stop_requested && reads >= min_reads && revisions.size() >= kMinDistinctRevisions) {
            const Status status = io::writeText(vfs, stop_file, "stop\n");
            if (!status.ok()) {
                std::fprintf(stderr, "reader: %s\n", errorText(status).c_str());
                return 1;
            }
            stop_requested = true;
        }
        if (stop_requested && snapshot.value().header.status == artifact::State::Final) break;
    }
    std::printf("reader(cpp): consistent reads=%zu, distinct revisions=%zu, busy=%zu, last revision=%llu\n", reads,
                revisions.size(), busy, static_cast<unsigned long long>(last_revision));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "write" && argc == 4) return runWriter(argv[2], argv[3]);
    if (mode == "read" && argc == 5) return runReader(argv[2], argv[3], static_cast<size_t>(std::atoi(argv[4])));
    std::fputs("usage: ithaca_artifact_cross_peer write <folder> <stop-file>\n"
               "       ithaca_artifact_cross_peer read <folder> <stop-file> <min-reads>\n", stderr);
    return 2;
}
