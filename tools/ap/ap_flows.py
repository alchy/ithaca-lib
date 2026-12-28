"""Zlate vektory toku ridiciho spojeni ap (L5).

@component tools
@purpose Nezavisle sestavi toky ridiciho spojeni (registrace, pridani zarizeni, spojeni): otevrene zpravy kazdeho spojeni a posloupnost logu zarizeni a relay.
@depends -

Tok = scenar nad pevnymi hodnotami: zpravy kazdeho spojeni v poradi na drate (otevreny text
ramcu obalu relay) a zaznamy logu kazdeho zarizeni a relay. Knihovna (ControlClient proti
ControlServer v pameti) musi dat presne tytez bajty a tytez zaznamy. Modul nevola knihovnu;
zpravy sklada z hodnot a koderu CBOR, log z katalogu udalosti.
"""

import ap_cbor as cbor
import ap_formats as fmt
import ap_log_catalog as catalog

NODE = "1"
ADDRESS = {"pc": "198.51.100.24", "mac": "203.0.113.7", "notebook": "203.0.113.8", "phone": "203.0.113.9"}
REGISTRATION_CODE = "7319"
REGISTRATION_TOTP = "492817"
DEVICE_ADD_TOTP = "305561"
WRONG_TOTP = "000000"

_EVENTS = {event["event"]: event for event in catalog.events()}


def upper(data):
    return bytes(data).hex().upper()


def log_entry(event, values):
    """Zaznam logu (kanal, uroven, zprava) udalosti katalogu; values = slovnik vsech poli."""
    entry = _EVENTS[event]
    names = [field["name"] for field in entry["fields"]]
    if set(names) != set(values):
        raise ValueError("udalost %s: pole %s, ocekavana %s" % (event, sorted(values), names))
    fields = []
    for field in entry["fields"]:
        value = values[field["name"]]
        if isinstance(value, bytes):
            value = upper(value)
        fields.append((field["name"], value))
    return {"channel": entry["channel"], "level": entry["level"], "message": fmt.log_message(event, fields)}


