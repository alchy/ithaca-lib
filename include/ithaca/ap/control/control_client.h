// @component ap_control
// @purpose   ControlClient: stavovy automat ridiciho spojeni na strane zarizeni (hello, registrace, pridani zarizeni, spojeni) bez I/O.
// @depends   core, crypto, log, ap_events, ap_secure, ap_identity
// @thread    any
//
// Sklada obal relay (secure::RelayChannelClient), kodek ridicich zprav a pravidla seznamu zarizeni
// (identity::DeviceListKeeper) do jednoho automatu:
//
//   bajty ze site -> receive()            takeOutput() -> bajty do site
//   operace aplikace (startRegistration, approveDeviceAdd, connect ...)
//   takeEvents() -> typovane udalosti (co se stalo a co ma aplikace ulozit)
//
// Automat nema sokety, vlakna ani hodiny: cas se predava (milisekundy od epochy UTC), nahoda jde
// portem RandomSource. Nic neuklada - co ma vrstva nad nim zapsat na disk (seznam, obaleny
// uzivatelsky klic, user_id), nese udalost. Po `hello` posila `ping` kazdych 25 s; 60 s bez prijate
// zpravy spojeni zavre. Na kazdy pozadavek ceka odpoved podle `request_id`; odpoved bez pozadavku,
// nedekodovatelna zprava nebo nezname oznameni = `bye` s duvodem `invalid` a konec.
//
// Duvera (zakon 2): relay je neduveryhodny. Automat proto sam overuje podpis dohodoveho klice
// noveho zarizeni, pocita parovaci kod, prijima seznam jen podle pravidel prijeti se znamym
// uzivatelskym klicem a uzivatelsky klic prijme jen kdyz jeho verejna cast sedi s klicem, ze
// ktereho pocital potvrzeny parovaci kod.
// Verze 2 (vyjednana v `hello`): nove zarizeni posila v `device_add_request` zavazek a nonce_b
// odhali jen jednou, az po nonce_a; schvalujici zarizeni zavazek overi, spocita kratky kod (SAS)
// a schvaleni pusti az potom (docs/ap/pairing.md). Nove zarizeni potvrdi kod az kdyz SAS zna.
// Relay se neveri: vyjednana verze musi byt z nabidky (jinak version_incompatible a konec spojeni),
// zadost bez zavazku ve verzi 2 se zamitne, druha zadost ke znamemu pairing_id se ignoruje
// (stejne klice) nebo zamitne (jine klice) a schvaleni chce overeny QR nebo potvrzeny kod.
//
// Log: udalosti katalogu (kanaly ap.secure, ap.identity, ap.service) do Config::logger.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT (podpis cipem smi blokovat).
// Chyby operaci: InvalidArgument (spatny stav automatu nebo parametr), Device / Internal (cip,
// kryptografie). Chyby protokolu prichazeji jako udalost OperationFailed.
#pragma once

#include <ithaca/ap/control/common.h>
#include <ithaca/ap/control/device_session.h>
#include <ithaca/ap/control/messages.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/identity/device_list_keeper.h>
#include <ithaca/ap/secure/pairing.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/x25519.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace ithaca::ap::control {

// Ucet, ktery zarizeni drzi z drivejska (nactene vrstvou nad automatem z disku).
struct ClientAccount {
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;   // drzeny seznam (signed_device_list)
    std::vector<uint8_t>  wrapped_user_key;     // ap.user_key.wrapped (113 B); prazdne = zarizeni klic nema (telefon)
};

// ---- Udalosti automatu ----------------------------------------------------------------------------

