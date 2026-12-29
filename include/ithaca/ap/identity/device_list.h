// @component ap_identity
// @purpose   Seznam zarizeni podepsany uzivatelskym klicem: kodovani, prisny rozbor, podpis, pravidla prijeti a nova verze.
// @depends   core, crypto, log, ap_secure
// @thread    any
//
// Seznam je jedine, co rika, ktera zarizeni patri k uctu. Relay ho jen prenasi; duveru nese
// podpis uzivatelskym klicem (ECDSA P-256, RFC 6979), ktery relay nema.
// Zavazny format: docs/protocols/ap-registry.md.
//
//   list_bytes          deterministicke CBOR {realm, devices, user_id, version, issued_at, previous_list_hash}
//   list_hash           SHA-256(list_bytes)
//   signature           ECDSA("ap-list/1" || list_bytes) uzivatelskym klicem, r || s
//   signed_device_list  CBOR pole [list_bytes, signature] - tak seznam cestuje a je ulozeny
//
// list_bytes koduje JEN ten, kdo podepisuje (createFirstDeviceList, addDeviceToList); vsichni
// ostatni pracuji s prijatymi bajty a nikdy je nekoduji znovu. Hashuji a porovnavaji se jen
// list_bytes, nikdy podpis.
// Vrstva je bez I/O: zadne soubory ani sit; cas (issued_at) se predava.
// Vlakno: libovolne mimo RT. Chyba Internal u vsech funkci = selhani kryptograficke knihovny.
#pragma once

#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/log/log.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::identity {

using crypto::ByteView;
using secure::DeviceId;

inline constexpr size_t kDeviceListMaxDevices = 64;
inline constexpr size_t kDeviceNameMaxBytes = 64;
// Nejvetsi cas ve zpravach protokolu (schema `timestamp`): 2^40 - 1 sekund od epochy.
inline constexpr uint64_t kTimestampMax = 1099511627775ull;

enum class DeviceClass : uint8_t { Computer, Phone };

// "computer" / "phone". Vlakno: libovolne, RT-SAFE.
const char* deviceClassName(DeviceClass device_class) noexcept;

// Zaznam zarizeni v seznamu.
struct DeviceEntry {
    std::string           name;                       // 1-64 B UTF-8, bez ridicich znaku
    uint64_t              added_at = 0;               // sekundy od epochy
    DeviceId              device_id{};                // otisk signing_key
    crypto::P256PublicKey signing_key{};
    DeviceClass           device_class = DeviceClass::Computer;
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256Signature key_agreement_signature{};  // ECDSA("ap-ka/2" || device_id || key_agreement_key || L(realm) || L(user_id))
};

// Obsah seznamu (list_bytes po rozboru).
struct DeviceList {
    std::string              realm;                 // [a-z][a-z0-9-]{0,31}
    std::vector<DeviceEntry> devices;               // 1-64, vzestupne podle device_id
    std::string              user_id;               // "u_" + 32 hex
    uint32_t                 version = 0;           // 1 .. 2^32-1
    uint64_t                 issued_at = 0;         // sekundy od epochy
    crypto::Sha256Digest     previous_list_hash{};  // u verze 1 same nuly
};

// Maji dve jmena zarizeni v seznamu stejne jmeno podle pravidla nahrazeni (kap. 5: nove zarizeni
// nahradi zarizeni stejneho jmena; prejmenovani na jmeno jineho zarizeni se odmitne)? Porovnani bez
// ohledu na velikost pismen ASCII, Latin-1 a Latin Extended-A ("Office-PC" = "office-pc",
// "Čtečka" = "čtečka"); ostatni znaky presne, zadna normalizace Unicode. Ocekava platne UTF-8
// (validDeviceName); neplatny zbytek jmena se do porovnani nezapocita. Aplikace tim pred schvalenim
// pozna, ktere zarizeni nove nahradi. Vlakno: libovolne.
//
//   if (sameDeviceName(own.name, request.device_name)) { /* schvaleni by nahradilo toto zarizeni */ }
bool sameDeviceName(std::string_view a, std::string_view b);

