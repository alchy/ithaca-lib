"""Katalog udalosti deterministickeho logu apssh jako data.

@component tools
@purpose Katalog udalosti logu apssh (jmeno, uroven, kanal loggeru, pole a typy); zdroj tabulek v apssh-log-events.md.
@depends -
"""

ERROR_CODES = [
    "version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled",
    "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid",
    "unknown_type", "unavailable",
]

# Vycty: jmeno -> povolene hodnoty. Hodnota "" znamena "neni znamo / netyka se".
ENUMS = {
    "error_code": ERROR_CODES,
    "outcome": ["ok", "email_failed"] + ERROR_CODES,
    "connect_failure": ["dns", "tcp", "tls", "certificate", "websocket", "timeout"],
    "close_reason": [
        "local", "peer", "network", "keepalive_timeout", "bye_shutdown", "bye_replaced", "bye_revoked",
        "bye_invalid", "bye_expired", "decrypt_failed", "protocol_error", "token_invalid", "pair_timeout",
    ],
    "handshake_role": ["init", "resp"],
    "handshake_failure": [
        "message_length", "decrypt_failed", "auth_frame_invalid", "peer_is_self", "peer_mismatch",
        "signature_invalid", "version_mismatch", "peer_unknown", "list_fork", "list_rejected", "closed",
    ],
    "device_class": ["computer", "phone"],
    "device_state": ["unregistered", "registered"],
    "pending_kind": ["", "registration", "device_add"],
    "pending_state": [
        "", "waiting_email", "waiting_code", "waiting_account_init", "waiting_approval", "approved", "rejected",
    ],
    "list_source": ["local", "relay", "peer", "device"],
    "list_rejection": ["invalid", "bad_signature", "wrong_account", "older", "fork", "broken_chain"],
    "list_action": ["none", "send", "receive"],
    "registration_step": ["register", "confirm", "account_init"],
    "device_add_step": ["request", "confirm", "result"],
    "device_add_outcome": ["approved", "rejected", "expired"],
    "device_add_discard": ["not_confirmed", "list_rejected", "user_key_mismatch", "unwrap_failed"],
    "device_add_rejection": ["user_rejected", "device_id_mismatch", "key_agreement_signature_invalid"],
    "session_refusal": ["role_client", "unknown_device", "self"],
    "message_rejection": ["invalid", "unknown_type", "too_large", "unexpected_reply"],
    "ssh_role": ["client", "server"],
    "ssh_request": ["none", "keyboard_interactive"],
    "ssh_method": ["password", "grant"],
    "ssh_failure": ["bad_password", "blocked", "policy_denied", "cancelled"],
    "access_end": ["caller_request", "local_revoke"],
    "throttle_limit": [
        "compat", "realms", "registration_address", "registration_email", "device_add_address",
        "device_add_email", "totp",
    ],
    "audit_register_step": ["register", "email_sent", "email_confirmed", "confirm", "account_init", "expired", "cancelled"],
    "audit_device_add_step": ["request", "confirm", "approve", "reject", "expired"],
    "write_setting": ["slots_total", "locked"],
}

# Typy poli: text, integer, boolean, seconds (cas, sekundy od epochy), id16 / id32 / fingerprint
# (hex velkymi pismeny, 32 / 64 / 64 znaku), enum:<jmeno>.
SESSION = [("session_id", "id16")]
REGISTRATION = [("registration_id", "id16")]
PAIRING = [("pairing_id", "id16")]
AUDIT = [("realm", "text"), ("node", "text"), ("device_id", "id32"), ("user_id", "text"),
         ("client_address", "text"), ("outcome", "enum:outcome")]

