// @component ap_transport-tests
// @purpose   Testy DatagramCipher a NoiseDatagramLink: 0-RTT HKDF, AEAD, 64paketove anti-replay okno, out-of-order, falsovani, MTU, loopback UDP a kontrola from == peer_.
// @depends   ap_transport, net, core
// @thread    test
#include <ithaca/ap/transport/noise_datagram_link.h>

#include <ithaca/core/result.h>
#include <ithaca/net/punch.h>

#include <doctest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

namespace transport = ithaca::ap::transport;
namespace crypto = ithaca::crypto;
namespace net = ithaca::net;

namespace {

net::Endpoint loopback(uint16_t port) { return net::Endpoint{{127, 0, 0, 1}, port}; }

std::shared_ptr<net::UdpProbe> openSocket() {
    auto probe = std::make_shared<net::UdpProbe>();
    REQUIRE(probe->open().ok());
    return probe;
}

transport::DatagramSessionId makeSessionId(uint8_t seed) {
    transport::DatagramSessionId id{};
    for (size_t i = 0; i < id.size(); ++i) id[i] = static_cast<uint8_t>(seed + i);
    return id;
}

std::array<uint8_t, 32> makeSecret(uint8_t seed) {
    std::array<uint8_t, 32> secret{};
    for (size_t i = 0; i < secret.size(); ++i) secret[i] = static_cast<uint8_t>(seed ^ (i * 7 + 3));
    return secret;
}

std::pair<transport::DatagramCipher, transport::DatagramCipher> makeCipherPair(
    uint8_t secret_seed = 0x42, uint8_t session_seed = 0x10,
    crypto::AeadAlgorithm algorithm = crypto::AeadAlgorithm::ChaCha20Poly1305) {
    const auto secret = makeSecret(secret_seed);
    const auto session = makeSessionId(session_seed);

    auto init_keys = transport::deriveDatagramKeys(secret, session, true);
    auto resp_keys = transport::deriveDatagramKeys(secret, session, false);
    REQUIRE(init_keys.ok());
    REQUIRE(resp_keys.ok());

    transport::DatagramCipherConfig init_cfg;
    init_cfg.keys = init_keys.take();
    init_cfg.session_id = session;
    init_cfg.algorithm = algorithm;

    transport::DatagramCipherConfig resp_cfg;
    resp_cfg.keys = resp_keys.take();
    resp_cfg.session_id = session;
    resp_cfg.algorithm = algorithm;

    auto init_cipher = transport::DatagramCipher::create(std::move(init_cfg));
    auto resp_cipher = transport::DatagramCipher::create(std::move(resp_cfg));
    REQUIRE(init_cipher.ok());
    REQUIRE(resp_cipher.ok());
    return {init_cipher.take(), resp_cipher.take()};
}

}  // namespace

TEST_CASE("deriveDatagramKeys produces mirrored directional keys and rejects wrong size") {
    const auto secret = makeSecret(0xAB);
    const auto session_a = makeSessionId(1);
    const auto session_b = makeSessionId(2);

    auto init_a = transport::deriveDatagramKeys(secret, session_a, true);
    auto resp_a = transport::deriveDatagramKeys(secret, session_a, false);
    auto init_b = transport::deriveDatagramKeys(secret, session_b, true);
    REQUIRE(init_a.ok());
    REQUIRE(resp_a.ok());
    REQUIRE(init_b.ok());

    CHECK(init_a.value().send_key == resp_a.value().recv_key);
    CHECK(init_a.value().recv_key == resp_a.value().send_key);
    CHECK(init_a.value().send_key != init_a.value().recv_key);
    CHECK(init_a.value().send_key != init_b.value().send_key);

    const std::array<uint8_t, 16> short_secret{};
    auto bad = transport::deriveDatagramKeys(short_secret, session_a, true);
    CHECK_FALSE(bad.ok());
    CHECK(bad.error().code == ithaca::ErrorCode::InvalidArgument);

    // Nulove shared_secret (32 nul) se musi odmitnout
    const std::array<uint8_t, 32> zero_secret{};
    auto bad_zero = transport::deriveDatagramKeys(zero_secret, session_a, true);
    CHECK_FALSE(bad_zero.ok());
    CHECK(bad_zero.error().code == ithaca::ErrorCode::InvalidArgument);
}