// Zakoduje seznam do list_bytes (zarizeni seradi podle device_id) a overi, ze vysledek je platny
// seznam podle kap. 3 (body 3-6). Chyba: InvalidArgument (obsah neni platny seznam).
Result<std::vector<uint8_t>> encodeDeviceList(const DeviceList& list);

// Prisne rozebere list_bytes a overi platnost obsahu (kap. 3, body 3-6): schema, verze 1 prave
// kdyz je predchozi hash nulovy, razeni a jedinecnost device_id, platne body, device_id = otisk
// klice, key_agreement_signature. Podpis seznamu NEOVERUJE (acceptDeviceList).
// Chyba: Format (obsah neni platny).
Result<DeviceList> parseDeviceList(ByteView list_bytes);

// SHA-256(list_bytes).
Result<crypto::Sha256Digest> deviceListHash(ByteView list_bytes);

// Obal [list_bytes, signature].
struct SignedDeviceList {
    std::vector<uint8_t>  list_bytes;
    crypto::P256Signature signature{};
};

// Zakoduje obal. Chybu nehlasi.
std::vector<uint8_t> encodeSignedDeviceList(ByteView list_bytes, const crypto::P256Signature& signature);
// Prisne dekoduje obal (kap. 3, bod 1): deterministicke CBOR pole o dvou prvcich (bajty; bajty
// delky 64), nic za nim. Podpis ani obsah neoveruje. Chyba: Format.
Result<SignedDeviceList> decodeSignedDeviceList(ByteView signed_device_list);

// Podepise list_bytes uzivatelskym klicem (skalar 32 B) a vrati obal signed_device_list.
// Chyba: InvalidArgument (neplatny soukromy klic).
Result<std::vector<uint8_t>> signDeviceList(ByteView list_bytes, ByteView user_private_key);

// ---- Pravidla prijeti (kap. 4) -------------------------------------------------------------------

// Vysledek pravidel prijeti. Jen Accepted meni drzeny seznam.
enum class ListVerdict : uint8_t { Accepted, Unchanged, Invalid, BadSignature, WrongAccount, Older, Fork, BrokenChain };

// "accepted", "unchanged", "invalid", "bad_signature", "wrong_account", "older", "fork",
// "broken_chain". Vlakno: libovolne, RT-SAFE.
const char* listVerdictName(ListVerdict verdict) noexcept;

// Ucet prijemce: uzivatelsky klic, ktery zarizeni zna (samo ho vytvorilo, nebo z nej pocitalo
// potvrzeny parovaci kod), a jeho user_id a realm.
struct Account {
    crypto::P256PublicKey user_public_key{};
    std::string           user_id;
    std::string           realm;
};

struct ListDecision {
    ListVerdict          verdict = ListVerdict::Invalid;
    // Obal se podarilo precist (plati list_bytes a list_hash) - i u BadSignature a Invalid obsahu:
    bool                 envelope_valid = false;
    std::vector<uint8_t> list_bytes;
    crypto::Sha256Digest list_hash{};
    // Seznam prosel podpisem i rozborem obsahu (plati list) - vse krome Invalid a BadSignature:
    bool                 content_valid = false;
    DeviceList           list;
};

// Pouzije pravidla prijeti v zavaznem poradi: obal -> podpis -> obsah -> ucet -> drzeny seznam.
// `held_list_bytes` jsou list_bytes drzeneho seznamu (prazdne = zarizeni zadny nedrzi); musi to
// byt driv prijaty platny seznam. Chyba (Result): InvalidArgument (drzeny seznam neni platny),
// Internal; vysledek pravidel je v ListDecision::verdict.
Result<ListDecision> acceptDeviceList(ByteView signed_device_list, const Account& account, ByteView held_list_bytes);

// Je zarizeni s timto id a podpisovym klicem v seznamu?
bool isDeviceInList(const DeviceList& list, const DeviceId& device_id, const crypto::P256PublicKey& signing_key) noexcept;

