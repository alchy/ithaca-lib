// @component ap_device
// @purpose   Relace mezi dvema zarizenimi pro aplikace: Session (sifrovany proud bajtu, cekani s probuzenim z jineho vlakna) a SessionInfo; samostatna hlavicka pro kod, ktery relaci jen pouziva a Device nepotrebuje.
// @depends   core, ap_control, ap_connection
// @thread    any
//
// Relace vznika z Device::connectTo / acceptIncoming (device.h), v testech ze
// ithaca::testkit::sessionPair (testkit/session_pair.h), nebo nad vlastnim spojenim Session::adopt.
// Kod, ktery relaci jen cte a pise (protokol aplikace nad relaci), includuje jen tuto hlavicku.
//
//   for (;;) {
//       Session::Received got = session.receive(-1);    // ceka na data, konec nebo wake()
//       consume(got.data);
//       if (got.closed) break;
//       flushOutgoingQueue(session);                    // po wake(): jine vlakno neco zaradilo k odeslani
//   }
//   // jine vlakno:  queue.push(bytes);  session.wake();
//
// Vlakna: metody smi volat libovolne vlakno; waitOpen() a receive() jen jedno vlakno zaroven.
// wake() smi volat kdokoli a kdykoli (i opakovane, i po close()). NENI RT-SAFE.
#pragma once

#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/messages.h>
#include <ithaca/core/result.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::ap::device {

// Otevrena relace (pro kartu Spojeni a Prichozi).
struct SessionInfo {
    control::Id16     session_id{};
    control::DeviceId peer_device_id{};
    std::string       peer_name;
    std::string       application;
    bool              incoming = false;
    uint64_t          opened_at_ms = 0;
    uint64_t          bytes_sent = 0;
    uint64_t          bytes_received = 0;
    std::string       path = "relay";   // "relay" | "direct <adresa>:<port>"
    std::string       path_reason;      // kdyz path = relay: kod duvodu (viz Session::pathReason), jinak prazdne
    std::string       path_detail;      // kratka anglicka veta k duvodu
    // std::nullopt = vlastni ucet; hodnota = overeny user_fp ciziho kontaktu z ContactPeers.
    std::optional<std::array<uint8_t, 32>> peer_account_fp;
};

class Device;
class DeviceCore;
class SessionPath;

// Relace s jinym zarizenim uctu (sifrovany proud bajtu od konce ke konci). Vznika z
// Device::connectTo / acceptIncoming; smi prezit Device (profil pak zustava zamceny, dokud relace zije).
// Vlakna: metody smi volat libovolne vlakno; receive() jen jedno vlakno zaroven.
class Session {
public:
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    struct Received {
        std::vector<uint8_t> data;                              // prijata data v poradi (smi byt prazdna)
        bool                 closed = false;                    // relace skoncila a vsechna data jsou prectena
        bool                 clean = false;                     // radne zavreni (zaviraci ramec)
        control::CloseReason reason = control::CloseReason::None;
        std::string          failure;                           // relace se neotevrela: duvod handshaku ("peer_unknown", ...)
        // receive() skoncil drive kvuli wake() (smi nest i data, ktera prisla zaroven). Bez wake() vzdy false.
        bool                 woken = false;
    };

    // Relace nad hotovym spojenim bez Device: testy (testkit::sessionPair) a aplikace, ktere si
    // SessionConnection otevrou samy. `info` popisuje relaci (id, protejsek, aplikace, smer);
    // `keep_alive` drzi, co musi zit stejne dlouho jako spojeni (klice zarizeni, logger z konfigurace) -
    // uvolni se az po zavreni spojeni. Takova relace neni v Device::sessions() a zmeny seznamu
    // zarizeni od protejsku nikam nepredava. Chyba: InvalidArgument (connection je nullptr).
    // Vlakno: libovolne.
    static Result<std::unique_ptr<Session>> adopt(std::unique_ptr<connection::SessionConnection> connection,
                                                  SessionInfo info, std::shared_ptr<const void> keep_alive = nullptr);