TEST_CASE("DatagramCipher::create rejects all-zero keys and identical directional keys") {
    const auto session = makeSessionId(0x50);
    std::array<uint8_t, 32> key_a{};
    key_a.fill(0x11);
    std::array<uint8_t, 32> key_zero{};

    // Nulovy send_key
    {
        transport::DatagramCipherConfig cfg;
        cfg.session_id = session;
        cfg.keys.send_key = key_zero;
        cfg.keys.recv_key = key_a;
        auto res = transport::DatagramCipher::create(std::move(cfg));
        CHECK_FALSE(res.ok());
        CHECK(res.error().code == ithaca::ErrorCode::InvalidArgument);
    }

    // Nulovy recv_key
    {
        transport::DatagramCipherConfig cfg;
        cfg.session_id = session;
        cfg.keys.send_key = key_a;
        cfg.keys.recv_key = key_zero;
        auto res = transport::DatagramCipher::create(std::move(cfg));
        CHECK_FALSE(res.ok());
        CHECK(res.error().code == ithaca::ErrorCode::InvalidArgument);
    }

    // Shodne klice send_key == recv_key
    {
        transport::DatagramCipherConfig cfg;
        cfg.session_id = session;
        cfg.keys.send_key = key_a;
        cfg.keys.recv_key = key_a;
        auto res = transport::DatagramCipher::create(std::move(cfg));
        CHECK_FALSE(res.ok());
        CHECK(res.error().code == ithaca::ErrorCode::InvalidArgument);
    }
}

TEST_CASE("DatagramCipher bidirectional seal/open, empty/max payload, and AES-256-GCM") {
    for (const auto alg : {crypto::AeadAlgorithm::ChaCha20Poly1305, crypto::AeadAlgorithm::Aes256Gcm}) {
        auto [alice, bob] = makeCipherPair(0x55, 0x20, alg);

        // Prazdny payload (napr. overeny keepalive)
        auto wire_empty = alice.seal({}, 0);
        REQUIRE(wire_empty.ok());
        CHECK(wire_empty.value().size() == transport::kDatagramOverhead);
        auto dec_empty = bob.open(wire_empty.value());
        REQUIRE(dec_empty.ok());
        CHECK(dec_empty.value().seq == 1);
        CHECK(dec_empty.value().stream_tag == 0);
        CHECK(dec_empty.value().payload.empty());

        // Maximalni payload kMaxDatagramPayload (1180 B -> celkem <= 1232 B)
        std::vector<uint8_t> max_payload(transport::kMaxDatagramPayload);
        for (size_t i = 0; i < max_payload.size(); ++i) max_payload[i] = static_cast<uint8_t>(i & 0xFFu);

        auto wire_max = bob.seal(max_payload, 0x0102);
        REQUIRE(wire_max.ok());
        CHECK(wire_max.value().size() == transport::kMaxDatagramWireSize);
        CHECK(wire_max.value().size() <= 1232);

        auto dec_max = alice.open(wire_max.value());
        REQUIRE(dec_max.ok());
        CHECK(dec_max.value().seq == 1);
        CHECK(dec_max.value().stream_tag == 0x0102);
        CHECK(dec_max.value().payload == max_payload);

        // Prekroceni MTU (1181 B) se odmitne
        std::vector<uint8_t> too_big(transport::kMaxDatagramPayload + 1, 0xAA);
        auto bad_seal = alice.seal(too_big, 1);
        CHECK_FALSE(bad_seal.ok());
        CHECK(bad_seal.error().code == ithaca::ErrorCode::InvalidArgument);

        CHECK(alice.stats().packets_sent == 1);
        CHECK(alice.stats().packets_received == 1);
        CHECK(bob.stats().packets_sent == 1);
        CHECK(bob.stats().packets_received == 1);
    }
}