// Relay odpovedel na `hello`.
struct HelloCompleted {
    DeviceState            device_state = DeviceState::Unregistered;
    std::string            user_id;
    uint16_t               protocol_version = 0;
    std::optional<Pending> pending;              // rozpracovana operace, na kterou automat navazal
    bool                   registration_lost = false;   // zarizeni melo ucet, relay ho nezna (ucet zalozen znovu)
};
// Pozadavek skoncil chybou relay. `id` = registration_id / pairing_id / target_device_id, je-li znam.
struct OperationFailed {
    MessageType          operation = MessageType::Hello;
    ErrorInfo            error;
    std::vector<uint8_t> id;
    // Jen group_edges_sync: priznak `remove` odmitnuteho pozadavku (rozliseni zruseni / odchodu od
    // nahrady clenu, kdyz cekaji oba pozadavky se stejnym group_id). Jinak false.
    bool                 remove = false;
};
struct RegistrationCreated {
    Id16        registration_id{};
    std::string registration_code;               // 4 cislice k porovnani se strankou z e-mailu
    uint64_t    expires_at = 0;
};
struct RegistrationEmailConfirmed {
    Id16     registration_id{};
    uint64_t expires_at = 0;
};
struct RegistrationExpired {
    Id16 registration_id{};
};
struct RegistrationCancelled {
    Id16 registration_id{};
};
// Ucet je aktivni. Vrstva nad automatem ulozi seznam, user_id, uzivatelsky klic (verejny) a
// obaleny soukromy klic.
struct RegistrationCompleted {
    Id16                  registration_id{};
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
    std::vector<uint8_t>  wrapped_user_key;      // pro toto zarizeni (113 B)
};
struct DeviceAddCreated {
    Id16     pairing_id{};
    uint64_t expires_at = 0;
};
// Nove zarizeni: kod z telefonu prijat, parovaci kod je spocitany - ukazat uzivateli k porovnani.
// Verze 2 (parovani se zavazkem): `pairing_qr` = text QR k naskenovani schvalujicim zarizenim
// (hlavni cesta); kratky kod `pairing_sas` prijde az udalosti PairingSasReady.
struct DeviceAddCodeReady {
    Id16                  pairing_id{};
    crypto::P256PublicKey user_public_key{};
    secure::Fingerprint   pairing_code{};
    std::string           pairing_qr;            // verze 2; prazdne u verze 1
};
// Nove zarizeni: seznam a klic jsou overene. Vrstva nad automatem je ulozi; automat hned posle
// `hello` se seznamem (nasleduje HelloCompleted se stavem registered).
struct DeviceAddCompleted {
    Id16                  pairing_id{};
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
    std::vector<uint8_t>  wrapped_user_key;      // prazdne u telefonu
};
// Nove zarizeni: pridani skoncilo bez vysledku.
enum class DeviceAddEnd : uint8_t { Rejected, Expired, Discarded };
struct DeviceAddEnded {
    Id16         pairing_id{};
    DeviceAddEnd end = DeviceAddEnd::Rejected;
    std::string  discard_reason;                 // u Discarded: hodnota vyctu device_add_discard
};
// Schvalujici pocitac: prisla zadost o pridani; parovaci kod ukazat uzivateli.
struct DeviceAddRequested {
    Id16                    pairing_id{};
    std::string             device_name;
    DeviceClass             device_class = DeviceClass::Computer;
    DeviceId                new_device_id{};
    std::string             client_address;
    uint64_t                requested_at = 0;
    uint64_t                expires_at = 0;
    secure::Fingerprint     pairing_code{};
    std::optional<DeviceId> replaces_device_id;  // napoveda relay; co se nahradi, urci podpis seznamu
    // Verze 2: zadost nese zavazek - schvaleni az po claimDeviceAdd() a PairingSasReady (nebo
    // overenem QR); `pairing_sas` je tu vzdy prazdne, kod prinese PairingSasReady.
    bool                    commitment = false;
    std::string             pairing_sas;
};
// Schvalujici pocitac: relay prijal rozhodnuti tohoto pocitace.
struct DeviceAddDecided {
    Id16 pairing_id{};
    bool approved = false;
};
// Schvalujici pocitac: o zadosti rozhodl jiny pocitac nebo vyprsela.
struct DeviceAddResolvedElsewhere {
    Id16                    pairing_id{};
    DeviceAddOutcome        outcome = DeviceAddOutcome::Rejected;
    std::optional<DeviceId> resolved_by_device_id;
};
// Drzeny seznam se zmenil (ulozit).
struct DeviceListChanged {
    std::vector<uint8_t> signed_device_list;
    uint32_t             version = 0;
};
struct DevicesStatusReceived {
    std::vector<DeviceStatus> devices;
};
// Relay vydal token datove nohy (volajici).
struct ConnectAccepted {
    DeviceId     target_device_id{};
    Id16         session_id{};
    SessionToken session_token{};
    std::string  leg_node;
    std::string  application;
};
// Jine zarizeni uctu se chce spojit (cil); zadost uz prosla kontrolami automatu.
struct IncomingSessionReceived {
    Id16         session_id{};
    DeviceId     from_device_id{};
    std::string  application;
    SessionToken session_token{};
    std::string  leg_node;
};
// Spojeni skoncilo; automat se dal nepouziva.
struct ConnectionClosed {
    CloseReason reason = CloseReason::None;
};
// Pozvanky kontaktu a odebrani hrany kontaktu.
struct InviteCreated {
    InviteHandle handle{};
    uint32_t     expires_in = 0;
};
struct InviteCancelCompleted {
    InviteHandle handle{};
};
struct InviteFetched {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
    std::string          peer_user_id;   // verze 4: ucet tvurce podle relay; pod verzi 4 prazdne
};
struct InviteAccepted {
    InviteHandle handle{};
    uint32_t     expires_in = 0;
};
struct InviteCompleted {
    InviteHandle handle{};
};
struct InviteRejected {
    InviteHandle handle{};
};
struct InviteStatusReceived {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Pending;
    uint32_t      expires_in = 0;
    std::optional<std::vector<uint8_t>> box{};   // verze 3: box vysledku od tvurce pozvanky (jen u Done)
};
struct InviteRequestReceived {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
    std::string          peer_user_id;   // verze 4: ucet prijemce podle relay; pod verzi 4 prazdne
};
struct InviteResultReceived {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Done;
    std::optional<std::vector<uint8_t>> box{};   // verze 3: box vysledku od tvurce pozvanky (jen u Done)
};
struct InviteCancelledReceived {
    InviteHandle handle{};
};
struct ContactRemoved {
    std::string peer_user_id;
};
struct GroupEdgesSynced {
    std::string group_id;
    bool        remove = false;
};

// ---- Verze 2: parovani se zavazkem -----------------------------------------------------------------

// Kratky overovaci kod (6 cislic) je spocitany na obou stranach; `approver` = toto je schvalujici
// zarizeni A (jinak nove zarizeni B). Kod je k zobrazeni, nikdy do logu.
struct PairingSasReady {
    Id16        pairing_id{};
    std::string pairing_sas;
    bool        approver = false;
};
// Schvalujici zarizeni: odhalene nonce nesedi se zavazkem, nebo relay poslal ke znamemu pairing_id
// zadost s jinymi klici ci zavazkem - zadost se zamitla sama (mozny podvrh relay; vrstva nad
// automatem vyda bezpecnostni upozorneni pairing_commit_mismatch).
struct PairingCommitMismatch {
    Id16     pairing_id{};
    DeviceId new_device_id{};
};
// Schvalujici zarizeni: zadost otevrelo jine zarizeni uctu (relay ji na nej svazal).
struct DeviceAddClaimedElsewhere {
    Id16     pairing_id{};
    DeviceId claimed_by_device_id{};
};

