// @component ap_testkit
// @purpose   Dvojice propojenych relaci mezi zarizenimi v pameti procesu (bez relay, bez site): pro testy protokolu aplikace nad device::Session.
// @depends   core, crypto, ap_device
// @thread    any
//
// Obe relace jsou skutecne device::Session nad skutecnym ap obalem (handshake, sifrovani, ramce,
// zpetny tlak, vlakno spojeni) - jen datova noha je trubka v pameti a ucet je docasny: dve nahodna
// softwarova zarizeni v jednom podepsanem seznamu (nebo zarizeni s klici volajiciho - caller_keys /
// target_keys, kdyz testovany kod overuje identitu protejsku). Klice ani seznam se nikam neukladaji.
//
//   auto pair = ithaca::testkit::sessionPair();          // obe strany uz jsou otevrene
//   REQUIRE(pair.ok());
//   pair.value().caller->send(bytes);
//   auto got = pair.value().target->receive(1000);
//
// Cil CMake ithaca::ap_testkit (jen s ITHACA_LIB_WITH_AP); jen pro testy, ne pro produkcni kod.
#pragma once

#include <ithaca/ap/device/session.h>
#include <ithaca/core/result.h>

#include <ithaca/crypto/device_keys.h>

#include <cstddef>
#include <memory>
#include <string>

namespace ithaca::testkit {

struct SessionPairOptions {
    std::string application = "test";   // jmeno aplikace svazane do ap obalu (Session::application())
    // Jak dlouho cekat na otevreni obou stran (waitOpen); 0 = necekat (relace se otevrou samy,
    // prvni receive / waitOpen na to pocka).
    int         open_timeout_ms = 10000;
    size_t      send_limit = 4u << 20;      // SessionConnection::Config::send_limit obou stran
    size_t      receive_limit = 4u << 20;   // SessionConnection::Config::receive_limit obou stran
    // Klice zarizeni stran (volitelne): nullptr = vygenerovat (vychozi). Zadane klice urci DeviceId
    // strany (deviceIdOf(signingPublicKey)), takze relace nese identitu zarizeni testovaneho kodu
    // (napr. adresar zarizeni, ktery peerDeviceId() overuje). Relace drzi sdileneho vlastnika, klice
    // proto smi zaniknout u volajiciho driv nez relace. Obe strany musi mit ruzne klice.
    std::shared_ptr<crypto::DeviceKeys> caller_keys;
    std::shared_ptr<crypto::DeviceKeys> target_keys;
};

struct SessionPair {
    std::unique_ptr<ap::device::Session> caller;   // volajici strana (incoming() == false)
    std::unique_ptr<ap::device::Session> target;   // volana strana (incoming() == true)
};

// Zalozi docasny ucet se dvema zarizenimi a propoji je relaci v pameti. Kazda relace drzi sve klice
// sama (smi prezit tu druhou i objekt SessionPair). Zavreni jedne strany (close() nebo zanik) da
// druhe radny konec (Received::closed, clean).
// Chyba: Internal (klice, seznam), InvalidArgument (spatne volby, stejne klice obou stran), Timeout / Io / VerificationFailed
// (relace se v open_timeout_ms neotevrela). Vlakno: libovolne. NENI RT-SAFE.
Result<SessionPair> sessionPair(const SessionPairOptions& options = {});

}  // namespace ithaca::testkit