class Flow:
    def __init__(self, env, name, description):
        self.env = env
        self.name = name
        self.description = description
        self.connections = {}
        self.devices = {}
        self.request_ids = {}
        self.logs = {"relay": []}

    # --- spojeni a zpravy ---

    def connect(self, connection, device_name, held=None):
        """Nove spojeni zarizeni: obal relay. `held` = drzeny seznam uctu (list_bytes) pri startu automatu."""
        env = self.env
        device = env.devices[device_name]
        self.connections[connection] = []
        self.devices[connection] = device_name
        self.request_ids[connection] = 0
        self.logs.setdefault(device_name, [])
        if held is not None:
            self.accepted(connection, "local", held)
        service = fmt.fingerprint(fmt.ROLE_SERVICE, env.w.service_key)
        self.device_log(connection, "relay_handshake_started", service_key_fingerprint=service)
        self.device_log(connection, "relay_handshake_completed", service_key_fingerprint=service,
                        device_id=device.device_id)

    def _message(self, connection, sender, value):
        self.connections[connection].append({"from": sender, "value": self.env.readable(value),
                                             "cbor": cbor.encode(value).hex()})

    def request(self, connection, value):
        self.request_ids[connection] += 1
        request_id = self.request_ids[connection]
        self._message(connection, "device", dict(value, request_id=request_id))
        return request_id

    def result(self, connection, request_id, result):
        self._message(connection, "relay", {"reply_to": request_id, "result": result})

    def error(self, connection, request_id, code, retry_after=None):
        error = {"code": code}
        if retry_after is not None:
            error["retry_after"] = retry_after
        self._message(connection, "relay", {"reply_to": request_id, "error": error})

    def notify(self, connection, value):
        self._message(connection, "relay", value)

    def device_sends(self, connection, value):
        self._message(connection, "device", value)

    # --- log ---

    def device_log(self, connection, event, **values):
        self.logs[self.devices[connection]].append(log_entry(event, values))

    def audit(self, connection, event, user_id, outcome, **values):
        device = self.env.devices[self.devices[connection]]
        common = {"realm": self.env.realm, "node": NODE, "device_id": device.device_id, "user_id": user_id,
                  "client_address": ADDRESS[self.devices[connection]], "outcome": outcome}
        self.logs["relay"].append(log_entry(event, dict(common, **values)))

    def accepted(self, connection, source, list_bytes):
        content = cbor.decode(list_bytes)
        self.device_log(connection, "device_list_accepted", source=source, version=content["version"],
                        list_hash=fmt.sha256(list_bytes), device_count=len(content["devices"]))

    def unchanged(self, connection, source, list_bytes):
        self.device_log(connection, "device_list_unchanged", source=source,
                        version=cbor.decode(list_bytes)["version"], list_hash=fmt.sha256(list_bytes))

    def signed(self, connection, list_bytes):
        content = cbor.decode(list_bytes)
        self.device_log(connection, "device_list_signed", version=content["version"],
                        list_hash=fmt.sha256(list_bytes), device_count=len(content["devices"]))

    # --- slozene kroky ---

    def hello(self, connection, held=None, registered=False, pending=None, relay_list=None):
        """`hello` a odpoved. held = seznam, ktery zarizeni posila (list_bytes); relay_list = seznam,
        ktery relay posle v device_list_update (registrovane zarizeni)."""
        env = self.env
        info = env.info[self.devices[connection]]
        value = {"type": "hello", "realm": env.realm, "protocol_versions": [1], "device_info": info}
        if held is not None:
            value["device_list"] = cbor.decode(env.sign(held))
        request_id = self.request(connection, value)
        user_id = env.w.user_id if registered else ""
        state = "registered" if registered else "unregistered"
        result = {"device_state": state, "protocol_version": 1}
        if registered:
            result["user_id"] = user_id
        if pending is not None:
            result["pending"] = pending
        self.audit(connection, "connect", user_id, "ok", device_state=state, ap_version=info["ap_version"],
                   os_version=info["os_version"])
        self.result(connection, request_id, result)
        self.device_log(connection, "hello_completed", realm=env.realm, device_state=state, user_id=user_id,
                        protocol_version=1, pending_kind=pending["kind"] if pending else "",
                        pending_state=pending["state"] if pending else "")
        if relay_list is not None:
            self.notify(connection, {"type": "device_list_update", "device_list": cbor.decode(env.sign(relay_list))})

    def document(self):
        return {"name": self.name, "description": self.description, "connections": self.connections,
                "log": self.logs}


