"""Katalog udalosti deterministickeho logu ap jako data.

@component tools
@purpose Katalog udalosti logu ap (jmeno, uroven, kanal loggeru, pole a typy); zdroj tabulek v ap-log-events.md.
@depends -
"""

ERROR_CODES = [
    "version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled",
    "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid",
    "unknown_type", "unavailable",
    # Doplneno pozdeji (jen na konec): pozvanky kontaktu a verze 2 ridicich zprav.
    "invite_invalid", "invite_expired", "contact_limit", "mailbox_full", "group_limit", "group_member_limit",
]

# Vycty: jmeno -> povolene hodnoty. Hodnota "" znamena "neni znamo / netyka se".
ENUMS = {
    "error_code": ERROR_CODES,
    "outcome": ["ok", "email_failed"] + ERROR_CODES,
    "connect_failure": ["dns", "tcp", "tls", "certificate", "websocket", "timeout", "proxy"],
    "close_reason": [
        "local", "peer", "network", "keepalive_timeout", "bye_shutdown", "bye_replaced", "bye_revoked",
        "bye_invalid", "bye_expired", "decrypt_failed", "protocol_error", "token_invalid", "pair_timeout",
    ],
    "direct_reason": [
        "off", "not_eligible", "recent_failure", "busy", "helper_refused", "helper_not_opened", "no_answer",
        "no_address", "no_path", "internal", "cancelled", "not_offered", "relay_first",
    ],
    "handshake_role": ["init", "resp"],
    "handshake_failure": [
        "message_length", "decrypt_failed", "auth_frame_invalid", "peer_is_self", "peer_mismatch",
        "signature_invalid", "version_mismatch", "peer_unknown", "list_fork", "list_rejected",
        "list_state_invalid", "closed", "timeout",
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
    "device_add_step": ["request", "confirm", "result", "challenge", "reveal", "account", "signed"],
    "device_add_outcome": ["approved", "rejected", "expired"],
    "device_add_discard": ["not_confirmed", "list_rejected", "user_key_mismatch", "unwrap_failed", "commitment_lost",
                           "reveal_failed", "sas_failed", "account_invalid", "account_mismatch", "signed_failed",
                           "link_closed", "result_unexpected"],
    "device_add_rejection": ["user_rejected", "device_id_mismatch", "key_agreement_signature_invalid",
                             "pending_conflict", "commitment_missing", "sas_failed"],
    "session_refusal": ["role_client", "unknown_device", "self"],
    "message_rejection": ["invalid", "unknown_type", "too_large", "unexpected_reply"],
    "throttle_limit": ["compat", "realms", "registration_address", "registration_email", "device_add_address", "totp"],
    "audit_limit": ["", "registration_address", "registration_email", "device_add_address", "totp"],
    "email_kind": ["registration", "account_reset", "device_added"],
    "audit_register_step": ["register", "email_sent", "email_confirmed", "confirm", "account_init", "expired", "cancelled"],
    "audit_device_add_step": ["request", "confirm", "approve", "reject", "expired", "challenge", "reveal", "account",
                              "signed"],
    "write_setting": ["slots_total", "locked"],
    # Verze 2 ridicich zprav: parovani se zavazkem, offline schranka, push.
    "pairing_qr_outcome": ["match", "mismatch", "other_request", "malformed", "unsupported"],
    "push_platform": ["fcm", "apns"],
    "push_wake_reason": ["mailbox", "device_add", "incoming_session"],
    "mailbox_operation": ["push_register", "push_unregister", "mailbox_put", "mailbox_fetch", "mailbox_ack"],
    "device_add_pending_ignore": ["duplicate", "finished", "limit"],
    "device_add_reply_ignore": ["other_pairing", "wrong_step", "stale_request"],
    # Pridano na konec (interni cisla vyctu v tabulce C++ se nemeni). Proc zadost skoncila krokem expired:
    # lhuta vyprsela, zarizeni zalozilo novou operaci, spojeni zadatele se zavazkem skoncilo; "" = jiny krok
    # (ap-log-events.md kap. 4).
    "audit_device_add_expiry": ["", "deadline", "replaced", "link_closed"],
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
        ("control_connecting", "INFO", "ap.transport", [("relay", "text"), ("attempt", "integer")],
         "začíná pokus o řídicí spojení (`relay` = `host:port`)"),
        ("control_connected", "INFO", "ap.transport", [("relay", "text"), ("attempt", "integer"), ("proxy", "text")],
         "WebSocket řídicího spojení je otevřený (`proxy` = `host:port` použité proxy, `none` = napřímo)"),
        ("control_connect_failed", "WARNING", "ap.transport",
         [("relay", "text"), ("attempt", "integer"), ("reason", "enum:connect_failure")],
         "pokus o řídicí spojení selhal"),
        ("control_retry_scheduled", "INFO", "ap.transport", [("attempt", "integer"), ("delay_seconds", "integer")],
         "naplánován další pokus; `delay_seconds` je základ 1, 2, 4 … 30 bez náhodné odchylky"),
        ("control_disconnected", "WARNING", "ap.transport", [("relay", "text"), ("reason", "enum:close_reason")],
         "řídicí spojení skončilo"),
        ("leg_connecting", "INFO", "ap.transport", SESSION + [("leg_node", "text")], "otevírá se datová noha"),
        ("leg_connected", "INFO", "ap.transport", SESSION + [("leg_node", "text")],
         "noha je otevřená a `session_token` odeslán"),
        ("leg_connect_failed", "WARNING", "ap.transport",
         SESSION + [("leg_node", "text"), ("reason", "enum:connect_failure")], "nohu se nepodařilo otevřít"),
        ("leg_closed", "INFO", "ap.transport", SESSION + [("reason", "enum:close_reason")], "noha skončila"),
        ("direct_path_used", "INFO", "ap.transport", SESSION + [("address", "text")],
         "relace jde přímou cestou (`address` = `direct <adresa>:<port>` protějšku)"),
        ("direct_path_not_used", "INFO", "ap.transport",
         SESSION + [("reason", "enum:direct_reason"), ("detail", "text")],
         "relace jde přes relay a `reason` říká proč: `off` (přímá cesta vypnutá), `recent_failure` (nedávný neúspěch s tímto zařízením), `busy` (jiný pokus běží), `helper_refused` / `helper_not_opened` (pomocná relace `direct` se neotevřela), `no_answer` / `no_address` (protějšek neodpověděl nebo nenabídl adresu), `no_path` (žádný průzkum nedostal odpověď), `internal`, `cancelled`; u volaného `not_offered` (volající přímou cestu nenabídl) a `relay_first` (první data přišla po relay); `detail` = krátká anglická věta s čísly"),
    ]),
    ("Obaly (L2)", "Klient. `role` je role v handshaku ap obalu (`init` = volající).", [
        ("relay_handshake_started", "INFO", "ap.secure", [("service_key_fingerprint", "fingerprint")],
         "odeslána první zpráva obalu relay"),
        ("relay_handshake_completed", "INFO", "ap.secure",
         [("service_key_fingerprint", "fingerprint"), ("device_id", "id32")],
         "obal relay stojí, ověřovací rámec odeslán"),
        ("relay_handshake_failed", "ERROR", "ap.secure",
         [("service_key_fingerprint", "fingerprint"), ("reason", "enum:handshake_failure")],
         "obal relay selhal"),
        ("e2e_handshake_started", "INFO", "ap.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32")],
         "začíná handshake ap obalu (`peer_device_id` = očekávaný protějšek)"),
        ("e2e_handshake_completed", "INFO", "ap.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32"), ("protocol_version", "integer")],
         "protějšek je ověřený (podpis, id, verze, seznam zařízení)"),
        ("e2e_handshake_failed", "WARNING", "ap.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32"),
                    ("reason", "enum:handshake_failure")],
         "ap obal selhal, spojení se zavírá bez odpovědi"),
        ("e2e_closed", "INFO", "ap.secure",
         SESSION + [("role", "enum:handshake_role"), ("peer_device_id", "id32"), ("reason", "enum:close_reason"),
                    ("clean", "boolean")],
         "ověřený ap obal skončil; `clean` = řádné zavření zavíracím rámcem (`local` = poslala ho tato strana, `peer` = protějšek), jinak utnutí nebo chyba (`peer` / `network` / `protocol_error` = konec transportu bez zavíracího rámce, `decrypt_failed`)"),
    ]),
    ("Identita a seznam zařízení (L4)", "Klient. `list_hash` = SHA-256 nad `list_bytes`; neznámá hodnota je `0` nebo `\"\"`.", [
        ("device_identity_created", "INFO", "ap.identity", [("device_id", "id32"), ("device_class", "enum:device_class")],
         "po instalaci vznikla identita zařízení"),
        ("user_key_created", "INFO", "ap.identity", [("user_key_fingerprint", "fingerprint")],
         "vznikl uživatelský klíč (registrace)"),
        ("user_key_stored", "INFO", "ap.identity", [("user_key_fingerprint", "fingerprint")],
         "uživatelský klíč je zamčený dohodovým klíčem čipu a uložený (`ap.user_key.wrapped`)"),
        ("device_list_signed", "INFO", "ap.identity",
         [("version", "integer"), ("list_hash", "fingerprint"), ("device_count", "integer")],
         "zařízení podepsalo novou verzi seznamu"),
        ("device_list_accepted", "INFO", "ap.identity",
         [("source", "enum:list_source"), ("version", "integer"), ("list_hash", "fingerprint"),
          ("device_count", "integer")],
         "přijat a uložen novější seznam"),
        ("device_list_unchanged", "DEBUG", "ap.identity",
         [("source", "enum:list_source"), ("version", "integer"), ("list_hash", "fingerprint")],
         "přišel seznam shodný s uloženým"),
        ("device_list_rejected", "WARNING", "ap.identity",
         [("source", "enum:list_source"), ("version", "integer"), ("list_hash", "fingerprint"),
          ("reason", "enum:list_rejection")],
         "seznam odmítnut; nic se nemění"),
        ("device_list_state_exchanged", "INFO", "ap.identity",
         SESSION + [("own_version", "integer"), ("peer_version", "integer"), ("action", "enum:list_action")],
         "výměna stavu seznamu uvnitř ap obalu"),
    ]),
    ("Řídicí zprávy: hello (L5)", "Klient.", [
        ("hello_completed", "INFO", "ap.service",
         [("realm", "text"), ("device_state", "enum:device_state"), ("user_id", "text"),
          ("protocol_version", "integer"), ("pending_kind", "enum:pending_kind"),
          ("pending_state", "enum:pending_state")],
         "relay odpověděl na `hello`"),
        ("hello_failed", "ERROR", "ap.service", [("realm", "text"), ("error_code", "enum:error_code")],
         "`hello` skončilo chybou"),
        ("registration_lost", "WARNING", "ap.service", [("realm", "text"), ("user_id", "text")],
         "zařízení je místně registrované, ale relay hlásí `unregistered` (účet byl založen znovu)"),
        ("control_message_rejected", "WARNING", "ap.service", [("reason", "enum:message_rejection")],
         "přijatá řídicí zpráva je chybná; spojení se zavírá"),
        ("devices_status_received", "DEBUG", "ap.service", [("device_count", "integer"), ("online_count", "integer")],
         "přišel `devices_status`"),
    ]),
    ("Registrace (R1, včetně resetu účtu)", "Klient. Reset účtu klient od registrace nerozliší; pozná ho jen relay (audit `account_reset`) a staré zařízení (`registration_lost`).", [
        ("registration_started", "INFO", "ap.service", [("realm", "text"), ("email_hint", "text")],
         "odesláno `register`"),
        ("registration_created", "INFO", "ap.service", REGISTRATION + [("expires_at", "seconds")],
         "relay registraci založil a poslal e-mail"),
        ("registration_email_confirmed", "INFO", "ap.service", REGISTRATION + [("expires_at", "seconds")],
         "e-mail potvrzen na stránce; běží 5 minut na kód"),
        ("registration_code_submitted", "INFO", "ap.service", REGISTRATION, "odesláno `register_confirm`"),
        ("registration_code_accepted", "INFO", "ap.service", REGISTRATION + [("user_id", "text")],
         "kód z telefonu přijat"),
        ("registration_completed", "INFO", "ap.service",
         REGISTRATION + [("user_id", "text"), ("user_key_fingerprint", "fingerprint"),
                         ("device_list_version", "integer")],
         "`account_init` přijat, účet je aktivní"),
        ("registration_failed", "WARNING", "ap.service",
         REGISTRATION + [("step", "enum:registration_step"), ("error_code", "enum:error_code"),
                         ("retry_after", "integer")],
         "krok registrace skončil chybou (`registration_id` u kroku `register` prázdné; `retry_after` 0, když ho chyba nenese)"),
        ("registration_expired", "WARNING", "ap.service", REGISTRATION, "přišlo `register_expired`"),
        ("registration_cancelled", "INFO", "ap.service", REGISTRATION, "uživatel registraci zrušil"),
    ]),
    ("Přidání zařízení – nové zařízení (R2)", "Klient na novém zařízení.", [
        ("device_add_started", "INFO", "ap.service", [("realm", "text"), ("email_hint", "text")],
         "odesláno `device_add_request`"),
        ("device_add_created", "INFO", "ap.service", PAIRING + [("expires_at", "seconds")], "relay párování založil"),
        ("device_add_code_submitted", "INFO", "ap.service", PAIRING, "odesláno `device_add_confirm`"),
        ("device_add_code_accepted", "INFO", "ap.service", PAIRING + [("user_key_fingerprint", "fingerprint")],
         "kód z telefonu přijat; z klíče účtu je spočítaný párovací kód"),
        ("device_add_confirmed", "INFO", "ap.service", PAIRING + [("user_key_fingerprint", "fingerprint")],
         "uživatel potvrdil párovací kód na tomto zařízení"),
        ("device_add_result_received", "INFO", "ap.service", PAIRING + [("outcome", "enum:device_add_outcome")],
         "přišlo `device_add_result`"),
        ("device_add_completed", "INFO", "ap.service",
         PAIRING + [("user_id", "text"), ("device_list_version", "integer")],
         "seznam a uživatelský klíč jsou ověřené a uložené"),
        ("device_add_discarded", "ERROR", "ap.service", PAIRING + [("reason", "enum:device_add_discard")],
         "výsledek přidání zahozen (R2)"),
        ("device_add_failed", "WARNING", "ap.service",
         PAIRING + [("step", "enum:device_add_step"), ("error_code", "enum:error_code"),
                    ("retry_after", "integer")],
         "krok přidání skončil chybou (`pairing_id` u kroku `request` prázdné)"),
    ]),
    ("Přidání zařízení – schvalující počítač (R2)", "Klient na počítači účtu.", [
        ("device_add_pending_received", "INFO", "ap.service",
         PAIRING + [("new_device_id", "id32"), ("device_class", "enum:device_class"),
                    ("client_address", "text")],
         "přišlo `device_add_pending`"),
        ("device_add_approved", "INFO", "ap.service",
         PAIRING + [("new_device_id", "id32"), ("replaced_device_id", "id32"),
                    ("device_list_version", "integer")],
         "uživatel potvrdil kód; odesláno `device_add_approve` (`replaced_device_id` prázdné, když se nic nenahrazuje)"),
        ("device_add_rejected", "WARNING", "ap.service",
         PAIRING + [("new_device_id", "id32"), ("reason", "enum:device_add_rejection")],
         "odesláno `device_add_reject`"),
        ("device_add_approve_failed", "WARNING", "ap.service", PAIRING + [("error_code", "enum:error_code")],
         "relay `device_add_approve` nebo `device_add_reject` odmítl"),
        ("device_add_resolved_received", "INFO", "ap.service",
         PAIRING + [("outcome", "enum:device_add_outcome"), ("resolved_by_device_id", "id32")],
         "o přidání rozhodl jiný počítač"),
    ]),
    ("Spojení (R4)", "Klient; `connect_*` na volajícím, `incoming_session_*` na cíli.", [
        ("connect_requested", "INFO", "ap.service", [("target_device_id", "id32"), ("application", "text")],
         "odesláno `connect`"),
        ("connect_accepted", "INFO", "ap.service",
         SESSION + [("target_device_id", "id32"), ("leg_node", "text")], "relay vydal token nohy"),
        ("connect_failed", "WARNING", "ap.service",
         [("target_device_id", "id32"), ("error_code", "enum:error_code"), ("retry_after", "integer")],
         "`connect` skončilo chybou"),
        ("incoming_session_received", "INFO", "ap.service",
         SESSION + [("from_device_id", "id32"), ("application", "text"), ("leg_node", "text")],
         "přišlo `incoming_session`"),
        ("incoming_session_refused", "WARNING", "ap.service",
         SESSION + [("from_device_id", "id32"), ("reason", "enum:session_refusal")],
         "cíl nohu neotevře"),
    ]),
    ("Relay – provozní log", "Jen to, co nastane dřív, než je znám realm (část S).", [
        ("relay_started", "INFO", "ap.relay", [("node", "text"), ("relay_version", "text")], "uzel běží"),
        ("compat_requested", "INFO", "ap.relay",
         [("node", "text"), ("client_address", "text"), ("client_version", "text"), ("compatible", "boolean")],
         "dotaz `compat`"),
        ("realms_requested", "INFO", "ap.relay", [("node", "text"), ("client_address", "text")], "dotaz `realms`"),
        ("request_throttled", "WARNING", "ap.relay",
         [("node", "text"), ("client_address", "text"), ("limit", "enum:throttle_limit")],
         "zasáhl limit dřív, než je znám realm (`compat`, `realms`); je-li realm znám, jde omezení do auditu (pole `limit` událostí `register` a `device_add`)"),
        ("proxy_header_rejected", "ERROR", "ap.relay", [("node", "text")],
         "požadavek bez platné tajné hlavičky od proxy (nginx)"),
        ("relay_handshake_rejected", "WARNING", "ap.relay",
         [("node", "text"), ("client_address", "text"), ("reason", "enum:handshake_failure")],
         "handshake obalu relay selhal"),
        ("hello_rejected", "WARNING", "ap.relay",
         [("node", "text"), ("client_address", "text"), ("device_id", "id32"), ("error_code", "enum:error_code")],
         "`hello` odmítnuto dřív, než je znám realm"),
        ("leg_rejected", "WARNING", "ap.relay",
         [("node", "text"), ("client_address", "text"), ("reason", "enum:close_reason")],
         "datová noha odmítnuta (`token_invalid`, `pair_timeout`)"),
    ]),
    ("Relay – auditní stopa realmu", "Společná pole v tomto pořadí: `realm`, `node`, `device_id`, `user_id`, `client_address`, `outcome`; pak pole události. Neznámé `device_id` nebo `user_id` je `\"\"`. Události správce (`admin_created`, `admin_login`, `admin_logout`, `write`) mají `realm` = jméno realmu konzole, `user_id` = účet správce a `device_id` prázdné. Pole `limit` je vyplněné jen u výsledku `throttled` (který limit nebo blokace zasáhla), jinak `\"\"`.", [
        ("connect", "INFO", "ap.audit",
         AUDIT + [("device_state", "enum:device_state"), ("ap_version", "text"), ("os_version", "text")],
         "`hello` vyřízeno"),
        ("disconnect", "INFO", "ap.audit", AUDIT + [("reason", "enum:close_reason")], "řídicí spojení skončilo"),
        ("register", "INFO", "ap.audit",
         AUDIT + [("registration_id", "id16"), ("step", "enum:audit_register_step"), ("email_hint", "text"),
                  ("limit", "enum:audit_limit")],
         "krok registrace"),
        ("account_created", "INFO", "ap.audit", AUDIT + [("registration_id", "id16")], "účet je aktivní (nový)"),
        ("account_reset", "WARNING", "ap.audit", AUDIT + [("registration_id", "id16")],
         "účet založen znovu pod stejným e-mailem; starý registr smazán"),
        ("device_add", "INFO", "ap.audit",
         AUDIT + [("pairing_id", "id16"), ("step", "enum:audit_device_add_step"), ("email_hint", "text"),
                  ("limit", "enum:audit_limit"), ("reason", "enum:audit_device_add_expiry")],
         "krok přidání zařízení"),
        ("device_added", "INFO", "ap.audit",
         AUDIT + [("pairing_id", "id16"), ("new_device_id", "id32"), ("replaced_device_id", "id32"),
                  ("device_list_version", "integer")],
         "zařízení přidáno do účtu"),
        ("device_list_stored", "INFO", "ap.audit",
         AUDIT + [("version", "integer"), ("list_hash", "fingerprint")], "relay převzal novější seznam"),
        ("device_list_refused", "WARNING", "ap.audit",
         AUDIT + [("version", "integer"), ("list_hash", "fingerprint"), ("reason", "enum:list_rejection")],
         "relay seznam odmítl"),
        ("session_open", "INFO", "ap.audit",
         AUDIT + [("session_id", "id16"), ("target_device_id", "id32"), ("application", "text")],
         "`connect` vyřízeno"),
        ("session_close", "INFO", "ap.audit",
         AUDIT + [("session_id", "id16"), ("reason", "enum:close_reason"), ("bytes_to_target", "integer"),
                  ("bytes_to_caller", "integer")],
         "datové nohy skončily; `bytes_to_target` a `bytes_to_caller` jsou bajty přenesené datovou nohou k cíli a k volajícímu; `reason` je i `pair_timeout` (druhá noha nepřišla do 30 s)"),
        ("email_failed", "WARNING", "ap.audit", AUDIT + [("email_kind", "enum:email_kind"), ("email_hint", "text")],
         "e-mail se nepodařilo odeslat (u registrace dostane zařízení `unavailable` s `retry_after`)"),
        ("admin_created", "INFO", "ap.audit", AUDIT, "účet správce založen z příkazové řádky relay"),
        ("admin_login", "INFO", "ap.audit", AUDIT, "přihlášení správce do konzole"),
        ("admin_logout", "INFO", "ap.audit", AUDIT, "odhlášení správce"),
        ("write", "INFO", "ap.audit",
         AUDIT + [("target_realm", "text"), ("setting", "enum:write_setting"), ("value", "text")],
         "změna nastavení realmu správcem: `target_realm` = měněný realm, `setting` = položka, `value` = nová hodnota"),
    ]),
]

