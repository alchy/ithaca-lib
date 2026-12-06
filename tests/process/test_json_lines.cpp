// @component process-tests
// @purpose   Test kodeku JSON Lines: rozbor vsech udalosti protokolu, radky mimo protokol, prikazy pro worker.
// @depends   process
#include <doctest.h>

#include <ithaca/process/json_lines.h>

#include <string>

using namespace ithaca;
using process::JobEvent;
using process::JobEventType;
using process::Json;

TEST_CASE("json lines: verze protokolu a navratove kody") {
    CHECK(std::string(process::kJobEventsProtocol) == "ithaca-job-events/1");
    CHECK(process::kExitOk == 0);
    CHECK(process::kExitInputError == 1);
    CHECK(process::kExitComputeError == 2);
    CHECK(process::kExitCancelled == 130);
}

TEST_CASE("json lines: hello s protokolem, schopnostmi a neznamym polem") {
    JobEvent event = process::parseEventLine(
        R"({"event":"hello","protocol":"ithaca-job-events/1","job":"fit_head","pid":4711,"worker_version":"0.1.0",)"
        R"("capabilities":{"device":"mlx","train":true,"models":["rtmw-x-l"]},"resumed":{"done":12}})");
    CHECK(event.type == JobEventType::Hello);
    CHECK(event.protocol == process::kJobEventsProtocol);
    CHECK(event.job == "fit_head");
    CHECK(event.pid == 4711);
    CHECK(event.worker_version == "0.1.0");
    CHECK(event.capabilities["device"] == "mlx");
    CHECK(event.capabilities["train"] == true);
    CHECK(event.raw["resumed"]["done"] == 12);          // pole, ktere knihovna nezna, je v `raw`
}

TEST_CASE("json lines: progress, log, state, ack, result, error") {
    JobEvent progress = process::parseEventLine(
        R"({"event":"progress","phase":"tracking","done":120,"total":1370,"message":"frame 120"})");
    CHECK(progress.type == JobEventType::Progress);
    CHECK(progress.phase == "tracking");
    CHECK(progress.done == 120);
    CHECK(progress.total == 1370);
    CHECK(progress.message == "frame 120");

    JobEvent log = process::parseEventLine(R"({"event":"log","level":"warning","message":"model loaded"})");
    CHECK(log.type == JobEventType::Log);
    CHECK(log.level == "warning");
    CHECK(log.message == "model loaded");
    CHECK(process::parseEventLine(R"({"event":"log","message":"x"})").level == "info");   // vychozi uroven

    JobEvent state = process::parseEventLine(
        R"({"event":"state","seq":2,"applied":41,"iteration":12,"data":{"error_pct_iod":2.4},"path":"/abs/state.msgpack"})");
    CHECK(state.type == JobEventType::State);
    CHECK(state.seq == 2);
    CHECK(state.applied == 41);
    CHECK(state.iteration == 12);
    CHECK(state.data["error_pct_iod"].get<double>() == doctest::Approx(2.4));
    CHECK(state.path == "/abs/state.msgpack");
    CHECK(state.applied_tag == 0);                       // doplni az WorkerProcess

    JobEvent ack = process::parseEventLine(R"({"event":"ack","id":41,"ok":true})");
    CHECK(ack.type == JobEventType::Ack);
    CHECK(ack.id == 41);
    CHECK(ack.ok);
    JobEvent nack = process::parseEventLine(R"({"event":"ack","id":42,"ok":false,"error":"unknown key"})");
    CHECK_FALSE(nack.ok);
    CHECK(nack.error == "unknown key");

    JobEvent result = process::parseEventLine(R"({"event":"result","path":"/abs/out/result.json","data":{"n":3}})");
    CHECK(result.type == JobEventType::Result);
    CHECK(result.path == "/abs/out/result.json");
    CHECK(result.data["n"] == 3);

    JobEvent error = process::parseEventLine(
        R"({"event":"error","code":"input_missing","message":"video not found","detail":"...","fatal":true})");
    CHECK(error.type == JobEventType::Error);
    CHECK(error.code == "input_missing");
    CHECK(error.message == "video not found");
    CHECK(error.detail == "...");
    CHECK(error.fatal);
}