// Approving device (since 11300): the key agreement signature of the new device in device_add_signature
// does not verify for this device's own account, although the relay was expected to check it. The
// request was rejected on its own (logged as device_add_rejected with key_agreement_signature_invalid,
// plus device_add_signature_forged); the layer above the state
// machine shows a security alert. Emitted once per request.
struct PairingSignatureInvalid {
    Id16 pairing_id{};
};

// ---- Verze 2: push a offline schranka --------------------------------------------------------------

struct PushRegistered {
    PushPlatform platform = PushPlatform::Fcm;
};
struct PushUnregistered {};
// Relay ulozil box do schranky ciloveho zarizeni.
struct MailboxStored {
    MailboxItemId item_id{};
    DeviceId      target_device_id{};
    uint64_t      expires_at = 0;
};
// Polozky schranky tohoto zarizeni (od nejstarsi); `more` = relay ma dalsi (zavolat fetch znovu).
struct MailboxFetched {
    std::vector<MailboxItem> items;
    bool                     more = false;
};
struct MailboxAcked {
    std::vector<MailboxItemId> item_ids;
};
// Ve schrance cekaji polozky (tvrzeni relay) - zavolat fetchMailbox().
struct MailboxAvailableReceived {
    uint32_t pending_items = 0;
};

// ---- Verze 3: kontakty -----------------------------------------------------------------------------

// Relay hlasi, ze ucet kontaktu `user_id` byl obnoven (novy identitni klic). NEOVERENE tvrzeni relay:
// smi kontakt jen oznacit, nic neautorizuje a novy klic nenese. Muze prijit opakovane (zpracovat
// idempotentne).
struct ContactAccountResetReceived {
    std::string user_id;
};

using ClientEvent = std::variant<HelloCompleted, OperationFailed, RegistrationCreated, RegistrationEmailConfirmed,
                                 RegistrationExpired, RegistrationCancelled, RegistrationCompleted, DeviceAddCreated,
                                 DeviceAddCodeReady, DeviceAddCompleted, DeviceAddEnded, DeviceAddRequested,
                                 DeviceAddDecided, DeviceAddResolvedElsewhere, DeviceListChanged, DevicesStatusReceived,
                                 ConnectAccepted, IncomingSessionReceived, ConnectionClosed,
                                 InviteCreated, InviteCancelCompleted, InviteFetched, InviteAccepted, InviteCompleted,
                                 InviteRejected, InviteStatusReceived, InviteRequestReceived, InviteResultReceived,
                                 InviteCancelledReceived, ContactRemoved, GroupEdgesSynced,
                                 PairingSasReady, PairingCommitMismatch, DeviceAddClaimedElsewhere, PushRegistered,
                                 PushUnregistered, MailboxStored, MailboxFetched, MailboxAcked, MailboxAvailableReceived,
                                 ContactAccountResetReceived, PairingSignatureInvalid>;
// Jmeno udalosti ("hello_completed", "operation_failed", ...). Vlakno: libovolne, RT-SAFE.
const char* clientEventName(const ClientEvent& event) noexcept;

// ---- Automat ---------------------------------------------------------------------------------------

// Zaznam jednoho overeneho zarizeni ciziho kontaktu (meziuctova relace).
struct ContactPeer {
    secure::DeviceId                     device_id{};
    crypto::P256PublicKey                signing_public_key{};
    std::array<uint8_t, 32>              user_fp{};
    std::optional<crypto::P256PublicKey> key_agreement_public_key;
    // Podpis dohodoveho klice podpisovym klicem kontaktu pro jeho ucet (ap-ka/2,
    // secure::verifyKeyAgreementSignatureForAccount). Device::sealToDevice zapeceti kontaktu jen
    // s podpisem overenym pro `realm` a `user_id` (bez nich nebo bez podpisu NotFound).
    std::optional<crypto::P256Signature> key_agreement_signature;
    // Ucet kontaktu z pripnuteho zaznamu kontaktu (nikdy z pole zpravy).
    std::string                          realm;
    std::string                          user_id;
};

class ControlClient {
public:
    struct Config {
        crypto::X25519PublicKey      service_key{};           // verejny klic relay z `compat`
        crypto::DeviceKeys*          device_keys = nullptr;   // identita zarizeni; musi prezit automat
        secure::RandomSource*        random = nullptr;        // nullptr = system
        log::Logger*                 logger = nullptr;        // nullptr = nelogovat
        std::string                  realm;
        DeviceInfo                   device_info;
        std::optional<ClientAccount> account;                 // zarizeni uz je registrovane
        std::vector<uint16_t>        protocol_versions = {kControlProtocolVersion};   // verze ridicich zprav
        ControlTiming                timing;
        bool                         record_messages = false; // zaznam otevrenych zprav (testy)
        // Aplikace, jejichz prichozi relace prijme zarizeni s roli `client` (jine automat odmitne sam
        // s duvodem role_client, at relay pusti cokoli). Prazdne = zadne. Volbu dava aplikace.
        std::vector<std::string>     client_role_applications;
        // Aplikace povolene pro cizi kontakty (vychozi prazdne = cizi ucty se vzdy odmitnou).
        std::vector<std::string>     contact_applications;
        // Registr overenych zarizeni cizich kontaktu.
        std::vector<ContactPeer>     contact_peers;
        // Politika realmu: smi zarizeni tridy Phone drzet obaleny uzivatelsky klic a schvalovat pridani?
        // Vychozi false (jen Computer); realmy, ktere to vyzaduji, nastavi true.
        bool                         allow_phone_user_key = false;
        // Politika uctu bez zarizeni verze 1: zadost o pridani bez zavazku se odmitne i na spojeni
        // verze 1 (version_incompatible; relay pak nemuze podstrcit "zarizeni verze 1"). Na spojeni
        // verze 2 se zadost bez zavazku odmita vzdy. Vychozi false; nove aplikace nastavi true.
        bool                         require_pairing_commitment = false;
    };