# Verze 2 ridicich zprav (doplneno na konec katalogu, puvodni udalosti si drzi poradi).
SECTIONS += [
    ("Párování se závazkem (verze 2)", "Klient. B = nové zařízení, A = schvalující zařízení. Párovací kód (SAS) ani nonce se nikdy nelogují.", [
        ("pairing_challenge_sent", "INFO", "ap.service", PAIRING + [("new_device_id", "id32")],
         "A otevřelo žádost a poslalo `device_add_challenge` (relay žádost váže na A)"),
        ("pairing_challenge_received", "INFO", "ap.service", PAIRING,
         "B dostalo `device_add_challenged` a odhalilo nonce (`device_add_reveal`)"),
        ("pairing_sas_ready", "INFO", "ap.service", PAIRING,
         "obě nonce jsou známá, závazek sedí a krátký kód je spočítaný (kód se nezapisuje)"),
        ("pairing_commit_mismatch", "ERROR", "ap.service", PAIRING + [("new_device_id", "id32")],
         "odhalené nonce nesedí se závazkem z žádosti; žádost se zamítá (možný podvrh relay)"),
        ("pairing_qr_checked", "INFO", "ap.service", PAIRING + [("outcome", "enum:pairing_qr_outcome")],
         "A ověřilo naskenovaný QR proti žádosti (`mismatch` = klíče se liší, možný podvrh relay)"),
        ("device_add_claimed_received", "INFO", "ap.service", PAIRING + [("claimed_by_device_id", "id32")],
         "žádost otevřelo jiné zařízení účtu"),
    ]),
    ("Offline schránka a push (verze 2)", "Klient. Token push a obsah boxů se nikdy nelogují; `from_device_id` je tvrzení relay.", [
        ("push_registered", "INFO", "ap.service", [("platform", "enum:push_platform"), ("request_id", "integer")], "relay přijal token push"),
        ("push_unregistered", "INFO", "ap.service", [("request_id", "integer")], "relay token push zapomněl"),
        ("mailbox_put_accepted", "INFO", "ap.service",
         [("item_id", "id16"), ("target_device_id", "id32"), ("size", "integer"), ("request_id", "integer")],
         "relay uložil box do schránky cílového zařízení"),
        ("mailbox_fetched", "INFO", "ap.service", [("count", "integer"), ("more", "boolean"), ("request_id", "integer")],
         "relay vydal položky schránky tohoto zařízení"),
        ("mailbox_acked", "INFO", "ap.service", [("count", "integer"), ("request_id", "integer")], "relay potvrzené položky smazal"),
        ("mailbox_available_received", "INFO", "ap.service", [("pending_items", "integer")],
         "přišlo `mailbox_available`"),
        ("mailbox_failed", "WARNING", "ap.service",
         [("operation", "enum:mailbox_operation"), ("error_code", "enum:error_code"), ("retry_after", "integer"),
          ("request_id", "integer")],
         "operace schránky nebo push skončila chybou (`mailbox_full` = plná schránka cíle; `request_id` = číslo požadavku spojení, korelace s výsledkem)"),
    ]),
    ("Relay – audit schránky a push (verze 2)", "Společná pole jako v auditní stopě realmu. `push_wake` a `mailbox_expired` píše relay sám (koder `ap_events`); `device_id` je u nich cílové zařízení.", [
        ("push_register", "INFO", "ap.audit", AUDIT + [("platform", "enum:push_platform")],
         "`push_register` vyřízeno (token se nezapisuje)"),
        ("push_unregister", "INFO", "ap.audit", AUDIT, "`push_unregister` vyřízeno"),
        ("push_wake", "INFO", "ap.audit", AUDIT + [("platform", "enum:push_platform"), ("reason", "enum:push_wake_reason")],
         "relay poslal zařízení bez řídicího spojení buzení přes push (bez obsahu)"),
        ("mailbox_put", "INFO", "ap.audit",
         AUDIT + [("item_id", "id16"), ("target_device_id", "id32"), ("size", "integer")],
         "`mailbox_put` vyřízeno (`outcome` `mailbox_full` = cíl má plnou schránku)"),
        ("mailbox_fetch", "INFO", "ap.audit", AUDIT + [("count", "integer"), ("more", "boolean")],
         "`mailbox_fetch` vyřízeno"),
        ("mailbox_ack", "INFO", "ap.audit", AUDIT + [("count", "integer")], "`mailbox_ack` vyřízeno"),
        ("mailbox_expired", "INFO", "ap.audit", AUDIT + [("count", "integer")],
         "relay smazal položky schránky po uplynutí `expires_at`"),
    ]),
]
# Obrana schvalujiciho zarizeni proti relay (revize gate 0, GD1; doplneno na konec, poradi zustava).
SECTIONS += [
    ("Párování se závazkem – obrana proti relay (verze 2)", "Klient, schvalující zařízení A. Relay není důvěryhodný: zprávy, které by přepsaly stav žádosti, se ignorují nebo vedou k zamítnutí.", [
        ("device_add_pending_ignored", "WARNING", "ap.service",
         PAIRING + [("new_device_id", "id32"), ("reason", "enum:device_add_pending_ignore")],
         "`device_add_pending` se nepřijalo: `duplicate` = znovu tatáž žádost (stejné klíče a závazek), "
         "`finished` = žádost už skončila, `limit` = zařízení si pamatuje 256 žádostí spojení"),
        ("pairing_sas_confirmed", "INFO", "ap.service", PAIRING,
         "uživatel na A potvrdil shodu krátkého kódu (`confirmPairingSas`; kód se nezapisuje)"),
        ("device_add_claimed_ignored", "WARNING", "ap.service", PAIRING + [("claimed_by_device_id", "id32")],
         "`device_add_claimed` k žádosti, kterou otevřelo toto zařízení, se ignoruje (relay ji nesmí zablokovat)"),
    ]),
]
# Verze 3 ridicich zprav (doplneno na konec, poradi zustava).
SECTIONS += [
    ("Pozvánky a kontakty (verze 3)", "Klient. Box výsledku pozvánky ani `user_id` kontaktu z `contact_account_reset` (neověřené tvrzení relay) se nelogují – log profilu nesmí nést seznam kontaktů.", [
        ("contact_account_reset_received", "INFO", "ap.service", [],
         "přišlo `contact_account_reset` (účet kontaktu byl obnoven; jen tvrzení relay)"),
    ]),
]