class Environment:
    """Pevne hodnoty toku nad svetem generatoru (generate.World)."""

    def __init__(self, w, g):
        self.w = w
        self.g = g
        self.realm = g.REALM
        self.email = g.EMAIL
        self.time = g.TIME
        self.readable = g.readable
        phone = g.Device("device Telefon", "Telefon", "phone")
        self.devices = {"pc": w.pc, "mac": w.mac, "notebook": w.notebook, "phone": phone}
        self.info = {
            "pc": w.pc.info(), "mac": w.mac.info(), "notebook": w.notebook.info(),
            "phone": {"device_name": "Telefon", "device_class": "phone", "role": "client", "os_account": "tomas",
                      "os_version": "Android 16", "ap_version": "1.0.0"},
        }
        self.hint = fmt.email_hint(self.email)
        self.user_fingerprint = fmt.fingerprint(fmt.ROLE_USER, w.user_public_key)
        self.pairing2 = g.seed("pairing id 2")[:16]
        self.self_wrap_ephemeral, self.self_wrap_scalar = g.p256_seed_key("self wrap ephemeral key")
        self.wrapped_for_pc, _ = fmt.wrap_secret(w.user_secret, w.user_id, w.pc.device_id, "user-key",
                                                 w.pc.key_agreement_key, self.self_wrap_ephemeral)
        self.notebook_wrap_ephemeral, self.notebook_wrap_scalar = g.p256_seed_key("wrap ephemeral key notebook")
        self.wrapped_for_notebook, _ = fmt.wrap_secret(
            w.user_secret, w.user_id, w.notebook.device_id, "user-key", w.notebook.key_agreement_key,
            self.notebook_wrap_ephemeral)
        # Vetev seznamu pro tok se zastaralym seznamem: MacBook prida telefon nad verzi 2 (odmitnuto),
        # potom nad verzi 3.
        t = self.time
        self.list3_phone = w.make_list(3, fmt.sha256(w.list2), t + 86410,
                                       [w.pc.entry(t), w.mac.entry(t + 600), phone.entry(t + 86410)])
        self.list4 = w.make_list(4, fmt.sha256(w.list3), t + 86420,
                                 [w.pc.entry(t), w.mac.entry(t + 600), w.notebook.entry(t + 86400),
                                  phone.entry(t + 86420)])

    def sign(self, list_bytes):
        return fmt.signed_list(list_bytes, self.w.user_private)

    def world(self):
        w, g = self.w, self.g
        devices = {}
        for name, device in self.devices.items():
            described = device.describe()
            described["device_info"] = self.info[name]
            described["client_address"] = ADDRESS[name]
            described["noise_ephemeral_private_key"] = g.seed("flow noise ephemeral " + name).hex()
            devices[name] = described
        return {
            "time": self.time, "realm": self.realm, "email": self.email, "node": NODE,
            "service_private_key": w.service_private.hex(), "service_key": w.service_key.hex(),
            "user_id": w.user_id, "user_private_scalar": "%064x" % w.user_scalar,
            "user_public_key": w.user_public_key.hex(),
            "registration_id": w.registration_id.hex(), "registration_code": REGISTRATION_CODE,
            "registration_totp": REGISTRATION_TOTP, "device_add_totp": DEVICE_ADD_TOTP, "wrong_totp": WRONG_TOTP,
            "pairing_id": w.pairing_id.hex(), "pairing_id_2": self.pairing2.hex(),
            "session_id": w.session_id.hex(), "caller_token": w.caller_token.hex(),
            "target_token": w.target_token.hex(), "leg_node": NODE,
            "self_wrap_ephemeral_scalar": "%064x" % self.self_wrap_scalar,
            "wrap_ephemeral_scalar": "%064x" % w.wrap_ephemeral_scalar,
            "notebook_wrap_ephemeral_scalar": "%064x" % self.notebook_wrap_scalar,
            "wrapped_for_pc": self.wrapped_for_pc.hex(), "wrapped_for_mac": w.wrapped_for_mac.hex(),
            "signed_list_1": w.signed1.hex(), "signed_list_2": w.signed2.hex(),
            "devices": devices,
        }


# --- toky ----------------------------------------------------------------------------------------

def registration_start(env, flow):
    """Spolecny zacatek: hello neregistrovaneho PC a `register`."""
    w, t = env.w, env.time
    flow.connect("pc", "pc")
    flow.hello("pc")
    request_id = flow.request("pc", {"type": "register", "email": env.email, "device_name": w.pc.name,
                                     "device_class": "computer", "realm": env.realm})
    flow.device_log("pc", "registration_started", realm=env.realm, email_hint=env.hint)
    return request_id


def registration_created(env, flow, request_id):
    w, t = env.w, env.time
    flow.audit("pc", "register", "", "ok", registration_id=w.registration_id, step="register", email_hint=env.hint,
               limit="")
    flow.audit("pc", "register", "", "ok", registration_id=w.registration_id, step="email_sent",
               email_hint=env.hint, limit="")
    flow.result("pc", request_id, {"registration_id": w.registration_id, "registration_code": REGISTRATION_CODE,
                                   "expires_at": t + 1800})
    flow.device_log("pc", "registration_created", registration_id=w.registration_id, expires_at=t + 1800)