    enum class State : uint8_t {
        Handshake,   // obal relay
        Hello,       // `hello` odeslano, ceka se na vysledek
        Ready,       // `hello` vyrizeno, jdou operace
        Closed,
    };

    // Zalozi automat a pripravi prvni zpravu obalu relay (takeOutput()).
    // Chyba: InvalidArgument (chybi identita, realm nebo device_info nesplnuji schema, drzeny
    // seznam uctu neprojde pravidly prijeti), Internal.
    static Result<std::unique_ptr<ControlClient>> create(const Config& config, uint64_t now_ms);
    ~ControlClient();

    // ---- Transport ----
    // Bajty prijate ze site. Chyba jen pri selhani obalu relay (automat je pak Closed); chybne
    // ridici zpravy automat vyridi sam (bye + ConnectionClosed).
    Status receive(ByteView bytes, uint64_t now_ms);
    // Bajty k odeslani do site (vyprazdni frontu).
    std::vector<uint8_t> takeOutput();
    // Casovace: mez handshaku, `ping`, 60 s ticha. Volat aspon jednou za sekundu nebo v case nextWakeMs().
    void tick(uint64_t now_ms);
    // Kdy nejpozdeji zavolat tick() (milisekundy od epochy); 0 = automat je zavreny.
    uint64_t nextWakeMs() const noexcept;
    // Transport skoncil: Peer (protejsek zavrel), Network (chyba site) nebo ProtocolViolation
    // (protejsek porusil protokol transportu, napr. textova zprava WebSocketu; v logu `protocol_error`).
    void transportClosed(CloseReason reason = CloseReason::Peer);
    // Posle `bye` (shutdown) a automat zavre.
    void close();
    // Totez s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji do logu).
    void transportClosed(CloseReason reason, uint64_t now_ms);
    void close(uint64_t now_ms);

    // Udalosti v poradi vzniku (vyprazdni frontu).
    std::vector<ClientEvent> takeEvents();
    // Zaznam otevrenych zprav (jen s Config::record_messages; vyprazdni frontu).
    std::vector<WireMessage> takeWireMessages();

    // ---- Stav ----
    State       state() const noexcept { return state_; }
    CloseReason closeReason() const noexcept { return close_reason_; }
    secure::HandshakeFailure handshakeFailure() const noexcept;
    bool        isRegistered() const noexcept { return registered_; }
    const DeviceId& deviceId() const noexcept;
    const std::string& userId() const noexcept { return user_id_; }
    // Verze ridicich zprav vyjednana v poslednim `hello` (0 = jeste nevyjednano).
    uint16_t    protocolVersion() const noexcept { return protocol_version_; }
    // Drzeny seznam zarizeni uctu, nebo nullptr (zarizeni zadny ucet nema).
    const identity::DeviceListKeeper* deviceList() const noexcept { return keeper_.get(); }
    // `device_info`, ktere nese pristi `hello` (po renameDevice tohoto zarizeni nove jmeno; kdyz relay
    // zmenu nepotvrdi, zase puvodni). Vlakno: jako ostatni volani automatu.
    const DeviceInfo& deviceInfo() const noexcept { return config_.device_info; }

    // ---- Registrace (R1; jen neregistrovane zarizeni ve stavu Ready) ----
    // Posle `register`. E-mail se prevede na mala pismena. Vysledek: RegistrationCreated. InvalidArgument
    // i kdyz hello s novym jmenem (setOwnDeviceName) skoncilo chybou - jmeno zadat znovu.
    Status startRegistration(std::string_view email, uint64_t now_ms);
    // Posle `register_confirm` s kodem z telefonu. Po prijeti automat sam vytvori uzivatelsky klic
    // a prvni seznam a posle `account_init`. Vysledek: RegistrationCompleted.
    Status confirmRegistration(std::string_view totp_code, uint64_t now_ms);
    // Posle `register_cancel`. Vysledek: RegistrationCancelled.
    Status cancelRegistration(uint64_t now_ms);

    // ---- Pridani zarizeni: nove zarizeni (R2) ----
    // Posle `device_add_request` (dohodovy klic se zavazkem, bez podpisu: ten vznikne az pro ucet, ktery
    // po SAS posle schvalujici zarizeni - device_add_account, kontrola user_sig, device_add_signed).
    // Vysledek: DeviceAddCreated. InvalidArgument i kdyz hello s novym jmenem (setOwnDeviceName) skoncilo
    // chybou - jmeno zadat znovu. Unsupported, kdyz spojeni nevyjednalo verzi 4.
    Status startDeviceAdd(std::string_view email, uint64_t now_ms);
    // Posle `device_add_confirm`. Vysledek: DeviceAddCodeReady (parovaci kod k porovnani).
    Status confirmDeviceAdd(std::string_view totp_code, uint64_t now_ms);
    // Uzivatel potvrdil parovaci kod na tomto zarizeni. Teprve pak automat prijme seznam a klic
    // z `device_add_result` (DeviceAddCompleted).
    Status confirmPairingCode(uint64_t now_ms);
    // Uzivatel parovaci kod nepotvrdil: vysledek pridani se zahodi (DeviceAddEnded / Discarded).
    Status discardDeviceAdd();
    // Totez s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji do logu).
    Status discardDeviceAdd(uint64_t now_ms);