TEST_CASE("DatagramCipher anti-replay window rejects duplicates and old packets, allows out-of-order inside 64") {
    auto [alice, bob] = makeCipherPair(0x11, 0x33);

    // Predgenerujeme 70 paketu (seq 1 .. 70)
    std::vector<std::vector<uint8_t>> packets;
    packets.reserve(70);
    for (int i = 1; i <= 70; ++i) {
        const std::vector<uint8_t> body = {static_cast<uint8_t>(i)};
        auto wire = alice.seal(body, static_cast<uint16_t>(i));
        REQUIRE(wire.ok());
        packets.push_back(wire.take());
    }

    // Doruceni mimo poradi: nejdrive seq 10, pak 5, 1, 9, 2 (vse v 64paketovem okne)
    for (int seq : {10, 5, 1, 9, 2}) {
        auto opened = bob.open(packets[static_cast<size_t>(seq - 1)]);
        REQUIRE(opened.ok());
        CHECK(opened.value().seq == static_cast<uint64_t>(seq));
        CHECK(opened.value().payload == std::vector<uint8_t>{static_cast<uint8_t>(seq)});
    }

    // Duplicitni seq 5 a seq 10 se odmitnou jako replay
    auto dup5 = bob.open(packets[4]);
    CHECK_FALSE(dup5.ok());
    CHECK(dup5.error().code == ithaca::ErrorCode::VerificationFailed);
    auto dup10 = bob.open(packets[9]);
    CHECK_FALSE(dup10.ok());
    CHECK(dup10.error().code == ithaca::ErrorCode::VerificationFailed);
    CHECK(bob.stats().packets_dropped_replay == 2);

    // Posuneme horni hranici okna na seq 68 -> okno pokryva [5 .. 68]
    auto p68 = bob.open(packets[67]);
    REQUIRE(p68.ok());
    CHECK(p68.value().seq == 68);

    // seq 5 je presne na okraji okna (uz videno) -> replay
    CHECK_FALSE(bob.open(packets[4]).ok());
    // seq 6 jeste nebylo videno a je uvnitr okna (68 - 6 = 62 < 64) -> projde!
    auto p6 = bob.open(packets[5]);
    REQUIRE(p6.ok());
    CHECK(p6.value().seq == 6);

    // seq 4 je mimo 64paketove okno (68 - 4 = 64 >= 64) -> odmitnuto jako replay
    auto p4 = bob.open(packets[3]);
    CHECK_FALSE(p4.ok());
    CHECK(p4.error().code == ithaca::ErrorCode::VerificationFailed);

    // seq 3 take mimo okno -> odmitnuto jako replay
    auto p3 = bob.open(packets[2]);
    CHECK_FALSE(p3.ok());
    CHECK(p3.error().code == ithaca::ErrorCode::VerificationFailed);

    CHECK(bob.stats().packets_dropped_replay == 5);
    CHECK(bob.stats().packets_dropped_auth == 0);
}

TEST_CASE("DatagramCipher anti-replay exact window boundary diff == 63 passes unseen, diff == 64 rejected") {
    auto [alice, bob] = makeCipherPair(0x19, 0x3A);

    std::vector<std::vector<uint8_t>> packets;
    packets.reserve(70);
    for (int i = 1; i <= 70; ++i) {
        auto wire = alice.seal(std::vector<uint8_t>{static_cast<uint8_t>(i)}, 1);
        REQUIRE(wire.ok());
        packets.push_back(wire.take());
    }

    // Nejdrive dorucime seq 65 -> okno je [2 .. 65]
    auto p65 = bob.open(packets[64]);
    REQUIRE(p65.ok());
    CHECK(p65.value().seq == 65);

    // diff == 63 (seq = 2, dosud nevideny) -> musi projit!
    auto p2 = bob.open(packets[1]);
    REQUIRE(p2.ok());
    CHECK(p2.value().seq == 2);

    // Duplicitni seq = 2 po prijeti -> replay
    auto p2_dup = bob.open(packets[1]);
    CHECK_FALSE(p2_dup.ok());
    CHECK(p2_dup.error().code == ithaca::ErrorCode::VerificationFailed);

    // diff == 64 (seq = 1, dosud nevideny, presne za hranici okna) -> odmitnut jako replay!
    auto p1 = bob.open(packets[0]);
    CHECK_FALSE(p1.ok());
    CHECK(p1.error().code == ithaca::ErrorCode::VerificationFailed);
    CHECK(bob.stats().packets_dropped_replay == 2);
}