def flow_registration(env, reset):
    w, t = env.w, env.time
    name = "registration_reset" if reset else "registration"
    description = ("R1 s resetem uctu: stejny prubeh na drate, relay ucet zaklada znovu (audit account_reset)."
                   if reset else
                   "R1: hello neregistrovaneho PC, register, potvrzeni e-mailu, spatny a spravny kod z telefonu, "
                   "account_init s prvnim seznamem.")
    flow = Flow(env, name, description)
    registration = w.registration_id
    registration_created(env, flow, registration_start(env, flow))
    flow.notify("pc", {"type": "register_email_confirmed", "registration_id": registration, "expires_at": t + 300})
    flow.device_log("pc", "registration_email_confirmed", registration_id=registration, expires_at=t + 300)
    if not reset:
        request_id = flow.request("pc", {"type": "register_confirm", "registration_id": registration,
                                         "totp_code": WRONG_TOTP})
        flow.device_log("pc", "registration_code_submitted", registration_id=registration)
        flow.audit("pc", "register", "", "bad_code", registration_id=registration, step="confirm",
                   email_hint=env.hint, limit="")
        flow.error("pc", request_id, "bad_code")
        flow.device_log("pc", "registration_failed", registration_id=registration, step="confirm",
                        error_code="bad_code", retry_after=0)
    request_id = flow.request("pc", {"type": "register_confirm", "registration_id": registration,
                                     "totp_code": REGISTRATION_TOTP})
    flow.device_log("pc", "registration_code_submitted", registration_id=registration)
    flow.audit("pc", "register", w.user_id, "ok", registration_id=registration, step="confirm", email_hint=env.hint,
               limit="")
    flow.result("pc", request_id, {"user_id": w.user_id})
    flow.device_log("pc", "registration_code_accepted", registration_id=registration, user_id=w.user_id)
    flow.device_log("pc", "user_key_created", user_key_fingerprint=env.user_fingerprint)
    flow.signed("pc", w.list1)
    request_id = flow.request("pc", {"type": "account_init", "user_public_key": w.user_public_key,
                                     "device_list": cbor.decode(w.signed1)})
    flow.audit("pc", "register", w.user_id, "ok", registration_id=registration, step="account_init",
               email_hint=env.hint, limit="")
    flow.audit("pc", "device_list_stored", w.user_id, "ok", version=1, list_hash=fmt.sha256(w.list1))
    flow.audit("pc", "account_reset" if reset else "account_created", w.user_id, "ok", registration_id=registration)
    flow.result("pc", request_id, {})
    flow.accepted("pc", "local", w.list1)
    flow.device_log("pc", "registration_completed", registration_id=registration, user_id=w.user_id,
                    user_key_fingerprint=env.user_fingerprint, device_list_version=1)
    document = flow.document()
    document["outputs"] = {"wrapped_user_key": env.wrapped_for_pc.hex()}
    return document


def flow_registration_expired(env):
    w = env.w
    flow = Flow(env, "registration_expired", "R1: registrace vyprsi pred potvrzenim (register_expired).")
    registration_created(env, flow, registration_start(env, flow))
    flow.notify("pc", {"type": "register_expired", "registration_id": w.registration_id})
    flow.device_log("pc", "registration_expired", registration_id=w.registration_id)
    return flow.document()


def flow_registration_cancelled(env):
    w = env.w
    flow = Flow(env, "registration_cancelled", "R1: uzivatel registraci zrusi (register_cancel).")
    registration_created(env, flow, registration_start(env, flow))
    request_id = flow.request("pc", {"type": "register_cancel", "registration_id": w.registration_id})
    flow.audit("pc", "register", "", "ok", registration_id=w.registration_id, step="cancelled",
               email_hint=env.hint, limit="")
    flow.result("pc", request_id, {})
    flow.device_log("pc", "registration_cancelled", registration_id=w.registration_id)
    return flow.document()


def flow_registration_throttled(env):
    flow = Flow(env, "registration_throttled",
                "R1: limit registraci na e-mail (throttled s retry_after; audit s polem limit).")
    request_id = registration_start(env, flow)
    flow.audit("pc", "register", "", "throttled", registration_id=b"", step="register", email_hint=env.hint,
               limit="registration_email")
    flow.error("pc", request_id, "throttled", 900)
    flow.device_log("pc", "registration_failed", registration_id=b"", step="register", error_code="throttled",
                    retry_after=900)
    return flow.document()


def pending_message(env, device, pairing, requested_at):
    return {"type": "device_add_pending", "pairing_id": pairing, "device_name": device.name,
            "device_class": device.device_class, "signing_key": device.signing_key,
            "key_agreement_key": device.key_agreement_key,
            "key_agreement_signature": device.key_agreement_signature, "requested_at": requested_at,
            "expires_at": requested_at + 300, "client_address": None}


