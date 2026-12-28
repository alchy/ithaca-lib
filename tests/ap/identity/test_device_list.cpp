// @component ap_identity-tests
// @purpose   Test seznamu zarizeni: zlaty retez verzi 1-3 bajt po bajtu, vsech 24 pripadu pravidel prijeti, operace podepisujiciho pocitace a clenstvi.
// @depends   ap_identity, ap_secure, ap_codec, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::identity;
using ap::codec::CborValue;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

struct Fixture {
    io::Json             json = ap_test::loadFixture("device-list.json");
    const io::Json&      chain = json.at("chain");
    std::vector<uint8_t> user_private_key = hexBytes(json.at("user_private_scalar"));
    Account              account;

    Fixture() {
        account.user_public_key = hexArray<65>(json.at("user_public_key"));
        account.user_id = json.at("user_id").get<std::string>();
        account.realm = json.at("realm").get<std::string>();
    }
    std::vector<uint8_t> listBytes(size_t version) const { return hexBytes(chain.at(version - 1).at("list_bytes")); }
    std::vector<uint8_t> signedList(size_t version) const { return hexBytes(chain.at(version - 1).at("signed_device_list")); }
    // Zaznam zarizeni z citelne podoby verze 3 jako nove zarizeni k zapsani.
    NewDevice deviceNamed(const std::string& name) const {
        for (const io::Json& entry : chain.at(2).at("list").at("devices")) {
            if (entry.at("name").get<std::string>() != name) continue;
            NewDevice device;
            device.name = name;
            device.device_class = entry.at("device_class").get<std::string>() == "phone" ? DeviceClass::Phone : DeviceClass::Computer;
            device.signing_key = hexArray<65>(entry.at("signing_key"));
            device.key_agreement_key = hexArray<65>(entry.at("key_agreement_key"));
            device.key_agreement_signature = hexArray<64>(entry.at("key_agreement_signature"));
            return device;
        }
        FAIL("device not in the vector: " << name);
        return {};
    }
};

// Nove zarizeni s vlastnimi klici a platnym podpisem dohodoveho klice pro ucet vektoru (ap-ka/2).
struct TestDevice {
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys;
    NewDevice                                   device;

    explicit TestDevice(const std::string& name, const Account& account = Fixture().account) {
        const std::vector<uint8_t> seed = ap_test::bytesOf("test device " + name);
        keys = crypto::SoftwareDeviceKeys::fromSeed(seed).take();
        device.name = name;
        device.signing_key = keys->signingPublicKey();
        device.key_agreement_key = keys->keyAgreementPublicKey();
        device.key_agreement_signature =
            ap::secure::signKeyAgreementKeyForAccount(*keys, account.realm, account.user_id).value();
    }
};

ListVerdict verdictOf(const Fixture& fixture, const std::vector<uint8_t>& signed_list, const std::vector<uint8_t>& held) {
    const Result<ListDecision> decision = acceptDeviceList(signed_list, fixture.account, held);
    REQUIRE_MESSAGE(decision.ok(), errorText(decision.error()));
    return decision.value().verdict;
}

// Podepise libovolne bajty jako seznam (i neplatny obsah) - pro pripady, kdy podpis plati a obsah ne.
std::vector<uint8_t> signRaw(const Fixture& fixture, const std::vector<uint8_t>& list_bytes) {
    return signDeviceList(list_bytes, fixture.user_private_key).value();
}

}  // namespace