TEST_CASE("DatagramCipher rejects malformed headers and invalid packet sizes") {
    auto [alice, bob] = makeCipherPair(0x21, 0x3B);
    auto wire = alice.seal(std::vector<uint8_t>{1, 2, 3, 4}, 1);
    REQUIRE(wire.ok());

    // 1. Prilis kratky paket (< kDatagramOverhead)
    const std::vector<uint8_t> too_short(transport::kDatagramOverhead - 1, 0x01);
    auto r_short = bob.open(too_short);
    CHECK_FALSE(r_short.ok());
    CHECK(r_short.error().code == ithaca::ErrorCode::Format);

    // 2. Prilis dlouhy paket (> kMaxDatagramWireSize)
    std::vector<uint8_t> too_long(transport::kMaxDatagramWireSize + 1, 0x00);
    too_long[0] = transport::kDatagramVersion;
    too_long[11] = 1;
    auto r_long = bob.open(too_long);
    CHECK_FALSE(r_long.ok());
    CHECK(r_long.error().code == ithaca::ErrorCode::Format);

    // 3. Neplatna verze (!= 1)
    auto bad_ver = wire.value();
    bad_ver[0] = 2;
    auto r_ver = bob.open(bad_ver);
    CHECK_FALSE(r_ver.ok());
    CHECK(r_ver.error().code == ithaca::ErrorCode::Format);

    // 4. Nenulove flags
    auto bad_flags = wire.value();
    bad_flags[1] = 0x01;
    auto r_flags = bob.open(bad_flags);
    CHECK_FALSE(r_flags.ok());
    CHECK(r_flags.error().code == ithaca::ErrorCode::Format);

    // 5. seq == 0
    auto bad_seq = wire.value();
    for (size_t i = 4; i < 12; ++i) bad_seq[i] = 0;
    auto r_seq = bob.open(bad_seq);
    CHECK_FALSE(r_seq.ok());
    CHECK(r_seq.error().code == ithaca::ErrorCode::Format);

    CHECK(bob.stats().packets_dropped_auth == 5);
    CHECK(bob.stats().packets_dropped_replay == 0);
}

TEST_CASE("DatagramCipher rejects tampered tag, ciphertext, header, and wrong session_id without shifting replay window") {
    auto [alice, bob] = makeCipherPair(0x77, 0x44);

    const std::vector<uint8_t> payload = {'h', 'e', 'l', 'l', 'o'};
    auto wire1 = alice.seal(payload, 7);
    auto wire2 = alice.seal(payload, 7);
    REQUIRE(wire1.ok());
    REQUIRE(wire2.ok());

    // 1. Zfalsovany AEAD tag
    auto bad_tag = wire1.value();
    bad_tag.back() ^= 0x01;
    CHECK_FALSE(bob.open(bad_tag).ok());

    // 2. Zfalsovany ciphertext
    auto bad_ct = wire1.value();
    bad_ct[transport::kDatagramHeaderSize] ^= 0x80;
    CHECK_FALSE(bob.open(bad_ct).ok());

    // 3. Zfalsovany stream_tag v hlavicce (overovany v AAD)
    auto bad_stream = wire1.value();
    bad_stream[3] ^= 0x01;
    CHECK_FALSE(bob.open(bad_stream).ok());

    // 4. Zfalsovane vysoke seq (nesmi posunout anti-replay okno!)
    auto forged_high_seq = wire1.value();
    forged_high_seq[4] = 0x00;
    forged_high_seq[5] = 0x00;
    forged_high_seq[6] = 0x00;
    forged_high_seq[7] = 0x00;
    forged_high_seq[8] = 0x00;
    forged_high_seq[9] = 0x01;
    forged_high_seq[10] = 0x00;
    forged_high_seq[11] = 0x00;   // seq = 65536
    CHECK_FALSE(bob.open(forged_high_seq).ok());
    CHECK_FALSE(bob.hasReceived());

    // 5. Cizi session_id
    auto [other_alice, other_bob] = makeCipherPair(0x77, 0x99);
    (void)other_bob;
    auto wrong_session_wire = other_alice.seal(payload, 7);
    REQUIRE(wrong_session_wire.ok());
    CHECK_FALSE(bob.open(wrong_session_wire.value()).ok());

    CHECK(bob.stats().packets_dropped_auth == 5);
    CHECK(bob.stats().packets_dropped_replay == 0);

    // Puvodni legitimni pakety 1 a 2 musi stale projit (stav okna zustal nedotcen)
    auto ok1 = bob.open(wire1.value());
    auto ok2 = bob.open(wire2.value());
    REQUIRE(ok1.ok());
    REQUIRE(ok2.ok());
    CHECK(ok1.value().payload == payload);
    CHECK(ok2.value().seq == 2);

    // Po close() vsechny operace selzou
    alice.close();
    bob.close();
    CHECK(alice.isClosed());
    CHECK_FALSE(alice.seal(payload).ok());
    CHECK_FALSE(bob.open(wire1.value()).ok());
}