    // ---- Pridani zarizeni: schvalujici pocitac (R2) ----
    // Uzivatel potvrdil parovaci kod zadosti: automat podepise novou verzi seznamu, obali
    // uzivatelsky klic pro nove zarizeni (pocitac) a posle `device_add_approve`. Na `stale_list`
    // podepise znovu nad seznamem z `device_list_update`. Vysledek: DeviceAddDecided.
    // Verze 2: u zadosti se zavazkem jen po PairingSasReady a zaroven po overenem QR
    // (verifyPairingQr == ok) nebo potvrzene shode kratkeho kodu (confirmPairingSas); po neshode QR
    // nikdy. Jinak InvalidArgument.
    // Verze 4: prvni volani posle novemu zarizeni ucet zapeceteny pro jeho dohodovy klic a podepsany
    // uzivatelskym klicem (`device_add_account`) a schvaleni dokonci samo, az prijde podpis dohodoveho
    // klice pro vlastni ucet (`device_add_signature`, overi se proti realm a user_id tohoto zarizeni).
    // Neplatny podpis = zadost se zamitne (DeviceAddDecided{approved = false}). Druhe volani pred
    // podpisem = InvalidArgument.
    Status approveDeviceAdd(const Id16& pairing_id, uint64_t now_ms);
    // Posle `device_add_reject`. Vysledek: DeviceAddDecided.
    Status rejectDeviceAdd(const Id16& pairing_id, uint64_t now_ms);

    // ---- Verze 2: parovani se zavazkem (schvalujici zarizeni) ----
    // Uzivatel zadost otevrel: automat vylosuje nonce_a a posle `device_add_challenge` (relay zadost
    // vaze na toto zarizeni). Vysledek: PairingSasReady po `device_add_revealed`, nebo
    // PairingCommitMismatch; OperationFailed s already_resolved = zadost resi jine zarizeni.
    // Kazda zadost jde otevrit jen jednou. nonce_a se pro jedno pairing_id losuje jen jednou: po chybe
    // relay (krome already_resolved) jde claimDeviceAdd zavolat znovu, ale posle totez nonce_a (pokus
    // o shodu kodu je jeden). Chyba: InvalidArgument (stav, nezname pairing_id, zadost bez zavazku,
    // uz otevrena), Unsupported (spojeni nevyjednalo verzi 2), Internal.
    Status claimDeviceAdd(const Id16& pairing_id, uint64_t now_ms);
    // Uzivatel na tomto zarizeni potvrdil, ze kratky kod z PairingSasReady (approver) se shoduje
    // s kodem na novem zarizeni (zalozni cesta bez QR). Teprve pak approveDeviceAdd projde.
    // Chyba: InvalidArgument (stav, nezname pairing_id, zadost bez zavazku, kod jeste neni,
    // neshoda QR, o zadosti uz je rozhodnuto).
    Status confirmPairingSas(const Id16& pairing_id, uint64_t now_ms);
    // Overi text QR naskenovany z noveho zarizeni proti zadosti (secure::verifyPairingQr).
    // Shoda (ok) zadost oznaci jako overenou (schvaleni pak nepotrebuje confirmPairingSas); neshoda
    // klicu (VerificationFailed) ji oznaci natrvalo - schvaleni pak automat odmitne.
    // Chyba: InvalidArgument (nezname pairing_id, zadost bez zavazku, QR jine zadosti), Format,
    // Unsupported (jina verze QR), VerificationFailed.
    Status verifyPairingQr(const Id16& pairing_id, std::string_view qr_text, uint64_t now_ms);

    // ---- Verze 2: push a offline schranka (registrovane zarizeni, vyjednana verze 2) ----
    // Chyby: InvalidArgument (stav automatu, parametr mimo schema), Unsupported (spojeni nevyjednalo
    // verzi 2). Odmitnuti relay (mailbox_full, not_allowed, ...) prichazi jako OperationFailed.
    // Token je tajemstvi - automat ho neloguje ani nevraci v udalostech. Vysledek: PushRegistered.
    Status registerPush(PushPlatform platform, std::string_view token, uint64_t now_ms);
    Status unregisterPush(uint64_t now_ms);                                         // -> PushUnregistered
    // Zapecetny box (1..32768 B, pro relay nepruhledny) pro cilove zarizeni; expires_in 1..604800 s.
    Status putMailbox(const DeviceId& target_device_id, ByteView box, uint32_t expires_in, uint64_t now_ms);   // -> MailboxStored
    Status fetchMailbox(uint32_t max_items, uint64_t now_ms);                       // -> MailboxFetched
    Status ackMailbox(const std::vector<MailboxItemId>& item_ids, uint64_t now_ms); // -> MailboxAcked

    // ---- Spojeni (R4) ----
    // Aktualizuje seznam overenych zarizeni cizich kontaktu pro meziuctove relace.
    void setContactPeers(std::vector<ContactPeer> peers);
    // Posle `connect` na zarizeni z drzeneho seznamu (nebo kontaktu pro povolenou aplikaci). Vysledek: ConnectAccepted.
    // Chyba: InvalidArgument (cil neni v seznamu, je to toto zarizeni, spatne jmeno aplikace).
    // Odpovedi relay `invalid` / `not_allowed` prichazeji jako OperationFailed (kryji testy knihovny).
    Status connect(const DeviceId& target_device_id, std::string_view application, uint64_t now_ms);