def device_add_start(env, flow, connection, pairing, requested_at, approvers):
    """Nove zarizeni: hello, device_add_request, device_add_confirm; relay rozesle device_add_pending."""
    w = env.w
    name = flow.devices.get(connection, connection)
    device = env.devices[name]
    flow.connect(connection, name)
    flow.hello(connection)
    request_id = flow.request(connection, {
        "type": "device_add_request", "email": env.email, "device_name": device.name,
        "device_class": device.device_class, "key_agreement_key": device.key_agreement_key,
        "key_agreement_signature": device.key_agreement_signature})
    flow.device_log(connection, "device_add_started", realm=env.realm, email_hint=env.hint)
    flow.audit(connection, "device_add", "", "ok", pairing_id=pairing, step="request", email_hint=env.hint, limit="",
               reason="")
    flow.result(connection, request_id, {"pairing_id": pairing, "expires_at": requested_at + 300})
    flow.device_log(connection, "device_add_created", pairing_id=pairing, expires_at=requested_at + 300)
    request_id = flow.request(connection, {"type": "device_add_confirm", "pairing_id": pairing,
                                           "totp_code": DEVICE_ADD_TOTP})
    flow.device_log(connection, "device_add_code_submitted", pairing_id=pairing)
    flow.audit(connection, "device_add", w.user_id, "ok", pairing_id=pairing, step="confirm", email_hint=env.hint,
               limit="", reason="")
    flow.result(connection, request_id, {"user_public_key": w.user_public_key})
    flow.device_log(connection, "device_add_code_accepted", pairing_id=pairing,
                    user_key_fingerprint=env.user_fingerprint)
    message = pending_message(env, device, pairing, requested_at)
    message["client_address"] = ADDRESS[name]
    for approver in approvers:
        flow.notify(approver, message)
        flow.device_log(approver, "device_add_pending_received", pairing_id=pairing, new_device_id=device.device_id,
                        device_class=device.device_class, client_address=ADDRESS[name])


def registered_start(env, flow, connection, held):
    """Registrovane zarizeni se pripoji se seznamem, ktery drzi i relay."""
    flow.connect(connection, connection, held=held)
    flow.hello(connection, held=held, registered=True, relay_list=held)
    flow.unchanged(connection, "relay", held)


def approve(env, flow, connection, pairing, new_device, list_bytes, wrapped):
    w = env.w
    flow.signed(connection, list_bytes)
    value = {"type": "device_add_approve", "pairing_id": pairing, "device_list": cbor.decode(env.sign(list_bytes))}
    if wrapped is not None:
        value["wrapped_user_key"] = wrapped
    request_id = flow.request(connection, value)
    flow.device_log(connection, "device_add_approved", pairing_id=pairing, new_device_id=new_device.device_id,
                    replaced_device_id=b"", device_list_version=cbor.decode(list_bytes)["version"])
    return request_id


def approve_accepted(env, flow, connection, request_id, pairing, new_device, list_bytes):
    w = env.w
    version = cbor.decode(list_bytes)["version"]
    flow.audit(connection, "device_add", w.user_id, "ok", pairing_id=pairing, step="approve", email_hint=env.hint,
               limit="", reason="")
    flow.audit(connection, "device_list_stored", w.user_id, "ok", version=version, list_hash=fmt.sha256(list_bytes))
    flow.audit(connection, "device_added", w.user_id, "ok", pairing_id=pairing, new_device_id=new_device.device_id,
               replaced_device_id=b"", device_list_version=version)
    flow.result(connection, request_id, {})
    flow.accepted(connection, "local", list_bytes)


def result_message(env, pairing, list_bytes, wrapped):
    value = {"type": "device_add_result", "pairing_id": pairing, "outcome": "approved",
             "device_list": cbor.decode(env.sign(list_bytes))}
    if wrapped is not None:
        value["wrapped_user_key"] = wrapped
    return value