TEST_CASE("NoiseDatagramLink bidirectional loopback UDP transfer, strict peer check, and wake/close") {
    auto sock_a = openSocket();
    auto sock_b = openSocket();
    auto sock_attacker = openSocket();

    const auto secret = makeSecret(0x2A);
    const auto session = makeSessionId(0x88);
    auto keys_a = transport::deriveDatagramKeys(secret, session, true);
    auto keys_b = transport::deriveDatagramKeys(secret, session, false);
    REQUIRE(keys_a.ok());
    REQUIRE(keys_b.ok());

    // Neotevreny UdpProbe (localPort() == 0) se musi odmitnout
    {
        auto unopened = std::make_shared<net::UdpProbe>();
        transport::NoiseDatagramLinkOptions unopened_opt;
        unopened_opt.socket = unopened;
        unopened_opt.peer = loopback(sock_b->localPort());
        unopened_opt.keys = keys_a.value();
        unopened_opt.session_id = session;
        unopened_opt.allow_loopback = true;
        auto rejected = transport::createNoiseDatagramLink(std::move(unopened_opt));
        CHECK_FALSE(rejected.ok());
        CHECK(rejected.error().code == ithaca::ErrorCode::InvalidArgument);
    }

    // Bez allow_loopback se 127.0.0.1 odmitne
    {
        transport::NoiseDatagramLinkOptions bad_opt;
        bad_opt.socket = sock_a;
        bad_opt.peer = loopback(sock_b->localPort());
        bad_opt.keys = keys_a.value();
        bad_opt.session_id = session;
        bad_opt.allow_loopback = false;
        auto rejected = transport::createNoiseDatagramLink(std::move(bad_opt));
        CHECK_FALSE(rejected.ok());
        CHECK(rejected.error().code == ithaca::ErrorCode::InvalidArgument);
    }

    transport::NoiseDatagramLinkOptions opt_a;
    opt_a.socket = sock_a;
    opt_a.peer = loopback(sock_b->localPort());
    opt_a.keys = keys_a.take();
    opt_a.session_id = session;
    opt_a.allow_loopback = true;

    transport::NoiseDatagramLinkOptions opt_b;
    opt_b.socket = sock_b;
    opt_b.peer = loopback(sock_a->localPort());
    opt_b.keys = keys_b.take();
    opt_b.session_id = session;
    opt_b.allow_loopback = true;

    auto link_a = transport::createNoiseDatagramLink(std::move(opt_a));
    auto link_b = transport::createNoiseDatagramLink(std::move(opt_b));
    REQUIRE(link_a.ok());
    REQUIRE(link_b.ok());

    // Utok ze spatne adresy (sock_attacker != sock_a): musi se zahodit bez ovlivneni stavu
    const std::vector<uint8_t> junk(64, 0xCC);
    sock_attacker->sendDatagram(loopback(sock_b->localPort()), junk);

    // A -> B legitimni audio datagram
    const std::vector<uint8_t> audio = {1, 2, 3, 4, 5, 6, 7, 8};
    REQUIRE(link_a.value()->send(audio, 1).ok());

    auto recv_b = link_b.value()->receive(1000);
    REQUIRE(recv_b.ok());
    CHECK(recv_b.value().seq == 1);
    CHECK(recv_b.value().stream_tag == 1);
    CHECK(recv_b.value().payload == audio);
    CHECK(recv_b.value().from == loopback(sock_a->localPort()));
    CHECK(link_b.value()->stats().packets_received == 1);
    CHECK(link_b.value()->stats().packets_dropped_auth == 1);

    // B -> A legitimni video datagram
    const std::vector<uint8_t> video(1024, 0x5A);
    REQUIRE(link_b.value()->send(video, 2).ok());

    auto recv_a = link_a.value()->receive(1000);
    REQUIRE(recv_a.ok());
    CHECK(recv_a.value().seq == 1);
    CHECK(recv_a.value().stream_tag == 2);
    CHECK(recv_a.value().payload == video);

    // wake() prerusi blokujici receive()
    std::thread waker_thread([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        link_a.value()->wake();
    });
    auto woken = link_a.value()->receive(2000);
    waker_thread.join();
    CHECK_FALSE(woken.ok());
    CHECK(woken.error().code == ithaca::ErrorCode::Cancelled);

    // close() zakaze dalsi send/receive
    link_a.value()->close();
    CHECK(link_a.value()->isClosed());
    CHECK(link_a.value()->send(audio, 1).code == ithaca::ErrorCode::Io);
    CHECK(link_a.value()->receive(10).error().code == ithaca::ErrorCode::Io);
}