TEST_CASE("json lines: radek mimo protokol neni chyba, je to text") {
    for (const char* line : {"", "   ", "plain text from a library", "{broken json", "[1,2,3]", "42",
                             R"({"no_event":true})", R"({"event":17})", R"({"event":"unknown_future_event","x":1})",
                             "pr\xc5\xaf" "b\xc4\x9b" "h: 12 %", "\xff\xfe invalid utf8 {"}) {
        JobEvent event = process::parseEventLine(line);
        CHECK(event.type == JobEventType::Text);
        CHECK(event.text == line);
    }
}

TEST_CASE("json lines: pole spatneho typu se ignoruje, nic nevyhodi vyjimku") {
    JobEvent event = process::parseEventLine(
        R"({"event":"progress","phase":7,"done":"many","total":-5,"message":null})");
    CHECK(event.type == JobEventType::Progress);
    CHECK(event.phase.empty());
    CHECK(event.done == 0);
    CHECK(event.total == -5);
    CHECK(event.message.empty());

    JobEvent state = process::parseEventLine(R"({"event":"state","seq":-1,"applied":2.5,"iteration":"x"})");
    CHECK(state.seq == 0);                               // zaporne cislo neni platne poradi
    CHECK(state.applied == 0);
    CHECK(state.iteration == 0);
    CHECK(state.data.is_null());

    JobEvent real = process::parseEventLine(R"({"event":"progress","done":3.9,"total":10.0})");
    CHECK(real.done == 3);                               // realne cislo se orizne
    CHECK(real.total == 10);
}

TEST_CASE("json lines: prikazy pro worker a jeden radek na prikaz") {
    Json set = process::makeSetCommand("anchor.chin_height.target", Json::array({0.0, -1.2, 0.4}));
    CHECK(set["cmd"] == "set");
    CHECK(set["key"] == "anchor.chin_height.target");
    CHECK(set["value"].size() == 3);

    Json sync = process::makeSyncCommand(Json{{"fit.cap_m", 0.003}});
    CHECK(sync["cmd"] == "sync");
    CHECK(sync["state"]["fit.cap_m"].get<double>() == doctest::Approx(0.003));

    Json request = process::makeRequestCommand("frame", Json{{"index", 90}, {"max_height", 540}});
    CHECK(request["cmd"] == "request");
    CHECK(request["what"] == "frame");
    CHECK(request["args"]["index"] == 90);

    for (const char* name : {"pause", "resume", "stop", "ping"}) {
        CHECK(process::makeSimpleCommand(name)["cmd"] == name);
    }

    // Radek nikdy neobsahuje zalomeni (ani kdyz je v retezci) a neplatne UTF-8 nevyhodi vyjimku.
    Json tricky = process::makeSetCommand("note", "two\nlines \xff");
    tricky["id"] = 7;
    const std::string line = process::encodeLine(tricky);
    CHECK(line.find('\n') == std::string::npos);
    JobEvent not_event = process::parseEventLine(line);  // prikaz neni udalost
    CHECK(not_event.type == JobEventType::Text);
    Json back = Json::parse(line, nullptr, false);
    REQUIRE(back.is_object());
    CHECK(back["id"] == 7);
    CHECK(back["cmd"] == "set");
}

TEST_CASE("json lines: jmena druhu udalosti") {
    CHECK(std::string(process::jobEventTypeName(JobEventType::Hello)) == "hello");
    CHECK(std::string(process::jobEventTypeName(JobEventType::Ack)) == "ack");
    CHECK(std::string(process::jobEventTypeName(JobEventType::Exited)) == "exited");
    CHECK(std::string(process::jobEventTypeName(JobEventType::Stalled)) == "stalled");
}