def complete_device_add(env, flow, connection, pairing, list_bytes, relay_list, refused=False):
    """Nove zarizeni prijme vysledek (kod uz potvrdilo) a posle hello se seznamem."""
    w = env.w
    flow.accepted(connection, "relay", list_bytes)
    flow.device_log(connection, "device_add_completed", pairing_id=pairing, user_id=w.user_id,
                    device_list_version=cbor.decode(list_bytes)["version"])
    if refused:
        # Relay uz drzi novejsi seznam: seznam ze zarizeni odmitne (older) a posle svuj.
        device = env.devices[flow.devices[connection]]
        common = {"realm": env.realm, "node": NODE, "device_id": device.device_id, "user_id": w.user_id,
                  "client_address": ADDRESS[flow.devices[connection]], "outcome": "ok"}
        flow.logs["relay"].append(log_entry("device_list_refused", dict(
            common, version=cbor.decode(list_bytes)["version"], list_hash=fmt.sha256(list_bytes), reason="older")))
    flow.hello(connection, held=list_bytes, registered=True, relay_list=relay_list)
    if relay_list == list_bytes:
        flow.unchanged(connection, "relay", relay_list)
    else:
        flow.accepted(connection, "relay", relay_list)


def flow_device_add_approved(env):
    w, t = env.w, env.time
    flow = Flow(env, "device_add_approved",
                "R2: MacBook zada o pridani, PC-pracovna schvali (novy seznam a obaleny klic), MacBook po "
                "potvrzeni parovaciho kodu vysledek prijme a ohlasi se se seznamem.")
    pairing = w.pairing_id
    registered_start(env, flow, "pc", w.list1)
    device_add_start(env, flow, "mac", pairing, t + 540, ["pc"])
    flow.device_log("mac", "device_add_confirmed", pairing_id=pairing, user_key_fingerprint=env.user_fingerprint)
    request_id = approve(env, flow, "pc", pairing, w.mac, w.list2, w.wrapped_for_mac)
    approve_accepted(env, flow, "pc", request_id, pairing, w.mac, w.list2)
    flow.notify("mac", result_message(env, pairing, w.list2, w.wrapped_for_mac))
    flow.device_log("mac", "device_add_result_received", pairing_id=pairing, outcome="approved")
    complete_device_add(env, flow, "mac", pairing, w.list2, w.list2)
    return flow.document()


def flow_device_add_rejected(env):
    w, t = env.w, env.time
    flow = Flow(env, "device_add_rejected", "R2: PC-pracovna zadost zamitne.")
    pairing = w.pairing_id
    registered_start(env, flow, "pc", w.list1)
    device_add_start(env, flow, "mac", pairing, t + 540, ["pc"])
    request_id = flow.request("pc", {"type": "device_add_reject", "pairing_id": pairing})
    flow.device_log("pc", "device_add_rejected", pairing_id=pairing, new_device_id=w.mac.device_id,
                    reason="user_rejected")
    flow.audit("pc", "device_add", w.user_id, "ok", pairing_id=pairing, step="reject", email_hint=env.hint, limit="",
               reason="")
    flow.result("pc", request_id, {})
    flow.notify("mac", {"type": "device_add_result", "pairing_id": pairing, "outcome": "rejected"})
    flow.device_log("mac", "device_add_result_received", pairing_id=pairing, outcome="rejected")
    return flow.document()


def flow_device_add_expired(env):
    w, t = env.w, env.time
    flow = Flow(env, "device_add_expired", "R2: zadost vyprsi; relay to oznami novemu zarizeni i pocitaci.")
    pairing = w.pairing_id
    registered_start(env, flow, "pc", w.list1)
    device_add_start(env, flow, "mac", pairing, t + 540, ["pc"])
    flow.notify("mac", {"type": "device_add_result", "pairing_id": pairing, "outcome": "expired"})
    flow.device_log("mac", "device_add_result_received", pairing_id=pairing, outcome="expired")
    flow.notify("pc", {"type": "device_add_resolved", "pairing_id": pairing, "outcome": "expired"})
    flow.device_log("pc", "device_add_resolved_received", pairing_id=pairing, outcome="expired",
                    resolved_by_device_id=b"")
    return flow.document()