TEST_CASE("NoiseDatagramLink authenticated peer migration requires valid AEAD and strictly higher seq") {
    auto sock_a1 = openSocket();
    auto sock_a2 = openSocket();
    auto sock_b = openSocket();

    const auto secret = makeSecret(0x63);
    const auto session = makeSessionId(0x91);
    auto keys_a = transport::deriveDatagramKeys(secret, session, true);
    auto keys_b = transport::deriveDatagramKeys(secret, session, false);
    REQUIRE(keys_a.ok());
    REQUIRE(keys_b.ok());

    // Samostatny cipher na strane A, abychom mohli posilat autentizovane pakety ze dvou ruznych portu
    transport::DatagramCipherConfig a_cfg;
    a_cfg.keys = keys_a.take();
    a_cfg.session_id = session;
    auto cipher_a = transport::DatagramCipher::create(std::move(a_cfg));
    REQUIRE(cipher_a.ok());

    transport::NoiseDatagramLinkOptions opt_b;
    opt_b.socket = sock_b;
    opt_b.peer = loopback(sock_a1->localPort());
    opt_b.keys = keys_b.take();
    opt_b.session_id = session;
    opt_b.allow_loopback = true;
    opt_b.allow_peer_migration = true;

    auto link_b = transport::createNoiseDatagramLink(std::move(opt_b));
    REQUIRE(link_b.ok());

    const auto p1 = cipher_a.value().seal(std::vector<uint8_t>{10}, 1);
    const auto p2 = cipher_a.value().seal(std::vector<uint8_t>{20}, 1);
    const auto p3 = cipher_a.value().seal(std::vector<uint8_t>{30}, 1);
    REQUIRE(p1.ok());
    REQUIRE(p2.ok());
    REQUIRE(p3.ok());

    // Dorucime seq 2 z puvodniho portu sock_a1
    sock_a1->sendDatagram(loopback(sock_b->localPort()), p2.value());
    auto r2 = link_b.value()->receive(1000);
    REQUIRE(r2.ok());
    CHECK(r2.value().seq == 2);
    CHECK(link_b.value()->peer() == loopback(sock_a1->localPort()));

    // 1. Neautentizovany paket z noveho portu sock_a2 nesmi migrovat peer_
    auto forged = p3.value();
    forged.back() ^= 0xFF;
    sock_a2->sendDatagram(loopback(sock_b->localPort()), forged);

    // 2. Autentizovany paket se starsim seq (seq 1 < max 2) z noveho portu sock_a2 nesmi migrovat peer_
    sock_a2->sendDatagram(loopback(sock_b->localPort()), p1.value());

    // 3. Autentizovany paket s vyssim seq (seq 3 > max 2) z noveho portu sock_a2 peer_ zmigruje!
    sock_a2->sendDatagram(loopback(sock_b->localPort()), p3.value());

    auto r3 = link_b.value()->receive(1000);
    REQUIRE(r3.ok());
    CHECK(r3.value().seq == 3);
    CHECK(r3.value().payload == std::vector<uint8_t>{30});
    CHECK(r3.value().from == loopback(sock_a2->localPort()));
    CHECK(link_b.value()->peer() == loopback(sock_a2->localPort()));
    CHECK(link_b.value()->stats().packets_dropped_auth == 2);
}