    // ---- Pozvanky kontaktu a sprava hran (registrovane zarizeni ve stavu Ready) ----
    // Velikost boxu musi byt 1..kInviteBoxMaxBytes (16 KiB).
    Status createInvite(const InviteHandle& handle, ByteView box, uint64_t now_ms);
    Status cancelInvite(const InviteHandle& handle, uint64_t now_ms);
    Status fetchInvite(const InviteHandle& handle, uint64_t now_ms);
    Status acceptInvite(const InviteHandle& handle, ByteView box, uint64_t now_ms);
    Status completeInvite(const InviteHandle& handle, uint64_t now_ms);
    // Verze 3: dokonceni s neprusvitnym boxem vysledku (1..kInviteResultBoxMaxBytes = 256 B), ktery
    // relay preda prijemci pozvanky v invite_result / invite_status. Bez vyjednane verze 3 =
    // Unsupported (version_incompatible); spatna velikost = InvalidArgument. Data verze 3 (box,
    // contact_account_reset), ktera relay posle spojeni nizsi verze, klient ignoruje.
    Status completeInvite(const InviteHandle& handle, ByteView result_box, uint64_t now_ms);
    Status rejectInvite(const InviteHandle& handle, uint64_t now_ms);
    Status queryInviteStatus(const InviteHandle& handle, uint64_t now_ms);
    Status removeContact(std::string_view peer_user_id, uint64_t now_ms);
    Status syncGroupEdges(std::string_view group_id, const std::vector<std::string>& member_user_ids, bool remove,
                          uint64_t now_ms);

    // ---- Relace mezi zarizenimi (datova noha; device_session.h) ----
    // Konfigurace relace z vysledku `connect` (volajici) nebo z oznameni `incoming_session` (cil):
    // token, id protejsku, identita, ucet a kopie drzeneho seznamu. Relace je pak na automatu
    // nezavisla (vlastni drzitel seznamu, smi bezet na jinem vlakne i prezit toto spojeni).
    // Chyba: InvalidArgument (zarizeni neni registrovane nebo nedrzi seznam).
    Result<DeviceSession::Config> sessionConfig(const ConnectAccepted& accepted) const;
    Result<DeviceSession::Config> sessionConfig(const IncomingSessionReceived& incoming) const;
    // Zalozi relaci jednim krokem (sessionConfig + DeviceSession::create). Chyby jako
    // DeviceSession::create.
    Result<std::unique_ptr<DeviceSession>> openSession(const ConnectAccepted& accepted, uint64_t now_ms) const;
    Result<std::unique_ptr<DeviceSession>> openSession(const IncomingSessionReceived& incoming, uint64_t now_ms) const;
    // Seznam, ktery relace prijala od protejsku (SessionDeviceListChanged): pouzije pravidla
    // prijeti; novejsi seznam se stane drzenym (DeviceListChanged) a relay ho dostane s pristim
    // `hello`. Chyba: InvalidArgument (zarizeni neni registrovane).
    Status acceptPeerDeviceList(ByteView signed_device_list, uint64_t now_ms);

    // Posle `hello` znovu (stav zarizeni se vyhodnoti znovu). Vysledek: HelloCompleted.
    Status sendHello(uint64_t now_ms);

    // Jmeno tohoto zarizeni pred registraci / pridanim do uctu (zarizeni bez uctu; s uctem plati
    // renameDevice). Nese ho pristi `register` / `device_add_request` a `hello`; relay vyzaduje, aby
    // jmeno v zadosti bylo shodne s `hello`, proto po zmene v otevrenem spojeni posle nove `hello`
    // (HelloCompleted). Chyba odpovedi -> OperationFailed{Hello}; jmeno zustava, ale startRegistration /
    // startDeviceAdd ho odmitnou (InvalidArgument), dokud ho relay nepotvrdi - zavolat znovu (i se stejnym
    // jmenem posle nove `hello`). Jinak stejne jmeno = nic. Zavreny automat jmeno jen zapise pro dalsi
    // spojeni. Chyba InvalidArgument: zarizeni ma ucet, registrace nebo pridani zarizeni uz bezi, `hello`
    // je na ceste, jmeno nesplnuje format (1-64 B UTF-8 bez ridicich znaku, jako validDeviceInfo).
    Status setOwnDeviceName(std::string_view name, uint64_t now_ms);