def flow_two_computers(env):
    w, t = env.w, env.time
    phone = env.devices["phone"]
    flow = Flow(env, "device_add_two_computers_stale_list",
                "R2 se dvema pocitaci: PC-pracovna schvali Notebook (verze 3), MacBook ve stejne chvili schvali "
                "telefon nad verzi 2 - relay odpovi stale_list, MacBook po device_list_update podepise znovu "
                "(verze 4). Notebook pak posle hello se starsim seznamem a dostane novejsi.")
    pairing, pairing2 = w.pairing_id, env.pairing2
    registered_start(env, flow, "pc", w.list2)
    registered_start(env, flow, "mac", w.list2)
    device_add_start(env, flow, "notebook", pairing, t + 86340, ["pc", "mac"])
    device_add_start(env, flow, "phone", pairing2, t + 86350, ["pc", "mac"])
    # PC schvali Notebook; rozeslani ostatnim se zdrzi.
    request_id = approve(env, flow, "pc", pairing, w.notebook, w.list3, env.wrapped_for_notebook)
    approve_accepted(env, flow, "pc", request_id, pairing, w.notebook, w.list3)
    # MacBook schvali telefon nad verzi 2: relay uz drzi verzi 3.
    request_id = approve(env, flow, "mac", pairing2, phone, env.list3_phone, None)
    flow.audit("mac", "device_add", w.user_id, "stale_list", pairing_id=pairing2, step="approve",
               email_hint=env.hint, limit="", reason="")
    flow.error("mac", request_id, "stale_list")
    flow.device_log("mac", "device_add_approve_failed", pairing_id=pairing2, error_code="stale_list")
    # Rozeslani: Notebook dostane vysledek, MacBook rozhodnuti a novy seznam.
    flow.notify("notebook", result_message(env, pairing, w.list3, env.wrapped_for_notebook))
    flow.device_log("notebook", "device_add_result_received", pairing_id=pairing, outcome="approved")
    flow.notify("mac", {"type": "device_add_resolved", "pairing_id": pairing, "outcome": "approved",
                        "resolved_by_device_id": w.pc.device_id})
    flow.device_log("mac", "device_add_resolved_received", pairing_id=pairing, outcome="approved",
                    resolved_by_device_id=w.pc.device_id)
    flow.notify("mac", {"type": "device_list_update", "device_list": cbor.decode(w.signed3)})
    flow.accepted("mac", "relay", w.list3)
    request_id = approve(env, flow, "mac", pairing2, phone, env.list4, None)
    approve_accepted(env, flow, "mac", request_id, pairing2, phone, env.list4)
    flow.notify("phone", result_message(env, pairing2, env.list4, None))
    flow.device_log("phone", "device_add_result_received", pairing_id=pairing2, outcome="approved")
    flow.notify("pc", {"type": "device_add_resolved", "pairing_id": pairing2, "outcome": "approved",
                       "resolved_by_device_id": w.mac.device_id})
    flow.device_log("pc", "device_add_resolved_received", pairing_id=pairing2, outcome="approved",
                    resolved_by_device_id=w.mac.device_id)
    flow.notify("pc", {"type": "device_list_update", "device_list": cbor.decode(env.sign(env.list4))})
    flow.accepted("pc", "relay", env.list4)
    # Nova zarizeni potvrdi parovaci kod.
    flow.device_log("notebook", "device_add_confirmed", pairing_id=pairing, user_key_fingerprint=env.user_fingerprint)
    complete_device_add(env, flow, "notebook", pairing, w.list3, env.list4, refused=True)
    flow.device_log("phone", "device_add_confirmed", pairing_id=pairing2, user_key_fingerprint=env.user_fingerprint)
    complete_device_add(env, flow, "phone", pairing2, env.list4, env.list4)
    return flow.document()