TEST_CASE("NoiseDatagramLink: nulove session_id se odmitne a zavreny soket vrati Io bez busy-loopu") {
    const auto secret = makeSecret(0x44);
    const std::array<uint8_t, transport::kDatagramSessionIdSize> zero_session{};
    CHECK(transport::deriveDatagramKeys(secret, zero_session, true).error().code == ithaca::ErrorCode::InvalidArgument);

    const auto valid_session = makeSessionId(0x55);
    auto keys = transport::deriveDatagramKeys(secret, valid_session, true);
    REQUIRE(keys.ok());

    transport::DatagramCipherConfig bad_cfg;
    bad_cfg.keys = keys.take();
    bad_cfg.session_id = zero_session;
    CHECK(transport::DatagramCipher::create(std::move(bad_cfg)).error().code == ithaca::ErrorCode::InvalidArgument);

    // Zavreny UdpProbe (receiveDatagram vrati -1) na NoiseDatagramLink::receive musi okamzite skoncit ErrorCode::Io (ne 100% CPU smycka).
    auto sock_a = openSocket();
    auto sock_b = openSocket();
    auto keys_b = transport::deriveDatagramKeys(secret, valid_session, false);
    REQUIRE(keys_b.ok());

    transport::NoiseDatagramLinkOptions opt_b;
    opt_b.socket = sock_b;
    opt_b.peer = loopback(sock_a->localPort());
    opt_b.keys = keys_b.take();
    opt_b.session_id = valid_session;
    opt_b.allow_loopback = true;
    auto link_b = transport::createNoiseDatagramLink(std::move(opt_b));
    REQUIRE(link_b.ok());

    sock_b->close();

    const auto started = std::chrono::steady_clock::now();
    const auto recv_res = link_b.value()->receive(500);
    const auto elapsed_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    CHECK_FALSE(recv_res.ok());
    CHECK(recv_res.error().code == ithaca::ErrorCode::Io);
    CHECK(elapsed_ms < 250);
}