TEST_CASE("zlaty retez: rozbor, hash, podpis a obal verzi 1-3 bajt po bajtu") {
    const Fixture fixture;
    REQUIRE(fixture.chain.size() == 3);
    for (size_t version = 1; version <= 3; ++version) {
        CAPTURE(version);
        const io::Json& golden = fixture.chain.at(version - 1);
        const std::vector<uint8_t> list_bytes = fixture.listBytes(version);

        const Result<DeviceList> parsed = parseDeviceList(list_bytes);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        const DeviceList& list = parsed.value();
        const io::Json& readable = golden.at("list");
        CHECK(list.version == version);
        CHECK(list.realm == readable.at("realm").get<std::string>());
        CHECK(list.user_id == readable.at("user_id").get<std::string>());
        CHECK(list.issued_at == readable.at("issued_at").get<uint64_t>());
        CHECK(toHex(list.previous_list_hash) == readable.at("previous_list_hash").get<std::string>());
        REQUIRE(list.devices.size() == readable.at("devices").size());
        REQUIRE(list.devices.size() == version);
        // Zarizeni jsou v list_bytes razena podle device_id; citelna podoba ma stejne poradi.
        for (size_t i = 0; i < list.devices.size(); ++i) {
            const io::Json& entry = readable.at("devices").at(i);
            CHECK(list.devices[i].name == entry.at("name").get<std::string>());
            CHECK(list.devices[i].added_at == entry.at("added_at").get<uint64_t>());
            CHECK(toHex(list.devices[i].device_id) == entry.at("device_id").get<std::string>());
            CHECK(toHex(list.devices[i].signing_key) == entry.at("signing_key").get<std::string>());
            CHECK(std::string(deviceClassName(list.devices[i].device_class)) == entry.at("device_class").get<std::string>());
            CHECK(toHex(list.devices[i].key_agreement_key) == entry.at("key_agreement_key").get<std::string>());
            CHECK(toHex(list.devices[i].key_agreement_signature) == entry.at("key_agreement_signature").get<std::string>());
            CHECK(isDeviceInList(list, list.devices[i].device_id, list.devices[i].signing_key));
        }

        // Koder da stejne bajty (i kdyz dostane zarizeni v jinem poradi).
        DeviceList shuffled = list;
        std::reverse(shuffled.devices.begin(), shuffled.devices.end());
        const Result<std::vector<uint8_t>> encoded = encodeDeviceList(shuffled);
        REQUIRE(encoded.ok());
        CHECK(toHex(encoded.value()) == golden.at("list_bytes").get<std::string>());

        CHECK(toHex(deviceListHash(list_bytes).value()) == golden.at("list_hash").get<std::string>());
        const Result<std::vector<uint8_t>> signed_list = signDeviceList(list_bytes, fixture.user_private_key);
        REQUIRE(signed_list.ok());
        CHECK(toHex(signed_list.value()) == golden.at("signed_device_list").get<std::string>());
        const Result<SignedDeviceList> envelope = decodeSignedDeviceList(signed_list.value());
        REQUIRE(envelope.ok());
        CHECK(envelope.value().list_bytes == list_bytes);
        CHECK(toHex(envelope.value().signature) == golden.at("signature").get<std::string>());
        CHECK(toHex(encodeSignedDeviceList(list_bytes, envelope.value().signature)) ==
              golden.at("signed_device_list").get<std::string>());
        // Podepisuji se presne bajty "ap-list/1" || list_bytes.
        CHECK(crypto::p256Verify(fixture.account.user_public_key, hexBytes(golden.at("signature_input")), envelope.value().signature)
                  .ok());
        CHECK(golden.at("signature_input").get<std::string>() == toHex(ap_test::bytesOf("ap-list/1")) + toHex(list_bytes));
        if (version > 1) {
            CHECK(toHex(list.previous_list_hash) == fixture.chain.at(version - 2).at("list_hash").get<std::string>());
        }
    }
}

