"""Male relay pro testy fasady: ucty, registrace, pridani zarizeni a relace nad skutecnou siti.

@component ap-python-tests
@purpose Obsluha ridicich spojeni za testovacim serverem TLS + WebSocket: automat relay z ap.server a uloziste v pameti (ucty, registrace, parovani, pritomnost, odvolani) pro testy ap.Device.
@depends ap-python, ap_transport-tests

Relay testu ma dve casti: tests/ap/transport/tls_test_server.py (TLS, WebSocket, compat, datova
noha - bajty jen preposila) a tridu DeviceRelay, ktera obslouzi kazde ridici spojeni automatem
knihovny. Chova se jako relay ze specifikace v rozsahu, ktery testy potrebuji:

  * e-mail "potvrdi" hned po zadosti o registraci (uzivatel jako by kliknul na odkaz),
  * kody z telefonu jsou pevne: REGISTRATION_TOTP a DEVICE_ADD_TOTP,
  * pridani zarizeni jen ve verzi 4 (jako C++ TestRelay handleVersion2 / handleVersion4): zadost se
    zavazkem bez podpisu, challenge a reveal, ucet zapeceteny pro nove zarizeni (device_add_account)
    a jeho podpis ap-ka/2 (device_add_signed); zadost resi jen zarizeni, ktere ji otevrelo,
  * novejsi seznam bez nektereho zarizeni = odvolani: jeho spojeni dostane `bye` s duvodem revoked,
  * kazda relace ma vlastni uzel nohy, takze se relace mezi sebou nepletou.

Vse bezi ve vlakne testovaciho serveru (asyncio); test smi cist jen `online`, `failures` a pocitadla.
"""
from __future__ import annotations

import os
import sys
import time
import traceback

import ithaca.ap.core as core
import ithaca.ap.server as server
from flow_relay import FIXTURE_DIR, load_fixture

sys.path.insert(0, str(FIXTURE_DIR.parent.parent / "ap" / "transport"))
import tls_test_server  # noqa: E402

WORLD = load_fixture("control-flows.json")["world"]
TEST_ROOT_FILE = FIXTURE_DIR / "tls" / "test-root.pem"
REGISTRATION_TOTP = WORLD["registration_totp"]
DEVICE_ADD_TOTP = WORLD["device_add_totp"]


def now_ms() -> int:
    return int(time.time() * 1000)


class _Connection:
    """Jedno ridici spojeni: automat, WebSocket a co o zarizeni vime."""

    def __init__(self, automaton, websocket):
        self.automaton = automaton
        self.websocket = websocket
        self.device_id = b""
        self.online = False

    def flush(self) -> None:
        output = self.automaton.take_output()
        if output:
            self.websocket.send_binary(output)

    def state(self):
        return self.automaton.state()

    def notify(self, notification: dict) -> None:
        if self.online and self.automaton.offer_notification(notification, now_ms()):
            self.flush()