    const control::Id16&     sessionId() const noexcept { return info_.session_id; }
    const control::DeviceId& peerDeviceId() const noexcept { return info_.peer_device_id; }
    const std::string&       peerName() const noexcept { return info_.peer_name; }
    const std::string&       application() const noexcept { return info_.application; }
    bool                     incoming() const noexcept { return info_.incoming; }
    // std::nullopt = vlastni ucet; hodnota = overeny user_fp ciziho kontaktu z ContactPeers.
    std::optional<std::array<uint8_t, 32>> peerAccountFp() const noexcept { return info_.peer_account_fp; }

    // Ceka, az je protejsek overeny a jdou data. Chyba: Timeout, Io (noha se neotevrela nebo
    // relace skoncila), VerificationFailed (protejsek neprosel overenim - text nese duvod).
    // wake() behem cekani waitOpen neprerusi; probuzeni se ale neztrati - dostane ho pristi receive().
    Status   waitOpen(int timeout_ms);
    // Data protejsku; pri zahlcene lince ceka. Chyba: InvalidArgument (relace neni otevrena), Io (skoncila).
    Status   send(control::ByteView data);
    // Ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze) na data, konec relace nebo wake().
    // Probuzeni: Received::woken = true (data jen ta, ktera uz prisla; zadna se neztrati).
    Received receive(int timeout_ms);
    // Probudi receive() jineho vlakna: cekajici receive() se hned vrati s Received::woken = true.
    // Kdyz zrovna nikdo neceka, probuzeni se zapamatuje a vrati se pristi receive() (i receive(0));
    // vic volani pred jednim receive() da jedno probuzeni. Po zavreni relace nic nedela.
    // Kdo wake() nevola, nic nepozna. Vlakno: libovolne (i soucasne s receive()). Neblokuje dlouho
    // (jen kratky zamek fronty spojeni).
    void     wake() noexcept;
    // Stav a pocitadla bajtu.
    connection::SessionConnection::State state() const;
    // Pocet bajtu cekajicich na odeslani v podkladove lince (pro anti-HoL watermark).
    size_t   sendBacklogBytes() const noexcept;
    // Cesta dat: "relay" nebo "direct <adresa>:<port>" (plati po otevreni relace).
    std::string path() const;
    // Proc relace nejde primo (jen kdyz path() = "relay" a uz se rozhodlo): kod z vyctu direct_reason
    // katalogu logu - off, not_eligible, recent_failure, busy, helper_refused, helper_not_opened,
    // no_answer, no_address, no_path, internal, cancelled, not_offered (volany: volajici primou cestu
    // nenabidl), relay_first (volany: prvni data prisla po relay). Prazdne = jde primo nebo se
    // nerozhodlo (volany se dozvi cestu s prvnim bajtem). pathDetail() = kratka anglicka veta s cisly.
    std::string pathReason() const;
    std::string pathDetail() const;
    // Radne zavreni. Opakovane volani nic nedela.
    void     close();

private:
    friend class Device;
    friend class DeviceCore;
    Session(std::shared_ptr<DeviceCore> core, std::unique_ptr<connection::SessionConnection> connection, SessionInfo info,
            std::shared_ptr<SessionPath> path);
    void absorb(connection::SessionConnection::Batch& batch);

    // Prvni clen: zanika posledni, az po spojeni (adopt; u relaci z Device prazdne).
    std::shared_ptr<const void>                    keep_alive_;
    std::shared_ptr<DeviceCore>                    core_;         // nullptr = relace z adopt(), nebo jeste nezarazena / odmitnuta v DeviceCore::admit
    std::shared_ptr<connection::SessionConnection> connection_;
    SessionInfo                                    info_;
    std::shared_ptr<SessionPath>                   path_;
    // Vysledek cteni udalosti relace (jen vlakno, ktere vola waitOpen / receive).
    std::vector<uint8_t> buffered_;
    bool                 opened_ = false;
    bool                 ended_ = false;
    bool                 clean_ = false;
    bool                 verification_failed_ = false;
    bool                 wake_pending_ = false;   // probuzeni videne ve waitOpen(), pro pristi receive()
    control::CloseReason reason_ = control::CloseReason::None;
    std::string          failure_;
};

}  // namespace ithaca::ap::device