LEVELS = ["DEBUG", "INFO", "WARNING", "ERROR"]
CHANNELS = ["ap.transport", "ap.secure", "ap.identity", "ap.service",
            "ap.relay", "ap.audit"]


def events():
    """Vsechny udalosti katalogu jako seznam slovniku."""
    result = []
    for _, _, rows in SECTIONS:
        for name, level, channel, fields, _ in rows:
            result.append({"event": name, "level": level, "channel": channel,
                           "fields": [{"name": field, "type": kind} for field, kind in fields]})
    return result


def markdown_tables():
    """Tabulky udalosti pro ap-log-events.md (mezi znackami BEGIN/END)."""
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

# Doplneno pozdeji (jen na konec katalogu: hodnoty EventId = poradi a nesmi se posunout).
SECTIONS += [
    ("Přidání zařízení – opožděné odpovědi relay", "Klient, nové zařízení. Odpověď, která už nepatří probíhajícímu přidání, se zahodí a nehlásí se aplikaci.", [
        ("device_add_reply_ignored", "WARNING", "ap.service", PAIRING + [("reason", "enum:device_add_reply_ignore")],
         "odpověď relay na `device_add_confirm` se ignoruje: `other_pairing` = patří jinému párování než "
         "probíhajícímu, `wrong_step` = přišla mimo krok odeslaného kódu (např. po `discardDeviceAdd`); "
         "`pairing_id` = id z požadavku. `stale_request` = odpověď na starší `device_add_request`, kterou "
         "`discardDeviceAdd` zahodil a nahradila ji nová žádost (`pairing_id` z odpovědi, u chyby nuly)"),
    ]),
]