class DeviceRelay:
    def __init__(self):
        self.relay = server.create_relay_core(bytes.fromhex(WORLD["service_private_key"]), WORLD["node"])
        self.connections = []
        self.accounts = {}        # user_id -> {user_id, email, user_public_key, signed_list, hash, devices}
        self.registrations = {}   # device_id -> {...}
        self.pairings = {}        # pairing_id -> {...}
        self.bound = {}           # pairing_id -> device_id schvalujiciho zarizeni, ktere zadost otevrelo
        self.commands = []        # jmena prikazu jadra v poradi (cte test)
        self.account_override = None    # test: relay podstrci novemu zarizeni jiny zapeceteny ucet
        self.signature_override = None  # test: relay podstrci schvalujicimu jiny podpis ap-ka/2
        self.open_session_refusal = None  # test: (stav, retry_after) - relay odmitne open_session (limit, vypadek)
        self.hello_reports_rejected = False  # test: `hello.pending` hlasi i zamitnute pridani (state rejected)
        self.seen = {}            # device_id -> device_info (posledni hello)
        self.online = set()       # device_id zarizeni s dokoncenym hello (cte i test)
        self.failures = []
        self.sessions = 0
        self.revoked = 0
        self.group_edges = {}     # (user_id, group_id) -> list[str]
        self.invites = {}         # handle -> {creator, box, accepter, outcome, result_box}
        self.pending_resets = {}  # user_id kontaktu -> [user_id obnoveneho uctu] (test je zaklada pred hello)
        self.delivered_resets = []  # (device_id, user_id obnoveneho uctu) odeslana oznameni
        self.realm_policy = {"allow_phone_user_key": False, "max_devices": 64,
                             "cross_account_applications": ["chat"]}

    # --- obsluha spojeni (vlakno serveru) ---

    async def __call__(self, websocket) -> None:
        # Verze 1-4: zarizeni bez nabidky vyssi verze dal jedou ve verzi 1 (vychozi ap.Device); pridat
        # zarizeni jde jen ve verzi 4.
        connection = _Connection(self.relay.create_connection("127.0.0.1", now_ms(), protocol_versions=[1, 2, 3, 4]),
                                 websocket)
        self.connections.append(connection)
        automaton = connection.automaton
        try:
            while True:
                kind, payload = await websocket.receive()
                if connection.state().closed:
                    await websocket.close(1000)
                    return
                if kind != "binary":
                    automaton.transport_closed("peer" if kind == "close" else "network", now_ms())
                    if kind == "close":
                        await websocket.close(1000)
                    return
                automaton.receive(payload, now_ms())
                commands = automaton.take_commands()
                while commands:
                    for command in commands:
                        state = connection.state()
                        connection.device_id = state.device_id if state.authenticated else b""
                        self._handle(connection, command)
                    commands = automaton.take_commands()
                for other in self.connections:
                    other.flush()
                if connection.state().closed:
                    await websocket.close(1000)
                    return
        except Exception as error:   # chyba obsluhy patri do vysledku testu, ne do vlakna serveru
            self.failures.append(traceback.format_exc())
            websocket.abort()
        finally:
            self._offline(connection)
            self.connections.remove(connection)

    def _offline(self, connection: _Connection) -> None:
        if not connection.online:
            return
        connection.online = False
        if not any(other.online and other.device_id == connection.device_id for other in self.connections):
            self.online.discard(connection.device_id)
            account = self._account_of_device(connection.device_id)
            if account is not None:
                self._tell_status(account)

    # --- uloziste ---

    @staticmethod
    def _set_list(account: dict, signed_list: bytes) -> None:
        described = core.describe_device_list(signed_list)
        account["signed_list"] = signed_list
        account["hash"] = described.list_hash
        account["devices"] = [device.device_id for device in described.devices]

    def _account_of_device(self, device_id: bytes):
        for account in self.accounts.values():
            if device_id in account["devices"]:
                return account
        return None

    def _pairing_of_device(self, device_id: bytes):
        for pairing in self.pairings.values():
            if pairing["device_id"] == device_id:
                return pairing
        return None

    def _notify_user(self, user_id: str, notification: dict) -> None:
        """Oznameni vsem online zarizenim uctu (spojeni bez vyjednane verze ho samo odmitne)."""
        for other in self.connections:
            account = self._account_of_device(other.device_id) if other.device_id else None
            if account is not None and account["user_id"] == user_id:
                other.notify(notification)

    def _deliver_resets(self, connection: _Connection, user_id: str) -> None:
        """Ceka-li na ucet user_id oznameni contact_account_reset, posle je tomuto spojeni (jako relay pri
        hello: online zarizeni hned, offline pri pristim spojeni). Spojeni bez verze 3 ho odmitne a
        oznameni zustane cekat."""
        waiting = self.pending_resets.get(user_id, [])
        for reset_user_id in list(waiting):
            if connection.automaton.offer_notification({"type": "contact_account_reset", "user_id": reset_user_id},
                                                       now_ms()):
                waiting.remove(reset_user_id)
                self.delivered_resets.append((connection.device_id, reset_user_id))

    def _members(self, user_id: str, excluding=None):
        """Online spojeni zarizeni uctu."""
        return [other for other in self.connections
                if other is not excluding and other.online and other.state().user_id == user_id]

    def _online_device(self, device_id: bytes):
        return next((other for other in self.connections if other.online and other.device_id == device_id), None)

    def _computers(self, user_id: str, excluding=None):
        return [other for other in self._members(user_id, excluding)
                if self.seen[other.device_id]["device_class"] == "computer"]

    def _tell_status(self, account: dict) -> None:
        """devices_status vsem online zarizenim uctu (pritomnost a device_info - neoverene udaje relay)."""
        devices = [{"device_id": device_id, "online": device_id in self.online, "device_info": self.seen[device_id],
                    "recent_addresses": [{"address": "127.0.0.1", "seen_at": now_ms() // 1000}]}
                   for device_id in account["devices"] if device_id in self.seen]
        for member in self._members(account["user_id"]):
            member.notify({"type": "devices_status", "devices": devices})

    def _list_changed(self, account: dict, sender: _Connection) -> None:
        """Novy seznam: ostatnim ho oznamit; zarizeni, ktera v nem uz nejsou, odpojit s duvodem revoked."""
        for other in self._members(account["user_id"], sender):
            if other.device_id in account["devices"]:
                other.notify({"type": "device_list_update", "device_list": account["signed_list"]})
            else:
                self.revoked += 1
                other.online = False
                self.online.discard(other.device_id)
                other.automaton.close("revoked", now_ms())
                other.flush()

    # --- prikazy jadra ---

    def _handle(self, connection: _Connection, command) -> None:
        name = command.command
        device_id = connection.device_id
        now = now_ms() // 1000
        automaton = connection.automaton
        self.commands.append(name)

        def done(status="ok", **fields):
            automaton.complete(command.id, server.result(status, **fields), now_ms())

        if name == "lookup_device":
            if command.realm != WORLD["realm"]:
                return done("realm_unknown")
            fields = {"realm_policy": dict(self.realm_policy)}
            account = self._account_of_device(device_id)
            if account is not None:
                fields["account"] = {"user_id": account["user_id"], "user_public_key": account["user_public_key"],
                                     "signed_device_list": account["signed_list"],
                                     "device_list_hash": account["hash"].hex()}
            registration = self.registrations.get(device_id)
            pairing = self._pairing_of_device(device_id)
            if registration is not None:
                fields["pending"] = {"kind": "registration", "id": registration["id"], "state": registration["state"],
                                     "expires_at": registration["expires_at"],
                                     "user_id": registration["user_id"] if registration["state"] == "waiting_account_init" else None}
            elif pairing is not None and (pairing["state"] != "rejected" or self.hello_reports_rejected):
                pending = {"kind": "device_add", "id": pairing["id"], "state": pairing["state"],
                           "expires_at": pairing["expires_at"]}
                if pairing["state"] in ("waiting_approval", "approved"):
                    pending["user_public_key"] = self.accounts[pairing["user_id"]]["user_public_key"]
                if pairing["state"] == "approved":
                    pending["device_list"] = pairing["signed_list"]
                    pending["wrapped_user_key"] = pairing["wrapped_user_key"] or None
                fields["pending"] = pending
            return done(**fields)
        if name == "store_device_list":
            account = self.accounts[command.user_id]
            if account["hash"] != command.held_list_hash:
                return done("stale_list")
            self._set_list(account, command.signed_device_list)
            return done()
        if name == "session_ready":
            for other in self.connections:
                if other is not connection and other.online and other.device_id == device_id:
                    other.online = False
                    other.automaton.close("replaced", now_ms())
            connection.online = True
            self.online.add(device_id)
            self.seen[device_id] = dict(command.device_info)
            if command.finished_device_add is not None:
                self.pairings.pop(command.finished_device_add, None)
            done()
            if command.user_id:
                account = self.accounts[command.user_id]
                if command.list_changed:
                    self._list_changed(account, connection)
                self._tell_status(account)
                self._deliver_resets(connection, command.user_id)
            return None
        if name == "start_registration":
            registration = {"id": os.urandom(16), "email": command.email, "state": "waiting_code", "user_id": "",
                            "expires_at": now + 300}
            self.registrations[device_id] = registration
            pairing = self._pairing_of_device(device_id)
            if pairing is not None:
                del self.pairings[pairing["id"]]
            done(id=registration["id"], registration_code=WORLD["registration_code"], expires_at=now + 1800)
            # Uzivatel "kliknul na odkaz v e-mailu" hned.
            automaton.notify({"type": "register_email_confirmed", "registration_id": registration["id"],
                              "expires_at": registration["expires_at"]}, now_ms())
            return None
        if name == "verify_registration_code":
            registration = self.registrations.get(device_id)
            if registration is None or registration["id"] != command.registration_id:
                return done("expired")
            if command.totp_code != REGISTRATION_TOTP:
                return done("bad_code", email=registration["email"])
            registration["state"] = "waiting_account_init"
            registration["user_id"] = "u_" + os.urandom(16).hex()
            return done(user_id=registration["user_id"], email=registration["email"])
        if name == "create_account":
            registration = self.registrations.pop(device_id, None)
            if registration is None:
                return done("expired")
            account = {"user_id": command.user_id, "email": registration["email"],
                       "user_public_key": command.user_public_key}
            self._set_list(account, command.signed_device_list)
            # Novy ucet teze adresy nahradi stary (reset uctu).
            reset = [user_id for user_id, old in self.accounts.items() if old["email"] == account["email"]]
            for user_id in reset:
                del self.accounts[user_id]
            self.accounts[account["user_id"]] = account
            return done(email=account["email"], account_reset=bool(reset))
        if name == "cancel_registration":
            self.registrations.pop(device_id, None)
            return done()
        if name == "start_device_add":
            old = self._pairing_of_device(device_id)
            if old is not None:
                del self.pairings[old["id"]]
            # Verze 4: zadost nese zavazek, podpis dohodoveho klice az pro ucet (device_add_signed).
            pairing = {"id": os.urandom(16), "device_id": device_id, "signing_key": command.signing_key,
                       "key_agreement_key": command.key_agreement_key, "commit": command.get("commit"),
                       "key_agreement_signature": command.get("key_agreement_signature"),
                       "device_name": command.device_name,
                       "device_class": command.device_class, "email": command.email, "user_id": "",
                       "state": "waiting_code", "requested_at": now, "expires_at": now + 300,
                       "signed_list": b"", "wrapped_user_key": b""}
            self.registrations.pop(device_id, None)
            self.pairings[pairing["id"]] = pairing
            return done(id=pairing["id"], expires_at=pairing["expires_at"])
        if name == "verify_device_add_code":
            pairing = self.pairings.get(command.pairing_id)
            if pairing is None:
                return done("expired")
            account = next((account for account in self.accounts.values() if account["email"] == pairing["email"]), None)
            if account is None or command.totp_code != DEVICE_ADD_TOTP:
                return done("bad_code", email=pairing["email"])
            approvers = self._computers(account["user_id"])
            if not approvers:
                return done("peer_offline", email=pairing["email"], user_id=account["user_id"])
            pairing["user_id"] = account["user_id"]
            pairing["state"] = "waiting_approval"
            done(email=pairing["email"], user_id=account["user_id"], user_public_key=account["user_public_key"])
            for approver in approvers:
                approver.notify({
                    "type": "device_add_pending", "pairing_id": pairing["id"], "device_name": pairing["device_name"],
                    "device_class": pairing["device_class"], "signing_key": pairing["signing_key"],
                    "key_agreement_key": pairing["key_agreement_key"],
                    "key_agreement_signature": pairing["key_agreement_signature"], "commit": pairing["commit"],
                    "requested_at": pairing["requested_at"], "expires_at": pairing["expires_at"],
                    "client_address": "127.0.0.1"})
            return None
        if name == "approve_device_add":
            pairing = self.pairings.get(command.pairing_id)
            account = self.accounts[command.user_id]
            if pairing is None:
                return done("expired", email=account["email"])
            if pairing["state"] != "waiting_approval":
                return done("already_resolved", email=account["email"])
            if account["hash"] != command.held_list_hash:
                return done("stale_list", email=account["email"])
            self._set_list(account, command.signed_device_list)
            pairing.update(state="approved", signed_list=command.signed_device_list,
                           wrapped_user_key=command.wrapped_user_key)
            done(email=account["email"])
            for other in self.connections:
                if other is connection or not other.online:
                    continue
                if other.device_id == pairing["device_id"]:
                    other.notify({"type": "device_add_result", "pairing_id": pairing["id"], "outcome": "approved",
                                  "device_list": pairing["signed_list"],
                                  "wrapped_user_key": pairing["wrapped_user_key"] or None})
                elif other.state().user_id == account["user_id"]:
                    if self.seen[other.device_id]["device_class"] == "computer":
                        other.notify({"type": "device_add_resolved", "pairing_id": pairing["id"], "outcome": "approved",
                                      "resolved_by_device_id": device_id})
                    other.notify({"type": "device_list_update", "device_list": pairing["signed_list"]})
            return None
        if name == "reject_device_add":
            pairing = self.pairings.get(command.pairing_id)
            email = self.accounts[command.user_id]["email"]
            if pairing is None:
                return done("expired", email=email)
            if pairing["state"] != "waiting_approval":
                return done("already_resolved", email=email)
            pairing["state"] = "rejected"
            done(email=email)
            for other in self.connections:
                if other is connection or not other.online:
                    continue
                if other.device_id == pairing["device_id"]:
                    other.notify({"type": "device_add_result", "pairing_id": pairing["id"], "outcome": "rejected"})
                elif other in self._computers(command.user_id):
                    other.notify({"type": "device_add_resolved", "pairing_id": pairing["id"], "outcome": "rejected",
                                  "resolved_by_device_id": device_id})
            del self.pairings[pairing["id"]]
            return None
        # --- verze 2: otevreni zadosti se zavazkem (stav sdileny mezi spojenimi) ---
        if name == "device_add_challenge":
            pairing = self.pairings.get(command.pairing_id)
            if pairing is None:
                return done("expired")
            if pairing["state"] != "waiting_approval" or self.bound.get(pairing["id"], device_id) != device_id:
                return done("already_resolved")
            target = self._online_device(pairing["device_id"])
            if target is None:
                return done("peer_offline")
            self.bound[pairing["id"]] = device_id     # v provozu atomicky (SET NX)
            done()
            target.notify({"type": "device_add_challenged", "pairing_id": pairing["id"], "nonce_a": command.nonce_a})
            for other in self._members(command.user_id, connection):
                other.notify({"type": "device_add_claimed", "pairing_id": pairing["id"],
                              "claimed_by_device_id": device_id})
            return None
        if name == "device_add_reveal":
            pairing = self.pairings.get(command.pairing_id)
            approver = self._online_device(self.bound[command.pairing_id]) \
                if pairing is not None and command.pairing_id in self.bound else None
            if pairing is None:
                return done("expired")
            if approver is None:
                return done("peer_offline")
            done()
            approver.notify({"type": "device_add_revealed", "pairing_id": pairing["id"], "nonce_b": command.nonce_b})
            return None
        # --- verze 4: ucet pro nove zarizeni a jeho podpis ap-ka/2 (relay jen predava, overuji automaty) ---
        if name == "device_add_account":
            pairing = self.pairings.get(command.pairing_id)
            target = self._online_device(pairing["device_id"]) if pairing is not None else None
            if pairing is None:
                return done("expired")
            if self.bound.get(pairing["id"]) != device_id:
                return done("not_allowed")       # ucet posila jen zarizeni, ktere zadost otevrelo
            if target is None:
                return done("peer_offline")
            done()
            sealed = self.account_override if self.account_override is not None else command.sealed
            target.notify({"type": "device_add_account_delivered", "pairing_id": pairing["id"], "sealed": sealed})
            return None
        if name == "device_add_signed":
            pairing = self.pairings.get(command.pairing_id)
            approver = self._online_device(self.bound[command.pairing_id]) \
                if pairing is not None and command.pairing_id in self.bound else None
            if pairing is None:
                return done("expired")
            if approver is None:
                return done("peer_offline")
            done()
            pairing["key_agreement_signature"] = command.key_agreement_signature
            signature = self.signature_override if self.signature_override is not None \
                else command.key_agreement_signature
            approver.notify({"type": "device_add_signature", "pairing_id": pairing["id"],
                             "key_agreement_signature": signature})
            return None
        if name == "open_session" and self.open_session_refusal is not None:
            status, retry_after = self.open_session_refusal
            return done(status, retry_after=retry_after)
        if name == "open_session":
            target = next((other for other in self._members(command.user_id)
                           if other.device_id == command.target_device_id), None)
            if target is None and command.application in self.realm_policy["cross_account_applications"]:
                target = next((other for other in self.connections
                               if other.online and other.device_id == command.target_device_id), None)
            if target is None:
                return done("peer_offline")
            # Relay bere seznam z konfigurace connect.client_role_applications (+ pomocna direct); tady jako ukazka nasazeni chat a direct.
            if self.seen[target.device_id]["role"] == "client" and command.application not in ("chat", "direct"):
                return done("not_allowed")
            self.sessions += 1
            session_id, leg_node = os.urandom(16), "leg%d" % self.sessions
            done(id=session_id, session_token=os.urandom(32), leg_node=leg_node)
            target.notify({"type": "incoming_session", "session_id": session_id, "from_device_id": device_id,
                           "application": command.application, "session_token": os.urandom(32), "leg_node": leg_node})
            return None
        if name == "group_edges_sync":
            if command.group_id.startswith("refused-"):   # test: relay pozadavek odmitne
                return done("not_allowed")
            key = (command.user_id, command.group_id)
            if command.remove:
                self.group_edges.pop(key, None)
            else:
                self.group_edges[key] = list(command.member_user_ids)
            return done()
        # Pozvanky kontaktu (zjednodusene: bez lhut a stropu; verze 3 = box vysledku u invite_done).
        if name == "invite_create":
            self.invites[command.handle] = {"creator": command.user_id, "box": command.box, "accepter": None,
                                            "outcome": "pending", "result_box": None}
            return done(handle=command.handle, expires_in=300)
        if name == "invite_fetch":
            invite = self.invites.get(command.handle)
            if invite is None or invite["outcome"] != "pending":
                return done("invite_invalid")
            # Verze 4: ucet tvurce ze zaznamu pozvanky (nizsi verzi ho jadro relay vynecha).
            return done(box=invite["box"], expires_in=300, peer_user_id=invite["creator"])
        if name == "invite_accept":
            invite = self.invites.get(command.handle)
            if invite is None or invite["outcome"] != "pending" or invite["accepter"] is not None:
                return done("invite_invalid")
            invite["accepter"] = command.user_id
            done(expires_in=300)
            self._notify_user(invite["creator"], {"type": "invite_request", "handle": command.handle,
                                                  "box": command.box, "expires_in": 300,
                                                  "peer_user_id": command.user_id})   # verze 4: ucet prijemce
            return None
        if name == "invite_done":
            invite = self.invites.get(command.handle)
            if invite is None or invite["creator"] != command.user_id or invite["accepter"] is None:
                return done("invite_invalid")
            invite["outcome"] = "done"
            invite["result_box"] = getattr(command, "box", None)
            done()
            result = {"type": "invite_result", "handle": command.handle, "outcome": "done"}
            if invite["result_box"] is not None:
                result["box"] = invite["result_box"]
            self._notify_user(invite["accepter"], result)
            return None
        if name == "invite_status":
            invite = self.invites.get(command.handle)
            if invite is None:
                return done("invite_invalid")
            if invite["outcome"] == "pending":
                return done(outcome="pending", expires_in=300)
            if invite["result_box"] is not None:
                return done(outcome=invite["outcome"], box=invite["result_box"])
            return done(outcome=invite["outcome"])
        if name == "refresh_presence":
            return None
        if name == "close_transport":
            self._offline(connection)
            return None
        raise AssertionError("unexpected command " + name)


def start() -> tuple:
    """Spusti testovaci server s relay za nim: (relay, adresa "127.0.0.1:port")."""
    relay = DeviceRelay()
    ports = tls_test_server.start_in_thread(relay)
    return relay, "127.0.0.1:%d" % ports["good"]