    // ---- Zmena seznamu zarizeni (jen pocitac, ktery drzi uzivatelsky klic) ----
    // Podepise novou verzi seznamu bez zarizeni `device_id` (odvolani) a posle ji relay v novem
    // `hello` (HelloCompleted). Zdrojem pravdy o seznamu uctu je relay: nova verze se stane drzenou
    // (DeviceListChanged) az po jeho potvrzeni - prvni device_list_update po vysledku `hello` nese
    // prave ji. Relay ji pak rozesle ostatnim zarizenim a spojeni odvolaneho ukonci `bye` `revoked`.
    // Kdyz relay drzi jiny seznam (mezitim zmena z jineho pocitace), verze se zahodi a prijde
    // OperationFailed{Hello, stale_list}; drzeny zustane seznam od relay (pravidla prijeti beze
    // zmeny). Bez verdiktu (chyba `hello`, konec spojeni, `timing.list_confirm_timeout_ms`)
    // OperationFailed{Hello, <chyba relay> | unavailable}: vysledek neni jisty, rozhoduje pristi
    // device_list_update. Neregistrovane zarizeni po `hello`: OperationFailed{Hello, not_allowed}.
    // Po OperationFailed jde zmenu zavolat znovu (nad seznamem, ktery zarizeni prave drzi).
    // Odvolani tedy plati az po potvrzeni relay; relay ho muze odmitnout.
    // POZOR: odvolany pocitac dal zna uzivatelsky klic (docs/ap/design.md, R3).
    // Chyba: InvalidArgument (stav automatu, `hello` je na ceste, predchozi zmena seznamu ceka na
    // verdikt relay, zarizeni nedrzi uzivatelsky klic, cil je toto zarizeni), NotFound (zarizeni
    // v seznamu neni), Device / Internal.
    Status revokeDevice(const DeviceId& device_id, uint64_t now_ms);
    // Totez pro nove jmeno zarizeni `device_id` v seznamu. Je-li to toto zarizeni, nese nove jmeno
    // i `device_info` dalsich `hello`; kdyz relay zmenu nepotvrdi, vrati se jmeno puvodni. Chyby jako
    // revokeDevice, navic InvalidArgument (jmeno nesplnuje format, je stejne, nebo ho nese jine zarizeni).
    Status renameDevice(const DeviceId& device_id, std::string_view name, uint64_t now_ms);

private:
    struct OutstandingRequest {
        MessageType          type = MessageType::Ping;
        std::vector<uint8_t> id;            // registration_id / pairing_id / target_device_id / group_id
        std::string          application;   // jen pro Connect
        bool                 remove = false; // jen pro GroupEdgesSync
        uint64_t             size = 0;      // jen pro MailboxPut (velikost boxu do logu)
        PushPlatform         platform = PushPlatform::Fcm;   // jen pro PushRegister
        uint32_t             request_id = 0;  // korelace v logu (schranka, push)
    };
    enum class RegistrationStep : uint8_t { None, Requested, WaitingEmail, WaitingCode, CodeSent, InitSent, CancelSent };
    enum class DeviceAddStep : uint8_t { None, Requested, WaitingCode, CodeSent, WaitingApproval };
    struct Approval {
        DeviceAddPending request;
        DeviceId         new_device_id{};
        bool             decision_sent = false;
        bool             approve = false;
        bool             resign_on_update = false;
        uint32_t         based_on_version = 0;
        std::vector<uint8_t> signed_list;   // odeslana nova verze
        // Verze 2: parovani se zavazkem.
        bool                 claimed = false;          // challenge odeslan
        bool                 claimed_elsewhere = false;
        bool                 sas_ready = false;        // reveal prijat a zavazek sedi
        bool                 qr_mismatch = false;      // natrvalo (zadna dalsi zprava ho nezrusi)
        bool                 qr_verified = false;      // verifyPairingQr == ok
        bool                 sas_confirmed = false;    // confirmPairingSas
        bool                 refused = false;          // automat zadost zamitl sam (podpis, zavazek, podvrh)
        bool                 nonce_a_drawn = false;    // nonce_a vylosovane (pro pairing_id jen jednou)
        secure::PairingNonce nonce_a{};
        // Verze 4: ucet pro nove zarizeni a jeho podpis dohodoveho klice (ap-ka/2).
        secure::PairingNonce nonce_b{};                // z device_add_revealed (zavazek sedi)
        bool                 account_sent = false;     // device_add_account odeslan
        bool                 approve_requested = false;   // approveDeviceAdd ceka na podpis
        bool                 signature_verified = false;  // device_add_signature plati pro vlastni ucet
    };
    // Kolik zadosti (rozpracovanych i ukoncenych) si automat pamatuje; dalsi device_add_pending ignoruje.
    static constexpr size_t kMaxKnownPairings = 256;
    friend struct ControlClientTestAccess;   // jen testy (tests/ap/control): stav parovani

    ControlClient() = default;

    void     emit(ClientEvent event);
    void     log(events::EventId id, std::initializer_list<events::Field> fields);
    Status   requireReady(bool registered) const;
    Result<uint32_t> sendRequest(RequestBody body, std::vector<uint8_t> id, uint64_t now_ms);
    Status   sendPlain(const Result<std::vector<uint8_t>>& plaintext);
    void     collectOutput();
    void     sendErrorReply(uint32_t request_id, ProtocolError code);
    void     rejectMessage(const char* reason);
    void     finish(CloseReason reason, std::optional<ByeReason> bye);
    Hello    makeHello() const;
    Status   doSendHello(uint64_t now_ms);
    Result<DeviceSession::Config> makeSessionConfig(SessionRole role, const Id16& session_id, const SessionToken& session_token,
                                                    const DeviceId& peer_device_id, const std::string& leg_node,
                                                    const std::string& application) const;

    void handleMessage(ByteView plaintext, uint64_t now_ms);
    void handleResponse(const Response& response, uint64_t now_ms);
    void handleResult(const OutstandingRequest& request, const ResultBody& result, uint64_t now_ms);
    void handleError(const OutstandingRequest& request, const ErrorInfo& error, uint64_t now_ms);
    void handleNotification(const Notification& notification, uint64_t now_ms);
    void handleHelloResult(const HelloResult& result, uint64_t now_ms);
    void handleDeviceAddResult(const DeviceAddResult& result, uint64_t now_ms);
    void handleDeviceAddPending(const DeviceAddPending& pending, uint64_t now_ms);
    void handleListUpdate(const std::vector<uint8_t>& signed_device_list, uint64_t now_ms);
    void handleListUpdate(const std::vector<uint8_t>& signed_device_list, identity::ListSource source, uint64_t now_ms);