def flow_connect(env):
    w, t = env.w, env.time
    flow = Flow(env, "connect",
                "R4: PC-pracovna zada spojeni na MacBook (connect, incoming_session); po odpojeni MacBooku "
                "dostane peer_offline.")
    registered_start(env, flow, "pc", w.list2)
    registered_start(env, flow, "mac", w.list2)
    request_id = flow.request("pc", {"type": "connect", "target_device_id": w.mac.device_id, "application": "shell"})
    flow.device_log("pc", "connect_requested", target_device_id=w.mac.device_id, application="shell")
    flow.audit("pc", "session_open", w.user_id, "ok", session_id=w.session_id, target_device_id=w.mac.device_id,
               application="shell")
    flow.result("pc", request_id, {"session_id": w.session_id, "session_token": w.caller_token, "leg_node": NODE})
    flow.device_log("pc", "connect_accepted", session_id=w.session_id, target_device_id=w.mac.device_id,
                    leg_node=NODE)
    flow.notify("mac", {"type": "incoming_session", "session_id": w.session_id, "from_device_id": w.pc.device_id,
                        "application": "shell", "session_token": w.target_token, "leg_node": NODE})
    flow.device_log("mac", "incoming_session_received", session_id=w.session_id, from_device_id=w.pc.device_id,
                    application="shell", leg_node=NODE)
    flow.device_sends("mac", {"type": "bye", "reason": "shutdown"})
    flow.audit("mac", "disconnect", w.user_id, "ok", reason="bye_shutdown")
    request_id = flow.request("pc", {"type": "connect", "target_device_id": w.mac.device_id, "application": "shell"})
    flow.device_log("pc", "connect_requested", target_device_id=w.mac.device_id, application="shell")
    flow.audit("pc", "session_open", w.user_id, "peer_offline", session_id=b"", target_device_id=w.mac.device_id,
               application="shell")
    flow.error("pc", request_id, "peer_offline")
    flow.device_log("pc", "connect_failed", target_device_id=w.mac.device_id, error_code="peer_offline",
                    retry_after=0)
    return flow.document()


def flow_pending_after_outage(env):
    w, t = env.w, env.time
    flow = Flow(env, "pending_after_outage",
                "Vypadek pri pridani zarizeni: MacBook po potvrzeni kodu ztrati spojeni, PC-pracovna mezitim "
                "schvali; po novem hello dostane MacBook vysledek v poli pending.")
    pairing = w.pairing_id
    registered_start(env, flow, "pc", w.list1)
    device_add_start(env, flow, "mac", pairing, t + 540, ["pc"])
    flow.audit("mac", "disconnect", "", "ok", reason="network")
    request_id = approve(env, flow, "pc", pairing, w.mac, w.list2, w.wrapped_for_mac)
    approve_accepted(env, flow, "pc", request_id, pairing, w.mac, w.list2)
    flow.connect("mac-2", "mac")
    flow.hello("mac-2", pending={"kind": "device_add", "id": pairing, "state": "approved", "expires_at": t + 840,
                                 "user_public_key": w.user_public_key, "device_list": cbor.decode(w.signed2),
                                 "wrapped_user_key": w.wrapped_for_mac})
    flow.device_log("mac-2", "device_add_code_accepted", pairing_id=pairing,
                    user_key_fingerprint=env.user_fingerprint)
    flow.device_log("mac-2", "device_add_confirmed", pairing_id=pairing, user_key_fingerprint=env.user_fingerprint)
    complete_device_add(env, flow, "mac-2", pairing, w.list2, w.list2)
    return flow.document()


def build(w, g):
    """Dokument control-flows.json. w = generate.World, g = modul generatoru (pevne hodnoty a pomocnici)."""
    env = Environment(w, g)
    flows = [
        flow_registration(env, reset=False), flow_registration(env, reset=True), flow_registration_expired(env),
        flow_registration_cancelled(env), flow_registration_throttled(env), flow_device_add_approved(env),
        flow_device_add_rejected(env), flow_device_add_expired(env), flow_two_computers(env), flow_connect(env),
        flow_pending_after_outage(env),
    ]
    return {
        "description": "Toky ridiciho spojeni (L5): pro kazdy scenar zpravy kazdeho spojeni v poradi na drate "
                       "(otevreny text ramcu obalu relay) a zaznamy logu kazdeho zarizeni a relay. "
                       "ap-messages.md, ap-registry.md.",
        "fields": {
            "world": "pevne hodnoty scenaru: cas (sekundy od epochy), klice, identifikatory a kody, ktere v toku "
                     "vydava relay, jednorazove klice obaleni a zarizeni (klice, device_info, adresa)",
            "connections": "zpravy spojeni v poradi: from = device nebo relay, value = obsah citelne, "
                           "cbor = bajty zpravy",
            "log": "zaznamy (kanal, uroven, zprava) podle zarizeni a pro relay (auditni stopa spojeni); "
                   "poradi plati v ramci jednoho pisatele",
            "outputs": "hodnoty, ktere tok vyrobi mimo drat (obaleny uzivatelsky klic pro vlastni zarizeni)",
        },
        "world": env.world(),
        "flows": flows,
    }