TEST_CASE("DatagramCipher & NoiseDatagramLink prevent AEAD key/nonce reuse across Wi-Fi/LTE rebinds and block stale epoch replays") {
    const auto secret = makeSecret(0x7C);
    const auto session = makeSessionId(0xA5);

    auto init_keys_1 = transport::deriveDatagramKeys(secret, session, true);
    auto init_keys_2 = transport::deriveDatagramKeys(secret, session, true);
    auto resp_keys = transport::deriveDatagramKeys(secret, session, false);
    REQUIRE(init_keys_1.ok());
    REQUIRE(init_keys_2.ok());
    REQUIRE(resp_keys.ok());

    transport::DatagramCipherConfig cfg_a1;
    cfg_a1.keys = init_keys_1.take();
    cfg_a1.session_id = session;
    auto alice_1 = transport::DatagramCipher::create(std::move(cfg_a1));
    REQUIRE(alice_1.ok());

    transport::DatagramCipherConfig cfg_a2;
    cfg_a2.keys = init_keys_2.take();
    cfg_a2.session_id = session;
    auto alice_2 = transport::DatagramCipher::create(std::move(cfg_a2));
    REQUIRE(alice_2.ok());

    transport::DatagramCipherConfig cfg_b;
    cfg_b.keys = resp_keys.take();
    cfg_b.session_id = session;
    auto bob = transport::DatagramCipher::create(std::move(cfg_b));
    REQUIRE(bob.ok());

    // Dve instance zalozeny nad identickymi zakladnimi klici a session_id maji odlisny link_id
    // a jejich prvni datagramy (seq == 1, shodny plaintext) maji zcela odlisny ciphertext i tag!
    CHECK(alice_1.value().sendLinkId() != alice_2.value().sendLinkId());
    const std::vector<uint8_t> same_frame = {'o', 'p', 'u', 's', '-', 'f', 'r', 'a', 'm', 'e', '-', '1'};
    auto wire_a1_seq1 = alice_1.value().seal(same_frame, 1);
    auto wire_a1_seq2 = alice_1.value().seal(same_frame, 1);
    auto wire_a2_seq1 = alice_2.value().seal(same_frame, 1);
    REQUIRE(wire_a1_seq1.ok());
    REQUIRE(wire_a1_seq2.ok());
    REQUIRE(wire_a2_seq1.ok());
    CHECK(wire_a1_seq1.value() != wire_a2_seq1.value());
    // Porovname i samotne sifrovane telo + AEAD tag (mimo hlavicku): odlisny HKDF podklic i nonce!
    const auto ct_a1 = std::vector<uint8_t>(wire_a1_seq1.value().begin() + transport::kDatagramHeaderSize,
                                            wire_a1_seq1.value().end());
    const auto ct_a2 = std::vector<uint8_t>(wire_a2_seq1.value().begin() + transport::kDatagramHeaderSize,
                                            wire_a2_seq1.value().end());
    CHECK(ct_a1 != ct_a2);

    // Bob prijme seq 1 z prvni instance (Wi-Fi), pote po rebindu prijme seq 1 z druhe instance (LTE),
    // a jakykoli pozdejsi paket ze stare epochy (i dosud nevideny seq 2 z alice_1!) odmitne jako replay!
    auto dec_1 = bob.value().open(wire_a1_seq1.value());
    REQUIRE(dec_1.ok());
    CHECK(dec_1.value().seq == 1);
    CHECK(dec_1.value().payload == same_frame);

    auto dec_2 = bob.value().open(wire_a2_seq1.value());
    REQUIRE(dec_2.ok());
    CHECK(dec_2.value().seq == 1);
    CHECK(dec_2.value().payload == same_frame);

    auto stale_replay = bob.value().open(wire_a1_seq2.value());
    CHECK_FALSE(stale_replay.ok());
    CHECK(stale_replay.error().code == ithaca::ErrorCode::VerificationFailed);
    CHECK(bob.value().stats().packets_dropped_replay == 1);

    // Overeni na zivych UDP soketech: rebind volajiciho na novy UDP port (seq zacina znovu od 1)
    // projde do existujiciho NoiseDatagramLink s allow_peer_migration = true.
    auto sock_wifi = openSocket();
    auto sock_lte = openSocket();
    auto sock_bob = openSocket();

    auto k_wifi = transport::deriveDatagramKeys(secret, session, true);
    auto k_lte = transport::deriveDatagramKeys(secret, session, true);
    auto k_bob = transport::deriveDatagramKeys(secret, session, false);
    REQUIRE(k_wifi.ok());
    REQUIRE(k_lte.ok());
    REQUIRE(k_bob.ok());

    transport::NoiseDatagramLinkOptions opt_wifi;
    opt_wifi.socket = sock_wifi;
    opt_wifi.peer = loopback(sock_bob->localPort());
    opt_wifi.keys = k_wifi.take();
    opt_wifi.session_id = session;
    opt_wifi.allow_loopback = true;
    auto link_wifi = transport::createNoiseDatagramLink(std::move(opt_wifi));
    REQUIRE(link_wifi.ok());

    transport::NoiseDatagramLinkOptions opt_bob;
    opt_bob.socket = sock_bob;
    opt_bob.peer = loopback(sock_wifi->localPort());
    opt_bob.keys = k_bob.take();
    opt_bob.session_id = session;
    opt_bob.allow_loopback = true;
    opt_bob.allow_peer_migration = true;
    auto link_bob = transport::createNoiseDatagramLink(std::move(opt_bob));
    REQUIRE(link_bob.ok());

    for (uint8_t i = 1; i <= 5; ++i) {
        REQUIRE(link_wifi.value()->send(std::vector<uint8_t>{i}, 1).ok());
        auto got = link_bob.value()->receive(1000);
        REQUIRE(got.ok());
        CHECK(got.value().seq == i);
    }
    link_wifi.value()->close();

    transport::NoiseDatagramLinkOptions opt_lte;
    opt_lte.socket = sock_lte;
    opt_lte.peer = loopback(sock_bob->localPort());
    opt_lte.keys = k_lte.take();
    opt_lte.session_id = session;
    opt_lte.allow_loopback = true;
    auto link_lte = transport::createNoiseDatagramLink(std::move(opt_lte));
    REQUIRE(link_lte.ok());

    REQUIRE(link_lte.value()->send(std::vector<uint8_t>{0xEE}, 1).ok());
    auto migrated = link_bob.value()->receive(1000);
    REQUIRE(migrated.ok());
    CHECK(migrated.value().seq == 1);
    CHECK(migrated.value().payload == std::vector<uint8_t>{0xEE});
    CHECK(link_bob.value()->peer() == loopback(sock_lte->localPort()));
}