    Status sendAccountInit(uint64_t now_ms);
    void   completeRegistration();
    // Odpoved na device_add_confirm patri probihajicimu parovani (stejne pairing_id, krok CodeSent)?
    // Jinak zaloguje device_add_reply_ignored a vrati false.
    bool   confirmReplyCurrent(const OutstandingRequest& request);
    // Odpoved na device_add_request patri posledni odeslane zadosti (krok Requested)? Jinak zaloguje
    // device_add_reply_ignored (stale_request) a vrati false.
    bool   addRequestReplyCurrent(const OutstandingRequest& request, const Id16& pairing_id);
    // Konec spojeni: rozpracovane pridani tohoto zarizeni skonci (DeviceAddEnded, discard link_closed).
    // Jen od verze 2 (kControlProtocolVersionPairingMailbox); ve verzi 1 zadost pokracuje z `hello.pending`.
    void   endDeviceAddOnClose();
    void   pairingCodeKnown(const crypto::P256PublicKey& user_public_key);
    void   tryCompleteDeviceAdd(uint64_t now_ms);
    Status revealIfChallenged(uint64_t now_ms);
    void   handleChallenged(const DeviceAddChallenged& challenged, uint64_t now_ms);
    void   handleRevealed(const DeviceAddRevealed& revealed, uint64_t now_ms);
    void   handleAccountDelivered(const DeviceAddAccountDelivered& delivered, uint64_t now_ms);
    void   handleSignature(const DeviceAddSignature& signature, uint64_t now_ms);
    Status sendAccount(Approval& approval, uint64_t now_ms);
    Status requireVersion2(bool registered) const;
    bool   version3() const noexcept { return protocol_version_ >= kControlProtocolVersionInviteNotices; }
    bool   version4() const noexcept { return protocol_version_ >= kControlProtocolVersionAccountBinding; }
    Status fillRandom(std::span<uint8_t> output);
    void   discardResult(const char* reason);
    void   endDeviceAdd(DeviceAddEnd end, const char* reason);
    void   clearPairingSecrets();
    void   finishApproval(const Id16& pairing_id);
    void   refusePending(const DeviceAddPending& pending, const DeviceId& new_device_id, const char* reason, uint64_t now_ms);
    Status signAndSendApproval(Approval& approval, uint64_t now_ms);
    Result<crypto::SecretBytes> userPrivateKey();
    Status publishList(const Result<identity::SignedListResult>& list, uint64_t now_ms);
    bool   adoptList(const std::vector<uint8_t>& signed_device_list, identity::ListSource source);
    void   resolvePendingList(const std::vector<uint8_t>& relay_signed_list);
    bool   dropPendingList();
    void   failPendingList(ProtocolError code);

    const ContactPeer* findContactPeer(const DeviceId& device_id) const noexcept;
    bool               isContactApplication(std::string_view application) const noexcept;

    State                                   state_ = State::Handshake;
    CloseReason                             close_reason_ = CloseReason::None;
    Config                                  config_;
    std::unique_ptr<secure::RelayChannelClient> channel_;
    std::unique_ptr<identity::DeviceListKeeper> keeper_;
    std::vector<uint8_t>                    output_;
    std::vector<ClientEvent>                events_;
    std::vector<WireMessage>                wire_;
    std::map<uint32_t, OutstandingRequest>  requests_;
    uint32_t                                next_request_id_ = 1;
    uint64_t                                last_received_ms_ = 0;
    uint64_t                                last_ping_ms_ = 0;
    uint64_t                                created_ms_ = 0;
    bool                                    hello_outstanding_ = false;
    uint16_t                                protocol_version_ = 0;

    // Nova verze seznamu z revokeDevice / renameDevice, kterou relay jeste nepotvrdil. Drzenym
    // seznamem (keeper_) se stane az po verdiktu relay: prvni device_list_update po vysledku
    // `hello`, ktere ji neslo. Do te doby ji nese jen makeHello.
    struct PendingList {
        std::vector<uint8_t>       signed_list;
        uint32_t                   version = 0;
        uint64_t                   deadline_ms = 0;
        bool                       answered = false;   // vysledek `hello` prisel; verdikt nese pristi device_list_update
        std::optional<std::string> previous_name;      // renameDevice tohoto zarizeni: jmeno pred zmenou
    };
    std::optional<PendingList> pending_list_;
    // setOwnDeviceName poslalo `hello` s novym jmenem a relay ho jeste nepotvrdila (HelloCompleted).
    bool own_name_unconfirmed_ = false;

    bool                  had_account_ = false;        // zarizeni prislo s uctem z disku
    bool                  registered_ = false;
    std::string           user_id_;
    crypto::P256PublicKey user_public_key_{};
    std::vector<uint8_t>  wrapped_user_key_;           // obaleny uzivatelsky klic tohoto zarizeni

    // Registrace.
    RegistrationStep    registration_step_ = RegistrationStep::None;
    Id16                registration_id_{};
    std::string         registration_email_;
    std::string         registration_user_id_;
    crypto::SecretBytes new_user_private_key_;
    crypto::P256PublicKey new_user_public_key_{};
    std::vector<uint8_t> new_signed_list_;

    // Pridani zarizeni (nove zarizeni).
    DeviceAddStep         device_add_step_ = DeviceAddStep::None;
    // request_id posledni odeslane device_add_request: odpoved (i chyba) na starsi zadost, zahozenou
    // discardDeviceAdd() a nahrazenou novou, se ignoruje (kod by jinak sel ke stare zadosti).
    uint32_t              device_add_request_id_ = 0;
    Id16                  pairing_id_{};
    crypto::P256PublicKey pairing_user_public_key_{};
    bool                  pairing_code_confirmed_ = false;
    std::optional<DeviceAddResult> pairing_result_;
    // Verze 2 (nove zarizeni): zavazek, vlastni nonce_b a prijate nonce_a.
    std::optional<secure::PairingCommit> pairing_commit_;
    secure::PairingNonce  pairing_nonce_b_{};
    std::optional<secure::PairingNonce> pairing_nonce_a_;
    bool                  pairing_revealed_ = false;
    bool                  pairing_sas_known_ = false;
    // Verze 4 (nove zarizeni): ucet, pro ktery toto zarizeni podepsalo dohodovy klic (jen jednou).
    std::string           pairing_account_user_id_;
    bool                  pairing_signed_ = false;

    // Pridani zarizeni (schvalujici pocitac): zadosti podle pairing_id.
    std::map<Id16, Approval> approvals_;
    // Ukoncene zadosti (rozhodnute, vyresene jinde): dalsi device_add_pending k nim se ignoruje.
    std::set<Id16>           finished_pairings_;
};

}  // namespace ithaca::ap::control
