// @component ap_identity-tests
// @purpose   Test DeviceListKeeper: drzeny seznam po pravidlech prijeti, udalosti logu proti zlatym zpravam a port pro ap obal.
// @depends   ap_identity
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/identity/device_list_keeper.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::identity;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

const char* const kOtherVersion2 = "verze 2 s previous_list_hash, ktery nenavazuje na drzenou verzi 1";

struct Fixture {
    io::Json             json = ap_test::loadFixture("device-list.json");
    io::Json             catalog = ap_test::loadFixture("log-events.json");
    Account              account;
    ap_test::EventLog log;

    Fixture() {
        account.user_public_key = hexArray<65>(json.at("user_public_key"));
        account.user_id = json.at("user_id").get<std::string>();
        account.realm = json.at("realm").get<std::string>();
    }
    std::vector<uint8_t> signedList(size_t version) const { return hexBytes(json.at("chain").at(version - 1).at("signed_device_list")); }
    std::vector<uint8_t> caseList(const std::string& description) const {
        for (const io::Json& item : json.at("cases")) {
            if (item.at("description").get<std::string>() == description) return hexBytes(item.at("signed_device_list"));
        }
        FAIL("case not found: " << description);
        return {};
    }
};

}  // namespace

TEST_CASE("keeper: prijeti, beze zmeny a odmitnuti - stav i zlate udalosti logu") {
    Fixture fixture;
    DeviceListKeeper keeper(fixture.account, &fixture.log.logger);
    CHECK_FALSE(keeper.hasList());
    CHECK(keeper.listState().version == 0);
    CHECK(keeper.signedDeviceList().empty());
    CHECK(keeper.changeCount() == 0);

    REQUIRE(keeper.accept(fixture.signedList(1), ListSource::Local).value() == ListVerdict::Accepted);
    REQUIRE(keeper.accept(fixture.signedList(2), ListSource::Relay).value() == ListVerdict::Accepted);
    CHECK(keeper.hasList());
    CHECK(keeper.list().version == 2);
    CHECK(keeper.list().devices.size() == 2);
    CHECK(keeper.signedList() == fixture.signedList(2));
    CHECK(toHex(keeper.listBytes()) == fixture.json.at("chain").at(1).at("list_bytes").get<std::string>());
    CHECK(toHex(keeper.listHash()) == fixture.json.at("chain").at(1).at("list_hash").get<std::string>());
    CHECK(keeper.changeCount() == 2);
    CHECK(keeper.listState().version == 2);
    CHECK(keeper.listState().hash == keeper.listHash());
    CHECK(keeper.signedDeviceList() == fixture.signedList(2));
    REQUIRE(fixture.log.events.size() == 2);
    CHECK(fixture.log.events[0].message.find("\"source\":\"local\",\"version\":1,") != std::string::npos);
    CHECK(fixture.log.events[1] == ap_test::goldenEvent(fixture.catalog, "device_list_accepted"));

    // Stejny seznam znovu: nic se nemeni.
    CHECK(keeper.accept(fixture.signedList(2), ListSource::Relay).value() == ListVerdict::Unchanged);
    CHECK(keeper.changeCount() == 2);
    CHECK(fixture.log.events.back() == ap_test::goldenEvent(fixture.catalog, "device_list_unchanged"));

    // Rozdvojeni: stejna verze, jine bajty (jina podepsana verze 2).
    CHECK(keeper.accept(fixture.caseList(kOtherVersion2), ListSource::Relay).value() == ListVerdict::Fork);
    CHECK(keeper.list().version == 2);
    CHECK(keeper.signedList() == fixture.signedList(2));
    CHECK(keeper.changeCount() == 2);
    CHECK(fixture.log.events.back().channel == "ap.identity");
    CHECK(fixture.log.events.back().level == "WARNING");
    CHECK(fixture.log.events.back().message.find("\"event\":\"device_list_rejected\",\"source\":\"relay\",\"version\":2,") !=
          std::string::npos);
    CHECK(fixture.log.events.back().message.find("\"reason\":\"fork\"") != std::string::npos);

    // Starsi verze od relay (pokus o vraceni) drzeny seznam nezmeni.
    CHECK(keeper.accept(fixture.signedList(1), ListSource::Relay).value() == ListVerdict::Older);
    CHECK(keeper.list().version == 2);
    CHECK(fixture.log.events.back().message.find("\"reason\":\"older\"") != std::string::npos);
}