# Oddily: (nadpis, uvodni veta, [(udalost, uroven, kanal, pole, kdy)]).
SECTIONS = [
    ("Řídicí spojení a datová noha (L1)", "Klient. `attempt` počítá pokusy od posledního úspěšného spojení (od 1).", [
        ("control_connecting", "INFO", "apssh.transport", [("relay", "text"), ("attempt", "integer")],
         "začíná pokus o řídicí spojení (`relay` = `host:port`)"),
        ("control_connected", "INFO", "apssh.transport", [("relay", "text"), ("attempt", "integer")],
         "WebSocket řídicího spojení je otevřený"),
        ("control_connect_failed", "WARNING", "apssh.transport",
         [("relay", "text"), ("attempt", "integer"), ("reason", "enum:connect_failure")],
         "pokus o řídicí spojení selhal"),
        ("control_retry_scheduled", "INFO", "apssh.transport", [("attempt", "integer"), ("delay_seconds", "integer")],
         "naplánován další pokus; `delay_seconds` je základ 1, 2, 4 … 30 bez náhodné odchylky"),
        ("control_disconnected", "WARNING", "apssh.transport", [("relay", "text"), ("reason", "enum:close_reason")],
         "řídicí spojení skončilo"),
        ("leg_connecting", "INFO", "apssh.transport", SESSION + [("leg_node", "text")], "otevírá se datová noha"),
        ("leg_connected", "INFO", "apssh.transport", SESSION + [("leg_node", "text")],
         "noha je otevřená a `session_token` odeslán"),
        ("leg_connect_failed", "WARNING", "apssh.transport",
         SESSION + [("leg_node", "text"), ("reason", "enum:connect_failure")], "nohu se nepodařilo otevřít"),
        ("leg_closed", "INFO", "apssh.transport", SESSION + [("reason", "enum:close_reason")], "noha skončila"),
    ]),
    ("Obaly (L2)", "Klient. `role` je role v handshaku apssh obalu (`init` = volající).", [
        ("relay_handshake_started", "INFO", "apssh.secure", [("service_key_fingerprint", "fingerprint")],
         "odeslána první zpráva obalu relay"),
        ("relay_handshake_completed", "INFO", "apssh.secure",
         [("service_key_fingerprint", "fingerprint"), ("device_id", "id32")],
         "obal relay stojí, ověřovací rámec odeslán"),
        ("relay_handshake_failed", "ERROR", "apssh.secure",
         [("service_key_fingerprint", "fingerprint"), ("reason", "enum:handshake_failure")],
         "obal relay selhal"),
        ("e2e_handshake_started", "INFO", "apssh.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32")],
         "začíná handshake apssh obalu (`peer_device_id` = očekávaný protějšek)"),
        ("e2e_handshake_completed", "INFO", "apssh.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32"), ("protocol_version", "integer")],
         "protějšek je ověřený (podpis, id, verze, seznam zařízení)"),
        ("e2e_handshake_failed", "WARNING", "apssh.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32"),
                    ("reason", "enum:handshake_failure")],
         "apssh obal selhal, spojení se zavírá bez odpovědi"),
    ]),
    ("Identita a seznam zařízení (L4)", "Klient. `list_hash` = SHA-256 nad `list_bytes`; neznámá hodnota je `0` nebo `\"\"`.", [
        ("device_identity_created", "INFO", "apssh.identity", [("device_id", "id32"), ("device_class", "enum:device_class")],
         "po instalaci vznikla identita zařízení"),
        ("user_key_created", "INFO", "apssh.identity", [("user_key_fingerprint", "fingerprint")],
         "vznikl uživatelský klíč (registrace)"),
        ("user_key_stored", "INFO", "apssh.identity", [("user_key_fingerprint", "fingerprint")],
         "uživatelský klíč je zamčený dohodovým klíčem čipu a uložený (`apssh.user_key.wrapped`)"),
        ("device_list_signed", "INFO", "apssh.identity",
         [("version", "integer"), ("list_hash", "fingerprint"), ("device_count", "integer")],
         "zařízení podepsalo novou verzi seznamu"),
        ("device_list_accepted", "INFO", "apssh.identity",
         [("source", "enum:list_source"), ("version", "integer"), ("list_hash", "fingerprint"),
          ("device_count", "integer")],
         "přijat a uložen novější seznam"),
        ("device_list_unchanged", "DEBUG", "apssh.identity",
         [("source", "enum:list_source"), ("version", "integer"), ("list_hash", "fingerprint")],
         "přišel seznam shodný s uloženým"),
        ("device_list_rejected", "WARNING", "apssh.identity",
         [("source", "enum:list_source"), ("version", "integer"), ("list_hash", "fingerprint"),
          ("reason", "enum:list_rejection")],
         "seznam odmítnut; nic se nemění"),
        ("device_list_state_exchanged", "INFO", "apssh.identity",
         SESSION + [("own_version", "integer"), ("peer_version", "integer"), ("action", "enum:list_action")],
         "výměna stavu seznamu uvnitř apssh obalu"),
    ]),
    ("Řídicí zprávy: hello (L5)", "Klient.", [
        ("hello_completed", "INFO", "apssh.service",
         [("realm", "text"), ("device_state", "enum:device_state"), ("user_id", "text"),
          ("protocol_version", "integer"), ("pending_kind", "enum:pending_kind"),
          ("pending_state", "enum:pending_state")],
         "relay odpověděl na `hello`"),
        ("hello_failed", "ERROR", "apssh.service", [("realm", "text"), ("error_code", "enum:error_code")],
         "`hello` skončilo chybou"),
        ("registration_lost", "WARNING", "apssh.service", [("realm", "text"), ("user_id", "text")],
         "zařízení je místně registrované, ale relay hlásí `unregistered` (účet byl založen znovu)"),
        ("control_message_rejected", "WARNING", "apssh.service", [("reason", "enum:message_rejection")],
         "přijatá řídicí zpráva je chybná; spojení se zavírá"),
        ("devices_status_received", "DEBUG", "apssh.service", [("device_count", "integer"), ("online_count", "integer")],
         "přišel `devices_status`"),
    ]),
    ("Registrace (R1, včetně resetu účtu)", "Klient. Reset účtu klient od registrace nerozliší; pozná ho jen relay (audit `account_reset`) a staré zařízení (`registration_lost`).", [
        ("registration_started", "INFO", "apssh.service", [("realm", "text"), ("email_hint", "text")],
         "odesláno `register`"),
        ("registration_created", "INFO", "apssh.service", REGISTRATION + [("expires_at", "seconds")],
         "relay registraci založil a poslal e-mail"),
        ("registration_email_confirmed", "INFO", "apssh.service", REGISTRATION + [("expires_at", "seconds")],
         "e-mail potvrzen na stránce; běží 5 minut na kód"),
        ("registration_code_submitted", "INFO", "apssh.service", REGISTRATION, "odesláno `register_confirm`"),
        ("registration_code_accepted", "INFO", "apssh.service", REGISTRATION + [("user_id", "text")],
         "kód z telefonu přijat"),
        ("registration_completed", "INFO", "apssh.service",
         REGISTRATION + [("user_id", "text"), ("user_key_fingerprint", "fingerprint"),
                         ("device_list_version", "integer")],
         "`account_init` přijat, účet je aktivní"),
        ("registration_failed", "WARNING", "apssh.service",
         REGISTRATION + [("step", "enum:registration_step"), ("error_code", "enum:error_code"),
                         ("retry_after", "integer")],
         "krok registrace skončil chybou (`registration_id` u kroku `register` prázdné; `retry_after` 0, když ho chyba nenese)"),
        ("registration_expired", "WARNING", "apssh.service", REGISTRATION, "přišlo `register_expired`"),
        ("registration_cancelled", "INFO", "apssh.service", REGISTRATION, "uživatel registraci zrušil"),
    ]),
    ("Přidání zařízení – nové zařízení (R2)", "Klient na novém zařízení.", [
        ("device_add_started", "INFO", "apssh.service", [("realm", "text"), ("email_hint", "text")],
         "odesláno `device_add_request`"),
        ("device_add_created", "INFO", "apssh.service", PAIRING + [("expires_at", "seconds")], "relay párování založil"),
        ("device_add_code_submitted", "INFO", "apssh.service", PAIRING, "odesláno `device_add_confirm`"),
        ("device_add_code_accepted", "INFO", "apssh.service", PAIRING + [("user_key_fingerprint", "fingerprint")],
         "kód z telefonu přijat; z klíče účtu je spočítaný párovací kód"),
        ("device_add_confirmed", "INFO", "apssh.service", PAIRING + [("user_key_fingerprint", "fingerprint")],
         "uživatel potvrdil párovací kód na tomto zařízení"),
        ("device_add_result_received", "INFO", "apssh.service", PAIRING + [("outcome", "enum:device_add_outcome")],
         "přišlo `device_add_result`"),
        ("device_add_completed", "INFO", "apssh.service",
         PAIRING + [("user_id", "text"), ("device_list_version", "integer")],
         "seznam a uživatelský klíč jsou ověřené a uložené"),
        ("device_add_discarded", "ERROR", "apssh.service", PAIRING + [("reason", "enum:device_add_discard")],
         "výsledek přidání zahozen (R2)"),
        ("device_add_failed", "WARNING", "apssh.service",
         PAIRING + [("step", "enum:device_add_step"), ("error_code", "enum:error_code"),
                    ("retry_after", "integer")],
         "krok přidání skončil chybou (`pairing_id` u kroku `request` prázdné)"),
    ]),
    ("Přidání zařízení – schvalující počítač (R2)", "Klient na počítači účtu.", [
        ("device_add_pending_received", "INFO", "apssh.service",
         PAIRING + [("new_device_id", "id32"), ("device_class", "enum:device_class"),
                    ("client_address", "text")],
         "přišlo `device_add_pending`"),
        ("device_add_approved", "INFO", "apssh.service",
         PAIRING + [("new_device_id", "id32"), ("replaced_device_id", "id32"),
                    ("device_list_version", "integer")],
         "uživatel potvrdil kód; odesláno `device_add_approve` (`replaced_device_id` prázdné, když se nic nenahrazuje)"),
        ("device_add_rejected", "WARNING", "apssh.service",
         PAIRING + [("new_device_id", "id32"), ("reason", "enum:device_add_rejection")],
         "odesláno `device_add_reject`"),
        ("device_add_approve_failed", "WARNING", "apssh.service", PAIRING + [("error_code", "enum:error_code")],
         "relay `device_add_approve` nebo `device_add_reject` odmítl"),
        ("device_add_resolved_received", "INFO", "apssh.service",
         PAIRING + [("outcome", "enum:device_add_outcome"), ("resolved_by_device_id", "id32")],
         "o přidání rozhodl jiný počítač"),
    ]),
    ("Spojení (R4)", "Klient; `connect_*` na volajícím, `incoming_session_*` na cíli.", [
        ("connect_requested", "INFO", "apssh.service", [("target_device_id", "id32"), ("application", "text")],
         "odesláno `connect`"),
        ("connect_accepted", "INFO", "apssh.service",
         SESSION + [("target_device_id", "id32"), ("leg_node", "text")], "relay vydal token nohy"),
        ("connect_failed", "WARNING", "apssh.service",
         [("target_device_id", "id32"), ("error_code", "enum:error_code"), ("retry_after", "integer")],
         "`connect` skončilo chybou"),
        ("incoming_session_received", "INFO", "apssh.service",
         SESSION + [("from_device_id", "id32"), ("application", "text"), ("leg_node", "text")],
         "přišlo `incoming_session`"),
        ("incoming_session_refused", "WARNING", "apssh.service",
         SESSION + [("from_device_id", "id32"), ("reason", "enum:session_refusal")],
         "cíl nohu neotevře"),
    ]),
    ("SSH, přihlášení a kanály (L3)", "Klient. `channel` je číslo kanálu SSH na této straně. Příkaz ani jeho výstup se nelogují.", [
        ("ssh_started", "INFO", "apssh.session", SESSION + [("role", "enum:ssh_role")], "uvnitř apssh obalu začíná SSH"),
        ("ssh_authentication_requested", "INFO", "apssh.session",
         SESSION + [("peer_device_id", "id32"), ("request", "enum:ssh_request")],
         "cíl rozhodl, co chce: `none` (zařízení má povolení) nebo heslo účtu OS"),
        ("ssh_authenticated", "INFO", "apssh.session",
         SESSION + [("peer_device_id", "id32"), ("method", "enum:ssh_method")],
         "přihlášení uspělo heslem (`password`) nebo povolením (`grant`)"),
        ("ssh_authentication_failed", "WARNING", "apssh.session",
         SESSION + [("peer_device_id", "id32"), ("reason", "enum:ssh_failure"), ("attempts_left", "integer")],
         "přihlášení selhalo"),
        ("access_granted", "INFO", "apssh.session", [("peer_device_id", "id32")],
         "cíl zapsal povolení pro volající zařízení"),
        ("access_ended", "INFO", "apssh.session", [("peer_device_id", "id32"), ("reason", "enum:access_end")],
         "povolení skončilo (`access-end@apssh` nebo odvolání na cíli)"),
        ("access_blocked", "WARNING", "apssh.session", [("peer_device_id", "id32"), ("blocked_until", "seconds")],
         "tři špatná hesla – blokace 15 minut"),
        ("channel_opened", "INFO", "apssh.session", SESSION + [("channel", "integer"), ("channel_type", "text")],
         "otevřen kanál"),
        ("exec_started", "INFO", "apssh.session", SESSION + [("channel", "integer")], "na kanálu spuštěn příkaz"),
        ("exec_finished", "INFO", "apssh.session", SESSION + [("channel", "integer"), ("exit_status", "integer")],
         "příkaz skončil"),
        ("channel_closed", "INFO", "apssh.session", SESSION + [("channel", "integer")], "kanál zavřen"),
        ("session_closed", "INFO", "apssh.session", SESSION + [("reason", "enum:close_reason")], "spojení skončilo"),
    ]),
    ("Relay – provozní log", "Jen to, co nastane dřív, než je znám realm (část S).", [
        ("relay_started", "INFO", "apssh.relay", [("node", "text"), ("relay_version", "text")], "uzel běží"),
        ("compat_requested", "INFO", "apssh.relay",
         [("node", "text"), ("client_address", "text"), ("client_version", "text"), ("compatible", "boolean")],
         "dotaz `compat`"),
        ("realms_requested", "INFO", "apssh.relay", [("node", "text"), ("client_address", "text")], "dotaz `realms`"),
        ("request_throttled", "WARNING", "apssh.relay",
         [("node", "text"), ("client_address", "text"), ("limit", "enum:throttle_limit")],
         "zasáhl limit"),
        ("proxy_header_rejected", "ERROR", "apssh.relay", [("node", "text")],
         "požadavek bez platné hlavičky `X-Apssh-Proxy`"),
        ("relay_handshake_rejected", "WARNING", "apssh.relay",
         [("node", "text"), ("client_address", "text"), ("reason", "enum:handshake_failure")],
         "handshake obalu relay selhal"),
        ("hello_rejected", "WARNING", "apssh.relay",
         [("node", "text"), ("client_address", "text"), ("device_id", "id32"), ("error_code", "enum:error_code")],
         "`hello` odmítnuto dřív, než je znám realm"),
        ("leg_rejected", "WARNING", "apssh.relay",
         [("node", "text"), ("client_address", "text"), ("reason", "enum:close_reason")],
         "datová noha odmítnuta (`token_invalid`, `pair_timeout`)"),
    ]),
    ("Relay – auditní stopa realmu", "Společná pole v tomto pořadí: `realm`, `node`, `device_id`, `user_id`, `client_address`, `outcome`; pak pole události. Neznámé `device_id` nebo `user_id` je `\"\"`.", [
        ("connect", "INFO", "apssh.audit",
         AUDIT + [("device_state", "enum:device_state"), ("apssh_version", "text"), ("os_version", "text")],
         "`hello` vyřízeno"),
        ("disconnect", "INFO", "apssh.audit", AUDIT + [("reason", "enum:close_reason")], "řídicí spojení skončilo"),
        ("register", "INFO", "apssh.audit",
         AUDIT + [("registration_id", "id16"), ("step", "enum:audit_register_step"), ("email_hint", "text")],
         "krok registrace"),
        ("account_created", "INFO", "apssh.audit", AUDIT + [("registration_id", "id16")], "účet je aktivní (nový)"),
        ("account_reset", "WARNING", "apssh.audit", AUDIT + [("registration_id", "id16")],
         "účet založen znovu pod stejným e-mailem; starý registr smazán"),
        ("device_add", "INFO", "apssh.audit",
         AUDIT + [("pairing_id", "id16"), ("step", "enum:audit_device_add_step"), ("email_hint", "text")],
         "krok přidání zařízení"),
        ("device_added", "INFO", "apssh.audit",
         AUDIT + [("pairing_id", "id16"), ("new_device_id", "id32"), ("replaced_device_id", "id32"),
                  ("device_list_version", "integer")],
         "zařízení přidáno do účtu"),
        ("device_list_stored", "INFO", "apssh.audit",
         AUDIT + [("version", "integer"), ("list_hash", "fingerprint")], "relay převzal novější seznam"),
        ("device_list_refused", "WARNING", "apssh.audit",
         AUDIT + [("version", "integer"), ("list_hash", "fingerprint"), ("reason", "enum:list_rejection")],
         "relay seznam odmítl"),
        ("session_open", "INFO", "apssh.audit",
         AUDIT + [("session_id", "id16"), ("target_device_id", "id32"), ("application", "text")],
         "`connect` vyřízeno"),
        ("session_close", "INFO", "apssh.audit", AUDIT + [("session_id", "id16"), ("reason", "enum:close_reason")],
         "datové nohy skončily"),
        ("admin_login", "INFO", "apssh.audit", AUDIT, "přihlášení správce do konzole"),
        ("admin_logout", "INFO", "apssh.audit", AUDIT, "odhlášení správce"),
        ("write", "INFO", "apssh.audit", AUDIT + [("setting", "enum:write_setting"), ("value", "text")],
         "změna nastavení realmu správcem"),
    ]),
]

