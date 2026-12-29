// @component ap_testkit
// @purpose   Implementace sessionPair: docasny ucet se dvema zarizenimi (nahodne softwarove nebo klice volajiciho), trubka v pameti misto datove nohy (token nohy se zahodi jako u relay) a dve relace Session::adopt.
// @depends   crypto, ap_secure, ap_identity, ap_control, ap_transport, ap_connection
// @thread    any
#include <ithaca/testkit/session_pair.h>

#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/device_session.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/ap/transport/link.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/memory_link.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/software_device_keys.h>

#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::testkit {

namespace {

constexpr const char* kLegNode = "memory";   // uzel nohy jen pro stav relace (relay tu neni)
constexpr const char* kRealm = "test";
constexpr uint64_t    kIssuedAt = 1797120000;   // pevny cas seznamu; pravidla prijeti hodiny nectou

// Konec trubky, ktery zahodi prvni odchozi zpravu: na skutecne noze ji (32 B token) cte jen relay.
class DropFirstLink final : public ap::transport::Link {
public:
    explicit DropFirstLink(std::unique_ptr<ap::transport::Link> inner) : inner_(std::move(inner)) {}

    Status send(ap::transport::ByteView message) override {
        if (!token_dropped_) {
            token_dropped_ = true;
            return okStatus();
        }
        return inner_->send(message);
    }
    ap::transport::LinkEvent poll(int timeout_ms) override { return inner_->poll(timeout_ms); }
    void        close(uint16_t code) override { inner_->close(code); }
    void        wake() noexcept override { inner_->wake(); }
    void        setReceiving(bool receiving) override { inner_->setReceiving(receiving); }
    size_t      pendingBytes() const noexcept override { return inner_->pendingBytes(); }
    std::string description() const override { return "memory pipe"; }

private:
    std::unique_ptr<ap::transport::Link> inner_;
    bool                                 token_dropped_ = false;   // jen vlakno spojeni
};

// Otevreni linky: prvni pokus vyda pripraveny konec trubky, dalsi selzou (relace se neopakuje).
ap::transport::LinkOpener onceOpener(std::unique_ptr<ap::transport::Link> link) {
    auto slot = std::make_shared<std::unique_ptr<ap::transport::Link>>(std::move(link));
    auto mutex = std::make_shared<std::mutex>();
    return [slot, mutex](net::Waker*) {
        const std::lock_guard<std::mutex> lock(*mutex);
        ap::transport::LinkOpenResult result;
        if (*slot != nullptr) {
            result.link = std::move(*slot);
        } else {
            result.failure = ap::transport::ConnectFailure::Tcp;
            result.error = makeError(ErrorCode::Io, "the memory pipe was already used");
        }
        return result;
    };
}

// Zaznam zarizeni docasneho uctu: dohodovy klic podepsany pro ucet (ap-ka/2).
Result<ap::identity::NewDevice> describe(crypto::DeviceKeys& keys, std::string name, const ap::identity::Account& account) {
    Result<crypto::P256Signature> signature =
        ap::secure::signKeyAgreementKeyForAccount(keys, account.realm, account.user_id);
    if (!signature.ok()) return signature.error();
    ap::identity::NewDevice device;
    device.name = std::move(name);
    device.signing_key = keys.signingPublicKey();
    device.key_agreement_key = keys.keyAgreementPublicKey();
    device.key_agreement_signature = signature.value();
    return device;
}

// Klice strany musi zit stejne dlouho jako jeji spojeni (DeviceSession drzi klice jen ukazatelem):
// relace dostane sdileneho vlastnika jako keep_alive.
struct Side {
    std::shared_ptr<crypto::DeviceKeys> keys;
    ap::control::DeviceId               device_id{};
};

// given = klice od volajiciho (SessionPairOptions), jinak nove softwarove klice.
Result<Side> makeSide(std::shared_ptr<crypto::DeviceKeys> given) {
    Side side;
    if (given) {
        side.keys = std::move(given);
    } else {
        Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> generated = crypto::SoftwareDeviceKeys::generate();
        if (!generated.ok()) return generated.error();
        side.keys = std::shared_ptr<crypto::DeviceKeys>(generated.take());
    }
    Result<ap::control::DeviceId> device_id = ap::secure::deviceIdOf(side.keys->signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    side.device_id = device_id.value();
    return side;
}

}  // namespace

Result<SessionPair> sessionPair(const SessionPairOptions& options) {
    if (options.application.empty()) return makeError(ErrorCode::InvalidArgument, "application is empty");
    if (options.open_timeout_ms < 0) return makeError(ErrorCode::InvalidArgument, "open_timeout_ms is negative");

    Result<Side> caller_side = makeSide(options.caller_keys);
    if (!caller_side.ok()) return caller_side.error();
    Result<Side> target_side = makeSide(options.target_keys);
    if (!target_side.ok()) return target_side.error();
    if (caller_side.value().device_id == target_side.value().device_id) {
        return makeError(ErrorCode::InvalidArgument, "caller_keys and target_keys are the same device");
    }

    // Docasny ucet: uzivatelsky klic a seznam s obema zarizenimi.
    Result<crypto::P256KeyPair> user_key = crypto::p256GenerateKeyPair();
    if (!user_key.ok()) return user_key.error();
    ap::identity::Account account;
    account.user_public_key = user_key.value().public_key;
    account.user_id = "u_" + std::string(32, '0');
    account.realm = kRealm;
    Result<ap::identity::NewDevice> caller_device = describe(*caller_side.value().keys, "caller", account);
    if (!caller_device.ok()) return caller_device.error();
    Result<ap::identity::NewDevice> target_device = describe(*target_side.value().keys, "target", account);
    if (!target_device.ok()) return target_device.error();
    Result<ap::identity::SignedListResult> first = ap::identity::createFirstDeviceList(
        account.user_id, account.realm, caller_device.value(), kIssuedAt, user_key.value().private_key.view());
    if (!first.ok()) return first.error();
    Result<ap::identity::SignedListResult> list = ap::identity::addDeviceToList(
        first.value().list_bytes, target_device.value(), kIssuedAt + 1, user_key.value().private_key.view());
    if (!list.ok()) return list.error();

    ap::control::Id16        session_id{};
    ap::control::SessionToken token{};
    if (Status status = crypto::randomBytes(session_id); !status.ok()) return status;
    if (Status status = crypto::randomBytes(token); !status.ok()) return status;

    auto pipe = ap::transport::createMemoryLinkPair();
    const auto open = [&](const Side& own, const Side& peer, ap::control::SessionRole role,
                          std::unique_ptr<ap::transport::Link> end) -> Result<std::unique_ptr<ap::device::Session>> {
        ap::connection::SessionConnection::Config config;
        config.session.role = role;
        config.session.session_id = session_id;
        config.session.session_token = token;
        config.session.peer_device_id = peer.device_id;
        config.session.application = options.application;
        config.session.leg_node = kLegNode;
        config.session.device_keys = own.keys.get();
        config.session.account = account;
        config.session.signed_device_list = list.value().signed_device_list;
        config.opener = onceOpener(std::make_unique<DropFirstLink>(std::move(end)));
        config.send_limit = options.send_limit;
        config.receive_limit = options.receive_limit;
        Result<std::unique_ptr<ap::connection::SessionConnection>> connection =
            ap::connection::SessionConnection::open(std::move(config));
        if (!connection.ok()) return connection.error();
        ap::device::SessionInfo info;
        info.session_id = session_id;
        info.peer_device_id = peer.device_id;
        info.peer_name = role == ap::control::SessionRole::Caller ? "target" : "caller";
        info.application = options.application;
        info.incoming = role == ap::control::SessionRole::Target;
        info.opened_at_ms = ap::transport::systemNowMs();
        return ap::device::Session::adopt(connection.take(), std::move(info), own.keys);
    };

    Result<std::unique_ptr<ap::device::Session>> caller =
        open(caller_side.value(), target_side.value(), ap::control::SessionRole::Caller, std::move(pipe.first));
    if (!caller.ok()) return caller.error();
    Result<std::unique_ptr<ap::device::Session>> target =
        open(target_side.value(), caller_side.value(), ap::control::SessionRole::Target, std::move(pipe.second));
    if (!target.ok()) return target.error();

    SessionPair pair;
    pair.caller = caller.take();
    pair.target = target.take();
    if (options.open_timeout_ms > 0) {
        if (Status status = pair.caller->waitOpen(options.open_timeout_ms); !status.ok()) return status;
        if (Status status = pair.target->waitOpen(options.open_timeout_ms); !status.ok()) return status;
    }
    return pair;
}

}  // namespace ithaca::testkit