TEST_CASE("keeper: zlata udalost device_list_rejected (fork verze 2 od relay)") {
    // Zlata zprava katalogu nese hash zlate verze 2: vznikne, kdyz zarizeni drzi jinou verzi 2
    // a relay posle zlatou.
    Fixture fixture;
    DeviceListKeeper keeper(fixture.account, &fixture.log.logger);
    REQUIRE(keeper.accept(fixture.caseList(kOtherVersion2), ListSource::Local).value() == ListVerdict::Accepted);
    CHECK(keeper.accept(fixture.signedList(2), ListSource::Relay).value() == ListVerdict::Fork);
    CHECK(fixture.log.events.back() == ap_test::goldenEvent(fixture.catalog, "device_list_rejected"));
}

TEST_CASE("keeper: neznama verze a hash v logu u seznamu, ktery nejde precist nebo overit") {
    Fixture fixture;
    DeviceListKeeper keeper(fixture.account, &fixture.log.logger);
    const std::vector<uint8_t> garbage = {0x01, 0x02};
    CHECK(keeper.accept(garbage, ListSource::Device).value() == ListVerdict::Invalid);
    CHECK(fixture.log.events.back().message ==
          "{\"event\":\"device_list_rejected\",\"source\":\"device\",\"version\":0,\"list_hash\":\"\",\"reason\":\"invalid\"}");
    // Neplatny podpis: hash prijatych bajtu je znamy, verze ne (obsah se pred overenim podpisu necte).
    const std::vector<uint8_t> forged = fixture.caseList("zmeneny posledni bajt podpisu");
    CHECK(keeper.accept(forged, ListSource::Peer).value() == ListVerdict::BadSignature);
    const std::vector<uint8_t> forged_bytes = decodeSignedDeviceList(forged).value().list_bytes;
    std::string hash = ap_test::toHex(deviceListHash(forged_bytes).value());
    for (char& c : hash) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    CHECK(fixture.log.events.back().message.find("\"source\":\"peer\",\"version\":0,\"list_hash\":\"" + hash) !=
          std::string::npos);
    CHECK(fixture.log.events.back().message.find("\"reason\":\"bad_signature\"") != std::string::npos);
    CHECK_FALSE(keeper.hasList());
    CHECK(keeper.changeCount() == 0);
}

TEST_CASE("keeper jako port ap obalu: prijeti seznamu protejsku a clenstvi") {
    Fixture fixture;
    DeviceListKeeper keeper(fixture.account, nullptr);   // bez loggeru
    ap::secure::DeviceListPort& port = keeper;
    const io::Json& devices = fixture.json.at("chain").at(2).at("list").at("devices");
    const auto idOf = [&](size_t index) { return hexArray<32>(devices.at(index).at("device_id")); };
    const auto keyOf = [&](size_t index) { return hexArray<65>(devices.at(index).at("signing_key")); };

    CHECK_FALSE(port.isMember(idOf(0), keyOf(0)));   // bez seznamu neni clenem nikdo
    CHECK(port.acceptPeerList(fixture.signedList(2)));
    CHECK_FALSE(port.acceptPeerList(fixture.signedList(2)));   // beze zmeny = neprijato jako novy seznam
    CHECK_FALSE(port.acceptPeerList(fixture.signedList(1)));
    CHECK(port.listState().version == 2);

    size_t members = 0;
    for (size_t index = 0; index < devices.size(); ++index) {
        if (port.isMember(idOf(index), keyOf(index))) ++members;
    }
    CHECK(members == 2);   // treti zarizeni je az ve verzi 3
    CHECK(port.acceptPeerList(fixture.signedList(3)));
    for (size_t index = 0; index < devices.size(); ++index) CHECK(port.isMember(idOf(index), keyOf(index)));
    // Shodne id s jinym klicem clenem neni.
    CHECK_FALSE(port.isMember(idOf(0), keyOf(1)));
    CHECK(std::string(listSourceName(ListSource::Device)) == "device");
    CHECK(keeper.account().user_id == fixture.account.user_id);
}