// ---- Nova verze seznamu (kap. 5) - dela jen pocitac, ktery drzi uzivatelsky klic -----------------

// Zarizeni, ktere se do seznamu zapisuje.
struct NewDevice {
    std::string           name;
    DeviceClass           device_class = DeviceClass::Computer;
    crypto::P256PublicKey signing_key{};
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256Signature key_agreement_signature{};
};

struct SignedListResult {
    std::vector<uint8_t>  signed_device_list;     // obal k odeslani a ulozeni
    std::vector<uint8_t>  list_bytes;
    crypto::Sha256Digest  list_hash{};
    uint32_t              version = 0;
    size_t                device_count = 0;
    std::vector<DeviceId> replaced_device_ids;    // zaznamy vypustene kvuli shode jmena (R3)
};

// Prvni seznam uctu (registrace): verze 1, predchozi hash 32 nul, jedine zarizeni = toto,
// added_at = issued_at. Pred podpisem overi key_agreement_signature zarizeni.
// Je-li zadan logger, zapise udalost device_list_signed.
// Chyba: InvalidArgument (jmeno, user_id, realm, cas nebo klic nesplnuji format),
// VerificationFailed (key_agreement_signature neplati).
Result<SignedListResult> createFirstDeviceList(std::string_view user_id, std::string_view realm, const NewDevice& device,
                                               uint64_t issued_at, ByteView user_private_key,
                                               log::Logger* logger = nullptr);

// Nova verze s pridanym zarizenim: verze = drzena + 1, predchozi hash = hash drzeneho seznamu,
// nove zarizeni ma added_at = issued_at, ostatni zaznamy se prenesou beze zmeny. Zaznam se
// stejnym jmenem jako nove zarizeni (bez rozdilu velikosti pismen, viz docs/api) nebo se stejnym
// device_id v nove verzi chybi (nahrazeni, R3). Pred podpisem overi key_agreement_signature
// noveho zarizeni. Je-li zadan logger, zapise udalost device_list_signed.
// Chyba: InvalidArgument (drzeny seznam neni platny, seznam je plny, udaje nesplnuji format),
// VerificationFailed (key_agreement_signature neplati).
Result<SignedListResult> addDeviceToList(ByteView held_list_bytes, const NewDevice& device, uint64_t issued_at,
                                         ByteView user_private_key, log::Logger* logger = nullptr);

// Nova verze bez zarizeni `device_id` (odvolani): verze = drzena + 1, predchozi hash = hash
// drzeneho seznamu, ostatni zaznamy beze zmeny; odvolane id je v replaced_device_ids.
// POZOR (docs/ap/design.md, R3): odvolany pocitac dal zna uzivatelsky klic - odvolani ho
// odpoji od relay a ostatnich zarizeni, ale ucet pred nim plne ochrani az vymena klice.
// Je-li zadan logger, zapise udalost device_list_signed.
// Chyba: InvalidArgument (drzeny seznam neni platny, verze je vycerpana, zarizeni je jedine v
// seznamu), NotFound (zarizeni v seznamu neni).
Result<SignedListResult> removeDeviceFromList(ByteView held_list_bytes, const DeviceId& device_id, uint64_t issued_at,
                                              ByteView user_private_key, log::Logger* logger = nullptr);

// Nova verze, ve ktere ma zarizeni `device_id` jmeno `name`; vse ostatni beze zmeny.
// Je-li zadan logger, zapise udalost device_list_signed.
// Chyba: InvalidArgument (drzeny seznam neni platny, verze je vycerpana, jmeno nesplnuje format,
// je stejne jako dosud nebo ho uz nese jine zarizeni - porovnani jako u nahrazeni),
// NotFound (zarizeni v seznamu neni).
Result<SignedListResult> renameDeviceInList(ByteView held_list_bytes, const DeviceId& device_id, std::string_view name,
                                            uint64_t issued_at, ByteView user_private_key, log::Logger* logger = nullptr);

}  // namespace ithaca::ap::identity