TEST_CASE("zlate vektory: vsech 24 pripadu pravidel prijeti") {
    const Fixture fixture;
    const io::Json& cases = fixture.json.at("cases");
    REQUIRE(cases.size() == 26);
    const std::map<std::string, size_t> held_versions = {{"version_1", 1}, {"version_2", 2}, {"version_3", 3}};
    std::map<std::string, int> seen;
    for (const io::Json& item : cases) {
        CAPTURE(item.at("description").get<std::string>());
        std::vector<uint8_t> held;
        if (!item.at("held_list").is_null()) held = fixture.listBytes(held_versions.at(item.at("held_list").get<std::string>()));
        const Result<ListDecision> decision = acceptDeviceList(hexBytes(item.at("signed_device_list")), fixture.account, held);
        REQUIRE_MESSAGE(decision.ok(), errorText(decision.error()));
        const std::string verdict = listVerdictName(decision.value().verdict);
        CHECK(verdict == item.at("verdict").get<std::string>());
        ++seen[verdict];

        // Obsah rozhodnuti odpovida verdiktu.
        const ListVerdict value = decision.value().verdict;
        if (value == ListVerdict::Accepted || value == ListVerdict::Unchanged) {
            CHECK(decision.value().content_valid);
            CHECK(decision.value().envelope_valid);
            CHECK(decision.value().list_hash == deviceListHash(decision.value().list_bytes).value());
            CHECK(decision.value().list.version >= 1);
        }
        if (value == ListVerdict::BadSignature) {
            CHECK(decision.value().envelope_valid);
            CHECK_FALSE(decision.value().content_valid);
        }
        if (value == ListVerdict::Invalid) CHECK_FALSE(decision.value().content_valid);
    }
    // Vektory pokryvaji kazdy verdikt.
    for (const char* verdict : {"accepted", "unchanged", "invalid", "bad_signature", "wrong_account", "older", "fork", "broken_chain"}) {
        CAPTURE(verdict);
        CHECK(seen[verdict] >= 1);
    }
}