LEVELS = ["DEBUG", "INFO", "WARNING", "ERROR"]
CHANNELS = ["apssh.transport", "apssh.secure", "apssh.session", "apssh.identity", "apssh.service",
            "apssh.relay", "apssh.audit"]


def events():
    """Vsechny udalosti katalogu jako seznam slovniku."""
    result = []
    for _, _, rows in SECTIONS:
        for name, level, channel, fields, _ in rows:
            result.append({"event": name, "level": level, "channel": channel,
                           "fields": [{"name": field, "type": kind} for field, kind in fields]})
    return result


def markdown_tables():
    """Tabulky udalosti pro apssh-log-events.md (mezi znackami BEGIN/END)."""
    lines = []
    for title, intro, rows in SECTIONS:
        lines += ["### " + title, "", intro, "", "| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |",
                  "|---|---|---|---|---|"]
        for name, level, channel, fields, when in rows:
            listed = ", ".join("`%s` %s" % (field, kind.replace("enum:", "výčet ")) for field, kind in fields)
            lines.append("| `%s` | %s | `%s` | %s | %s |" % (name, level, channel, listed or "–", when))
        lines.append("")
    lines += ["### Výčty", "", "| Výčet | Hodnoty |", "|---|---|"]
    for name, values in ENUMS.items():
        lines.append("| %s | %s |" % (name, " · ".join("`%s`" % value if value else "`\"\"`" for value in values)))
    return "\n".join(lines) + "\n"