# Verze 4 ridicich zprav: pridani zarizeni vazane na ucet (jen na konec katalogu).
SECTIONS += [
    ("Přidání zařízení vázané na účet (verze 4)", "Klient. B = nové zařízení, A = schvalující zařízení. Účet (realm, user_id) ani podpisy se nelogují.", [
        ("device_add_account_sent", "INFO", "ap.service", PAIRING + [("new_device_id", "id32")],
         "A po ověření krátkého kódu poslalo účet zapečetěný pro B (`device_add_account`)"),
        ("device_add_key_signed", "INFO", "ap.service", PAIRING,
         "B ověřilo podpis účtu uživatelským klíčem z SAS a podepsalo dohodový klíč pro účet (`device_add_signed`)"),
        ("device_add_signature_received", "INFO", "ap.service", PAIRING + [("new_device_id", "id32")],
         "A ověřilo podpis dohodového klíče B pro vlastní účet; schválení může pokračovat"),
    ]),
]

# Podezreni na podvrh pri pridani zarizeni verze 4 (jen na konec katalogu).
SECTIONS += [
    ("Podezření na podvrh při přidání zařízení (verze 4)", "Klient A. Podpis ani účet se nelogují.", [
        ("device_add_signature_forged", "ERROR", "ap.service", PAIRING + [("new_device_id", "id32")],
         "podpis dohodového klíče B v `device_add_signature` neplatí pro účet A, ač ho relay měl ověřit; "
         "žádost se zamítá (možný podvrh relay, ne běžná chyba zařízení B)"),
    ]),
]