TEST_CASE("poradi pravidel: podpis pred obsahem, obsah pred uctem, ucet pred drzenym seznamem") {
    const Fixture fixture;
    const std::vector<uint8_t> held = fixture.listBytes(2);

    // Neplatny obsah s neplatnym podpisem je bad_signature (obsah se pred overenim podpisu necte).
    const std::vector<uint8_t> garbage = ap::codec::encodeCbor(CborValue::text("neni seznam"));
    CHECK(verdictOf(fixture, encodeSignedDeviceList(garbage, crypto::P256Signature{}), held) == ListVerdict::BadSignature);
    // Tentyz obsah s platnym podpisem je invalid.
    CHECK(verdictOf(fixture, signRaw(fixture, garbage), held) == ListVerdict::Invalid);
    // list_bytes, ktere nejsou CBOR vubec, s platnym podpisem.
    CHECK(verdictOf(fixture, signRaw(fixture, std::vector<uint8_t>{0xFF, 0x00}), held) == ListVerdict::Invalid);
    // Prazdny vstup a vstup, ktery neni pole.
    CHECK(verdictOf(fixture, {}, held) == ListVerdict::Invalid);
    CHECK(verdictOf(fixture, ap::codec::encodeCbor(CborValue::map()), held) == ListVerdict::Invalid);

    // Cizi ucet s nizsi verzi je wrong_account, ne older.
    Account other = fixture.account;
    other.user_id = "u_00000000000000000000000000000000";
    CHECK(acceptDeviceList(fixture.signedList(1), other, held).value().verdict == ListVerdict::WrongAccount);
    other = fixture.account;
    other.realm = "jiny";
    CHECK(acceptDeviceList(fixture.signedList(3), other, {}).value().verdict == ListVerdict::WrongAccount);
    // Jiny uzivatelsky klic: podpis neplati driv, nez se resi ucet.
    other.user_public_key = crypto::p256GenerateKeyPair().value().public_key;
    CHECK(acceptDeviceList(fixture.signedList(3), other, {}).value().verdict == ListVerdict::BadSignature);

    // Drzeny seznam, ktery neni platny, je chyba volajiciho.
    CHECK(acceptDeviceList(fixture.signedList(3), fixture.account, garbage).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("platnost obsahu: pole mimo schema a meze") {
    const Fixture fixture;
    const DeviceList base = parseDeviceList(fixture.listBytes(2)).value();
    const auto rejected = [](const DeviceList& list) { return encodeDeviceList(list).error().code == ErrorCode::InvalidArgument; };

    CHECK(encodeDeviceList(base).ok());
    DeviceList list = base;
    list.version = 0;
    CHECK(rejected(list));
    list = base;
    list.version = 1;   // verze 1 s nenulovym predchozim hashem
    CHECK(rejected(list));
    list = base;
    list.previous_list_hash.fill(0);   // verze 2 s nulovym hashem
    CHECK(rejected(list));
    list = base;
    list.issued_at = kTimestampMax + 1;
    CHECK(rejected(list));
    list.issued_at = kTimestampMax;
    CHECK(encodeDeviceList(list).ok());
    list = base;
    list.user_id = "u_A1965BF67082FA7D21A3FEDCC3907E77";   // velka pismena
    CHECK(rejected(list));
    list.user_id = "a1965bf67082fa7d21a3fedcc3907e77";
    CHECK(rejected(list));
    list = base;
    list.realm = "";
    CHECK(rejected(list));
    list.realm = "Ap";
    CHECK(rejected(list));
    list.realm = "1ap";
    CHECK(rejected(list));
    list.realm = std::string(33, 'a');
    CHECK(rejected(list));
    list.realm = "a-" + std::string(30, '9');
    // Realm ma platny tvar; seznam neprojde jen proto, ze zaznamy jsou podepsane pro realm "ap" (ap-ka/2).
    CHECK(encodeDeviceList(list).error().message.find("key_agreement_signature") != std::string::npos);
    list = base;
    list.devices.clear();
    CHECK(rejected(list));

    SUBCASE("zaznam zarizeni") {
        list = base;
        list.devices[0].name = "";
        CHECK(rejected(list));
        list.devices[0].name = std::string(65, 'a');
        CHECK(rejected(list));
        list.devices[0].name = std::string(64, 'a');
        CHECK(encodeDeviceList(list).ok());
        list.devices[0].name = "radek\nnovy";
        CHECK(rejected(list));
        list.devices[0].name = "del\x7F";
        CHECK(rejected(list));
        list.devices[0].name = "\xC5\xA0\xC3\xA1rka - notebook";
        CHECK(encodeDeviceList(list).ok());
        list = base;
        list.devices[0].added_at = kTimestampMax + 1;
        CHECK(rejected(list));
        list = base;
        list.devices[0].device_id[0] ^= 0x01;   // neni otisk signing_key
        CHECK(rejected(list));
        list = base;
        list.devices[0].key_agreement_signature[0] ^= 0x01;
        CHECK(rejected(list));
        list = base;
        list.devices[0].key_agreement_key = list.devices[1].key_agreement_key;   // podpis patri jinemu klici
        CHECK(rejected(list));
        list = base;
        list.devices[1] = list.devices[0];   // dvakrat stejne device_id
        CHECK(rejected(list));
        list = base;
        list.devices[0].signing_key[64] ^= 0x01;   // neni bod krivky
        CHECK(rejected(list));
    }
    SUBCASE("rozbor: pole zaznamu mimo schema (primo v CBOR)") {
        const auto withEntryField = [&](const char* key, CborValue value) {
            CborValue root = ap::codec::decodeCbor(fixture.listBytes(1)).value();
            CborValue entry = root.find("devices")->at(0);
            entry.set(key, std::move(value));
            CborValue devices = CborValue::array();
            devices.append(std::move(entry));
            root.set("devices", std::move(devices));
            return ap::codec::encodeCbor(root);
        };
        CHECK(parseDeviceList(withEntryField("device_class", CborValue::text("computer"))).ok());
        CHECK(parseDeviceList(withEntryField("device_class", CborValue::text("tablet"))).error().code == ErrorCode::Format);
        CHECK(parseDeviceList(withEntryField("device_class", CborValue::text("phone"))).value().devices[0].device_class ==
              DeviceClass::Phone);
        CHECK(parseDeviceList(withEntryField("added_at", CborValue::text("vcera"))).error().code == ErrorCode::Format);
        CHECK(parseDeviceList(withEntryField("name", CborValue::bytes(std::vector<uint8_t>{'P', 'C'}))).error().code ==
              ErrorCode::Format);
        CHECK(parseDeviceList(withEntryField("comment", CborValue::text("x"))).error().code == ErrorCode::Format);
    }
}

TEST_CASE("operace podepisujiciho pocitace reprodukuji zlaty retez v1 -> v2 -> v3") {
    const Fixture fixture;
    ap_test::EventLog log;
    const io::Json catalog = ap_test::loadFixture("log-events.json");
    const auto issuedAt = [&](size_t version) { return fixture.chain.at(version - 1).at("list").at("issued_at").get<uint64_t>(); };

    const Result<SignedListResult> first = createFirstDeviceList(fixture.account.user_id, fixture.account.realm,
                                                                 fixture.deviceNamed("PC-pracovna"), issuedAt(1),
                                                                 fixture.user_private_key, &log.logger);
    REQUIRE_MESSAGE(first.ok(), errorText(first.error()));
    CHECK(toHex(first.value().signed_device_list) == fixture.chain.at(0).at("signed_device_list").get<std::string>());
    CHECK(toHex(first.value().list_bytes) == fixture.chain.at(0).at("list_bytes").get<std::string>());
    CHECK(toHex(first.value().list_hash) == fixture.chain.at(0).at("list_hash").get<std::string>());
    CHECK(first.value().version == 1);
    CHECK(first.value().device_count == 1);

    const Result<SignedListResult> second =
        addDeviceToList(first.value().list_bytes, fixture.deviceNamed("MacBook"), issuedAt(2), fixture.user_private_key, &log.logger);
    REQUIRE_MESSAGE(second.ok(), errorText(second.error()));
    CHECK(toHex(second.value().signed_device_list) == fixture.chain.at(1).at("signed_device_list").get<std::string>());
    CHECK(second.value().version == 2);
    CHECK(second.value().device_count == 2);
    CHECK(second.value().replaced_device_ids.empty());

    const Result<SignedListResult> third =
        addDeviceToList(second.value().list_bytes, fixture.deviceNamed("Notebook"), issuedAt(3), fixture.user_private_key, &log.logger);
    REQUIRE_MESSAGE(third.ok(), errorText(third.error()));
    CHECK(toHex(third.value().signed_device_list) == fixture.chain.at(2).at("signed_device_list").get<std::string>());
    CHECK(toHex(third.value().list_hash) == fixture.chain.at(2).at("list_hash").get<std::string>());

    // Kazda nova verze projde pravidly prijeti u toho, kdo drzi predchozi.
    CHECK(verdictOf(fixture, second.value().signed_device_list, first.value().list_bytes) == ListVerdict::Accepted);
    CHECK(verdictOf(fixture, third.value().signed_device_list, second.value().list_bytes) == ListVerdict::Accepted);

    // Log: tri udalosti device_list_signed; druha je zlata zprava katalogu (verze 2).
    REQUIRE(log.events.size() == 3);
    CHECK(log.events[1] == ap_test::goldenEvent(catalog, "device_list_signed"));
    CHECK(log.events[0].message.find("\"version\":1,") != std::string::npos);
    CHECK(log.events[2].message.find("\"device_count\":3") != std::string::npos);
}

TEST_CASE("pridani zarizeni: overeni podpisu dohodoveho klice, nahrazeni podle jmena, meze") {
    const Fixture fixture;
    const std::vector<uint8_t> held = fixture.listBytes(2);
    const uint64_t now = 1797300000;

    SUBCASE("podvrzeny dohodovy klic (podpis k nemu nepatri) se nepodepise") {
        TestDevice device("Tablet");
        TestDevice attacker("Utocnik");
        NewDevice forged = device.device;
        forged.key_agreement_key = attacker.device.key_agreement_key;
        CHECK(addDeviceToList(held, forged, now, fixture.user_private_key).error().code == ErrorCode::VerificationFailed);
        forged = device.device;
        forged.key_agreement_signature[3] ^= 0x01;
        CHECK(addDeviceToList(held, forged, now, fixture.user_private_key).error().code == ErrorCode::VerificationFailed);
        // Podpis bez uctu (ap-ka/1) ani podpis pro jiny ucet do seznamu nepatri.
        forged = device.device;
        forged.key_agreement_signature = ap::secure::signKeyAgreementKey(*device.keys).value();
        CHECK(addDeviceToList(held, forged, now, fixture.user_private_key).error().code == ErrorCode::VerificationFailed);
        Account stranger = fixture.account;
        stranger.user_id = "u_00000000000000000000000000000000";
        const TestDevice squatted("Tablet", stranger);
        CHECK(addDeviceToList(held, squatted.device, now, fixture.user_private_key).error().code ==
              ErrorCode::VerificationFailed);
        CHECK(createFirstDeviceList(fixture.account.user_id, fixture.account.realm, forged, now, fixture.user_private_key)
                  .error()
                  .code == ErrorCode::VerificationFailed);
    }
    SUBCASE("nove zarizeni: verze + 1, navazuje hash, ostatni zaznamy beze zmeny") {
        TestDevice device("Tablet");
        device.device.device_class = DeviceClass::Phone;
        const Result<SignedListResult> result = addDeviceToList(held, device.device, now, fixture.user_private_key);
        REQUIRE(result.ok());
        const DeviceList list = parseDeviceList(result.value().list_bytes).value();
        const DeviceList before = parseDeviceList(held).value();
        CHECK(list.version == 3);
        CHECK(list.issued_at == now);
        CHECK(list.previous_list_hash == deviceListHash(held).value());
        CHECK(list.user_id == before.user_id);
        CHECK(list.realm == before.realm);
        REQUIRE(list.devices.size() == 3);
        for (const DeviceEntry& old_entry : before.devices) {
            bool found = false;
            for (const DeviceEntry& entry : list.devices) {
                if (entry.device_id != old_entry.device_id) continue;
                found = true;
                CHECK(entry.name == old_entry.name);
                CHECK(entry.added_at == old_entry.added_at);
                CHECK(entry.key_agreement_signature == old_entry.key_agreement_signature);
            }
            CHECK(found);
        }
        const DeviceId new_id = ap::secure::deviceIdOf(device.device.signing_key).value();
        CHECK(isDeviceInList(list, new_id, device.device.signing_key));
        for (const DeviceEntry& entry : list.devices) {
            if (entry.device_id != new_id) continue;
            CHECK(entry.added_at == now);
            CHECK(entry.device_class == DeviceClass::Phone);
        }
        CHECK(verdictOf(fixture, result.value().signed_device_list, held) == ListVerdict::Accepted);
    }
    SUBCASE("stejne jmeno (bez rozdilu velikosti pismen, i s diakritikou) nahradi stary zaznam") {
        TestDevice replacement("MACBOOK");
        const Result<SignedListResult> result = addDeviceToList(held, replacement.device, now, fixture.user_private_key);
        REQUIRE(result.ok());
        CHECK(result.value().device_count == 2);
        REQUIRE(result.value().replaced_device_ids.size() == 1);
        const DeviceList before = parseDeviceList(held).value();
        const DeviceList list = parseDeviceList(result.value().list_bytes).value();
        for (const DeviceEntry& entry : before.devices) {
            if (entry.name != "MacBook") continue;
            CHECK(result.value().replaced_device_ids[0] == entry.device_id);
            CHECK_FALSE(isDeviceInList(list, entry.device_id, entry.signing_key));   // stare zarizeni ztraci pristup
        }

        TestDevice czech_lower("\xC5\xA1\xC3\xA1rka");   // mala pismena s hackem a carkou
        TestDevice czech_upper("\xC5\xA0\xC3\x81RKA");   // totez velkymi
        const Result<SignedListResult> with_lower = addDeviceToList(held, czech_lower.device, now, fixture.user_private_key);
        REQUIRE(with_lower.ok());
        const Result<SignedListResult> with_upper =
            addDeviceToList(with_lower.value().list_bytes, czech_upper.device, now + 1, fixture.user_private_key);
        REQUIRE(with_upper.ok());
        CHECK(with_upper.value().device_count == 3);
        CHECK(with_upper.value().replaced_device_ids.size() == 1);
    }
    SUBCASE("totez zarizeni (stejny podpisovy klic) znovu: zaznam se nahradi, ne zdvoji") {
        NewDevice again = fixture.deviceNamed("MacBook");
        again.name = "MacBook Air";
        const Result<SignedListResult> result = addDeviceToList(held, again, now, fixture.user_private_key);
        REQUIRE(result.ok());
        CHECK(result.value().device_count == 2);
        CHECK(result.value().replaced_device_ids.size() == 1);
    }
    SUBCASE("neplatne vstupy") {
        TestDevice device("Tablet");
        CHECK(addDeviceToList({}, device.device, now, fixture.user_private_key).error().code == ErrorCode::InvalidArgument);
        CHECK(addDeviceToList(held, device.device, kTimestampMax + 1, fixture.user_private_key).error().code ==
              ErrorCode::InvalidArgument);
        CHECK(addDeviceToList(held, device.device, now, std::vector<uint8_t>(31, 1)).error().code == ErrorCode::InvalidArgument);
        NewDevice unnamed = device.device;
        unnamed.name = "";
        CHECK(addDeviceToList(held, unnamed, now, fixture.user_private_key).error().code == ErrorCode::InvalidArgument);
        CHECK(createFirstDeviceList("tomas", fixture.account.realm, device.device, now, fixture.user_private_key).error().code ==
              ErrorCode::InvalidArgument);
        CHECK(createFirstDeviceList(fixture.account.user_id, "Realm", device.device, now, fixture.user_private_key).error().code ==
              ErrorCode::InvalidArgument);
    }
    SUBCASE("seznam ma nejvys 64 zarizeni") {
        // Plny seznam se slozi primo (jedno kodovani), aby test neoveroval tisice podpisu.
        DeviceList full = parseDeviceList(held).value();
        for (int index = 2; index < 64; ++index) {
            TestDevice device("zarizeni " + std::to_string(index));
            DeviceEntry entry;
            entry.name = device.device.name;
            entry.added_at = now;
            entry.device_id = ap::secure::deviceIdOf(device.device.signing_key).value();
            entry.signing_key = device.device.signing_key;
            entry.key_agreement_key = device.device.key_agreement_key;
            entry.key_agreement_signature = device.device.key_agreement_signature;
            full.devices.push_back(entry);
        }
        const Result<std::vector<uint8_t>> encoded = encodeDeviceList(full);
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        const std::vector<uint8_t> current = encoded.value();
        CHECK(parseDeviceList(current).value().devices.size() == 64);
        TestDevice one_more("zarizeni 64");
        CHECK(addDeviceToList(current, one_more.device, now + 100, fixture.user_private_key).error().code ==
              ErrorCode::InvalidArgument);
        // Nahrazeni podle jmena se do plneho seznamu vejde.
        TestDevice replacement("ZARIZENI 63");
        CHECK(addDeviceToList(current, replacement.device, now + 100, fixture.user_private_key).ok());
    }
}

TEST_CASE("odvolani a prejmenovani zarizeni: nova verze navazuje na drzenou a projde pravidly prijeti") {
    const Fixture fixture;
    const std::vector<uint8_t> held = fixture.listBytes(2);
    const DeviceList before = parseDeviceList(held).value();
    REQUIRE(before.devices.size() == 2);
    const DeviceEntry& kept = before.devices[0];
    const DeviceEntry& other = before.devices[1];
    const uint64_t now = 1797300000;
    const auto same = [](const DeviceEntry& left, const DeviceEntry& right) {
        return left.name == right.name && left.added_at == right.added_at && left.device_id == right.device_id &&
               left.signing_key == right.signing_key && left.device_class == right.device_class &&
               left.key_agreement_key == right.key_agreement_key && left.key_agreement_signature == right.key_agreement_signature;
    };

    SUBCASE("odvolani: zarizeni v nove verzi chybi, ostatni zaznamy jsou beze zmeny") {
        const Result<SignedListResult> result = removeDeviceFromList(held, other.device_id, now, fixture.user_private_key);
        REQUIRE_MESSAGE(result.ok(), errorText(result.error()));
        const DeviceList list = parseDeviceList(result.value().list_bytes).value();
        CHECK(list.version == before.version + 1);
        CHECK(list.issued_at == now);
        CHECK(list.previous_list_hash == deviceListHash(held).value());
        REQUIRE(list.devices.size() == 1);
        CHECK(same(list.devices[0], kept));
        CHECK(result.value().device_count == 1);
        REQUIRE(result.value().replaced_device_ids.size() == 1);
        CHECK(result.value().replaced_device_ids[0] == other.device_id);
        CHECK(verdictOf(fixture, result.value().signed_device_list, held) == ListVerdict::Accepted);

        // Jedine zarizeni odvolat nejde (seznam nesmi byt prazdny).
        const Result<SignedListResult> last = removeDeviceFromList(result.value().list_bytes, kept.device_id, now, fixture.user_private_key);
        CHECK(last.error().code == ErrorCode::InvalidArgument);
    }
    SUBCASE("odvolani: nezname zarizeni a neplatny drzeny seznam") {
        DeviceId unknown{};
        unknown.fill(0x5a);
        CHECK(removeDeviceFromList(held, unknown, now, fixture.user_private_key).error().code == ErrorCode::NotFound);
        CHECK(removeDeviceFromList(ap_test::bytesOf("not a list"), other.device_id, now, fixture.user_private_key).error().code ==
              ErrorCode::InvalidArgument);
    }
    SUBCASE("prejmenovani: meni se jen jmeno jednoho zaznamu") {
        const Result<SignedListResult> result = renameDeviceInList(held, other.device_id, "Nove jmeno", now, fixture.user_private_key);
        REQUIRE_MESSAGE(result.ok(), errorText(result.error()));
        const DeviceList list = parseDeviceList(result.value().list_bytes).value();
        CHECK(list.version == before.version + 1);
        CHECK(list.previous_list_hash == deviceListHash(held).value());
        REQUIRE(list.devices.size() == 2);
        CHECK(result.value().replaced_device_ids.empty());
        for (const DeviceEntry& entry : list.devices) {
            if (entry.device_id == other.device_id) {
                CHECK(entry.name == "Nove jmeno");
                CHECK(entry.added_at == other.added_at);
                CHECK(entry.signing_key == other.signing_key);
                CHECK(entry.key_agreement_key == other.key_agreement_key);
            } else {
                CHECK(same(entry, kept));
            }
        }
        CHECK(verdictOf(fixture, result.value().signed_device_list, held) == ListVerdict::Accepted);
    }
    SUBCASE("prejmenovani: neplatne, stejne nebo obsazene jmeno; nezname zarizeni") {
        const auto codeOf = [&](const DeviceId& id, const std::string& name) {
            return renameDeviceInList(held, id, name, now, fixture.user_private_key).error().code;
        };
        CHECK(codeOf(other.device_id, "") == ErrorCode::InvalidArgument);
        CHECK(codeOf(other.device_id, std::string(65, 'x')) == ErrorCode::InvalidArgument);
        CHECK(codeOf(other.device_id, "a\nb") == ErrorCode::InvalidArgument);
        CHECK(codeOf(other.device_id, other.name) == ErrorCode::InvalidArgument);
        CHECK(codeOf(other.device_id, kept.name) == ErrorCode::InvalidArgument);      // jmeno nese jine zarizeni
        DeviceId unknown{};
        unknown.fill(0x5a);
        CHECK(codeOf(unknown, "Nove jmeno") == ErrorCode::NotFound);
    }
}

TEST_CASE("jmena vyctu") {
    CHECK(std::string(listVerdictName(ListVerdict::Accepted)) == "accepted");
    CHECK(std::string(listVerdictName(ListVerdict::BrokenChain)) == "broken_chain");
    CHECK(std::string(deviceClassName(DeviceClass::Computer)) == "computer");
    CHECK(std::string(deviceClassName(DeviceClass::Phone)) == "phone");
}

// Verejne pravidlo shody jmen (od AP_API_VERSION 10600): totez, podle ceho seznam nahrazuje zarizeni.
// Stejne vektory overuje ap_c (test_ap_c.cpp) i Python (python/tests/ap_api/test_primitives.py).
TEST_CASE("sameDeviceName: velikost pismen ASCII, Latin-1 a Latin Extended-A se nerozlisuje") {
    CHECK(sameDeviceName("Office-PC", "office-pc"));
    CHECK(sameDeviceName("\xC4\x8Cte\xC4\x8Dka", "\xC4\x8DTE\xC4\x8C" "KA"));   // Čtečka = čTEČKA
    CHECK(sameDeviceName("\xC5\xB8", "\xC3\xBF"));                               // Ÿ = ÿ
    CHECK(sameDeviceName("PC", "PC"));
    CHECK_FALSE(sameDeviceName("PC", "PC2"));
    CHECK_FALSE(sameDeviceName("Stra\xC3\x9F" "e", "STRASSE"));                  // ß se nerozepisuje
    CHECK_FALSE(sameDeviceName("\xCE\xA9", "\xCF\x89"));                         // Ω / ω: recka mimo pravidlo
}
