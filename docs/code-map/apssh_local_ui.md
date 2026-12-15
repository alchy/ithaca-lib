# Mapa kódu – ithaca-lib: `apssh_local_ui`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_include_ithaca_apssh_local_ui_http_server_h["<b>http_server.h</b><br/>HttpRequest<br/>header()<br/>HttpLimits<br/>HttpRequestParser<br/>feed()<br/>take()<br/>next()<br/>fail()<br/>… +14"]:::c18
        n_include_ithaca_apssh_local_ui_local_service_h["<b>local_service.h</b><br/>LocalService<br/>Options<br/>open()<br/>setOnChange()<br/>start()<br/>close()<br/>setAccessPassword()<br/>accessPasswordMatches()<br/>… +5"]:::c18
        n_include_ithaca_apssh_local_ui_local_ui_h["<b>local_ui.h</b><br/>Asset<br/>findAsset()<br/>bearerMatches()<br/>LocalUi<br/>Options<br/>start()<br/>port()<br/>token()<br/>… +4"]:::c18
        n_include_ithaca_apssh_local_ui_ui_backend_h["<b>ui_backend.h</b><br/>UiBackend<br/>Reply<br/>snapshot()<br/>action()<br/>setOnChange()<br/>errorBody()"]:::c18
        n_src_apssh_local_ui_http_server_cpp["<b>http_server.cpp</b><br/>tokenChar()<br/>trimmed()<br/>remainingMs()<br/>singleHeader()<br/>HttpRequest::header()<br/>HttpRequestParser::fail()<br/>HttpRequestParser::feed()<br/>parse()<br/>… +22"]:::c18
        n_src_apssh_local_ui_local_service_cpp["<b>local_service.cpp</b><br/>relayErrorText()<br/>libraryLead()<br/>libraryText()<br/>Problem<br/>problem()<br/>libraryProblem()<br/>problemBody()<br/>dumpJson()<br/>… +69"]:::c18
        n_src_apssh_local_ui_local_ui_cpp["<b>local_ui.cpp</b><br/>securityHeaders()<br/>lowered()<br/>out()<br/>trimmed()<br/>jsonResponse()<br/>errorText()<br/>refuse()<br/>actionName()<br/>… +18"]:::c18
        n_src_apssh_local_ui_static_app_js["<b>app.js</b><br/>has_text()<br/>t()<br/>locale()<br/>apply_language()<br/>stored_language()<br/>init_language()<br/>follow_profile_language()<br/>choose_language()<br/>… +89"]:::c18
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["remote_access.h"]:::c3
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c6
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_common_h["common.h"]:::c10
        n_include_ithaca_apssh_control_messages_h["messages.h"]:::c10
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c12
        n_include_ithaca_apssh_device_punch_h["punch.h"]:::c12
        n_include_ithaca_apssh_device_route_share_h["route_share.h"]:::c12
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c16
    end
    subgraph n_sg_apssh_local_ui_tests["apssh_local_ui-tests"]
        n_tests_apssh_local_ui_test_http_server_cpp["test_http_server.cpp"]:::c19
        n_tests_apssh_local_ui_test_local_ui_cpp["test_local_ui.cpp"]:::c19
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c22
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c37
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_random_h["random.h"]:::c39
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c39
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_main_cpp["main.cpp"]:::c41
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_route_h["route.h"]:::c54
        n_include_ithaca_net_socket_h["socket.h"]:::c54
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_test_password_verifier_h["test_password_verifier.h"]:::c59
    end
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_local_ui_local_service_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_local_ui_local_ui_h
    n_include_ithaca_apssh_local_ui_http_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_local_ui_local_service_h --> n_include_ithaca_apssh_device_device_h
    n_include_ithaca_apssh_local_ui_local_service_h --> n_include_ithaca_apssh_local_ui_ui_backend_h
    n_include_ithaca_apssh_local_ui_local_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_local_ui_local_ui_h --> n_include_ithaca_apssh_local_ui_http_server_h
    n_include_ithaca_apssh_local_ui_local_ui_h --> n_include_ithaca_apssh_local_ui_local_service_h
    n_include_ithaca_apssh_local_ui_local_ui_h --> n_include_ithaca_apssh_local_ui_ui_backend_h
    n_include_ithaca_apssh_local_ui_local_ui_h --> n_include_ithaca_core_result_h
    n_src_apssh_local_ui_http_server_cpp --> n_include_ithaca_apssh_local_ui_http_server_h
    n_src_apssh_local_ui_http_server_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_local_ui_http_server_cpp --> n_include_ithaca_net_socket_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_access_remote_access_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_control_common_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_control_messages_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_device_punch_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_device_route_share_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_local_ui_local_service_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_net_route_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_src_apssh_local_ui_local_ui_cpp --> n_include_ithaca_apssh_local_ui_local_ui_h
    n_src_apssh_local_ui_local_ui_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_local_ui_local_ui_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_apssh_local_ui_test_http_server_cpp --> n_include_ithaca_apssh_local_ui_http_server_h
    n_tests_apssh_local_ui_test_local_ui_cpp --> n_include_ithaca_apssh_local_ui_local_service_h
    n_tests_apssh_local_ui_test_local_ui_cpp --> n_include_ithaca_apssh_local_ui_local_ui_h
    classDef c0 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c1 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c2 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c3 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c4 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c5 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c6 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c7 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c8 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c9 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c10 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c11 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c12 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c13 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c14 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c15 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c16 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c17 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c18 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c19 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c20 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c21 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c22 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c23 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c24 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c25 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c26 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c27 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c28 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c29 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c30 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c31 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c32 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c33 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c34 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c35 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c36 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c37 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c38 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c39 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c40 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c41 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c42 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c43 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c44 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c45 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c46 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c47 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c48 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c49 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c50 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c51 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c52 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c53 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c54 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c55 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c56 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c57 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c58 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c59 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c60 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c61 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c62 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c63 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c64 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c65 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c66 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c67 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c68 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c69 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c70 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c71 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c72 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c73 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c74 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c75 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c76 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c77 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c78 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c79 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c80 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c81 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c82 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c83 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/apssh/local_ui/http_server.h` | Maly server HTTP/1.1 jen pro smycku 127.0.0.1: prisny rozbor pozadavku s mezemi (HttpRequestParser, bez I/O), odpovedi, proud udalosti (EventStream) a vlakno na spojeni (HttpServer). | core | any | `HttpRequest`, `header()`, `HttpLimits`, `HttpRequestParser`, `feed()`, `take()`, `next()`, `fail()`, `parse()`, `parseHead()`, `EventStream`, `push()`, `close()`, `closed()`, `HttpResponse`, `httpStatusText()`, `HttpServer`, `Options`, `start()`, `port()`, `stop()`, `HttpServer()` |
| `include/ithaca/apssh/local_ui/local_service.h` | Sluzba mistniho rozhrani nad fasadou Device: snimek stavu jako JSON, akce rozhrani (registrace, pridani zarizeni, zkouska spojeni, prichozi relace, prikaz na jinem zarizeni), cerpadlo udalosti a mez 30 s prichozich zadosti. | core, apssh_device | any | `LocalService`, `Options`, `open()`, `setOnChange()`, `start()`, `close()`, `setAccessPassword()`, `accessPasswordMatches()`, `accessAvailable()`, `snapshot()`, `action()`, `errorBody()`, `LocalService()` |
| `include/ithaca/apssh/local_ui/local_ui.h` | Webove rozhrani `apssh gui`: server HTTP na 127.0.0.1 nad LocalService - stranka vlozena do programu, JSON API, proud udalosti a ochrana (token sezeni, Host, Origin, Sec-Fetch-Site, hlavicky bezpecnosti). | core | any | `Asset`, `findAsset()`, `bearerMatches()`, `LocalUi`, `Options`, `start()`, `port()`, `token()`, `url()`, `stop()`, `handle()`, `LocalUi()` |
| `include/ithaca/apssh/local_ui/ui_backend.h` | Rozhrani sluzby za webovym rozhranim (LocalUi): snimek stavu jako JSON, akce a odber zmen - plni ho LocalService (apssh gui) i jine aplikace nad knihovnou. | – | any | `UiBackend`, `Reply`, `snapshot()`, `action()`, `setOnChange()`, `errorBody()` |
| `src/apssh/local_ui/http_server.cpp` | Implementace maleho serveru HTTP/1.1 pro smycku: rozbor pozadavku s mezemi, vlakno prijimani, vlakno na spojeni, odpovedi a proud udalosti. | crypto, net | any | `tokenChar()`, `trimmed()`, `remainingMs()`, `singleHeader()`, `HttpRequest::header()`, `HttpRequestParser::fail()`, `HttpRequestParser::feed()`, `parse()`, `HttpRequestParser::next()`, `HttpRequestParser::parse()`, `HttpRequestParser::parseHead()`, `HttpRequestParser::take()`, `EventStream::push()`, `EventStream::close()`, `EventStream::closed()`, `lock()`, `httpStatusText()`, `HttpServer`, `Connection`, `errorResponse()`, `headOf()`, `writeAll()`, `finish()`, `sendAndClose()`, `serveStream()`, `serve()`, `reap()`, `acceptLoop()`, `HttpServer::start()`, `HttpServer::stop()` |
| `src/apssh/local_ui/local_service.cpp` | Implementace sluzby mistniho rozhrani: cerpadlo udalosti fasady, snimek stavu jako JSON, akce s kontrolou vstupu, zkouska spojeni (ozvena + rychlost), ozvena prijatych relaci, prikaz na jinem zarizeni. | crypto, apssh_codec, apssh_secure, apssh_identity, apssh_control, apssh_access, osauth, apssh_device, net | any | `relayErrorText()`, `libraryLead()`, `libraryText()`, `Problem`, `problem()`, `libraryProblem()`, `problemBody()`, `dumpJson()`, `putCode()`, `linkPhaseName()`, `closeReasonText()`, `control::closeReasonName()`, `deviceInfoJson()`, `statusJson()`, `deviceJson()`, `requestJson()`, `eventFields()`, `unixSeconds()`, `clockPrefix()`, `wipe()`, `codePoints()`, `trimmedText()`, `clipOutput()`, `raw()`, `hexField()`, `ExecReason`, `execReason()`, `LocalService`, `Worker`, `Traffic`, `changed()`, `note()`, `fail()`, `call()`, `spawn()`, `clearFlow()`, `clearFailure()`, `pumpEvents()`, `sampleTraffic()`, `onEvent()`, `serveAccess()`, `expireIncoming()`, `accessSnapshot()`, `snapshot()`, `connect()`, `disconnect()`, `applySettings()`, `acceptIncoming()`, `runEcho()`, `testUpdate()`, `receiveExactly()`, `runTest()`, `startTest()`, `needAccess()`, `setAllowExec()`, `setAccessPassword()`, `revokeAccess()`, `remoteUpdate()`, `execCommand()`, `endAccess()`, `reply()`, `textField()`, `invalidField()`, `codeField()`, `action()`, `simple()`, `execAction()`, `LocalService::setAccessPassword()`, `LocalService::accessPasswordMatches()`, `given()`, `LocalService::accessAvailable()`, `LocalService::open()`, `LocalService::setOnChange()`, `lock()`, `LocalService::start()`, `LocalService::close()`, `errorBody()` |
| `src/apssh/local_ui/local_ui.cpp` | Implementace weboveho rozhrani: ochrana pozadavku (Host, Origin, Sec-Fetch-Site, token), smerovani na stranku / snimek / proud / akce, rozesilani snimku do proudu udalosti. | crypto | any | `securityHeaders()`, `lowered()`, `out()`, `trimmed()`, `jsonResponse()`, `errorText()`, `refuse()`, `actionName()`, `tokenText()`, `base64Url()`, `findAsset()`, `bearerMatches()`, `LocalUi`, `asset()`, `notify()`, `runHub()`, `allowedHosts()`, `hostAllowed()`, `originAllowed()`, `handle()`, `login()`, `loggedIn()`, `api()`, `events()`, `LocalUi::start()`, `LocalUi::stop()` |
| `src/apssh/local_ui/static/app.js` | Webove rozhrani programu apssh gui: snimek stavu z proudu udalosti, akce sluzby, preklad textu (en, cs). | – | – | `has_text()`, `t()`, `locale()`, `apply_language()`, `stored_language()`, `init_language()`, `follow_profile_language()`, `choose_language()`, `params_of()`, `library_text()`, `exec_reason_text()`, `relay_text()`, `error_text()`, `message()`, `failure_reason()`, `operation_text()`, `failure_text()`, `outcome_text()`, `test_error_text()`, `failure_info()`, `element()`, `S()`, `login_gate()`, `submit_login()`, `gate()`, `groups()`, `short_id()`, `app_label()`, `class_label()`, `outgoing_sessions()`, `incoming_sessions()`, `role()`, `path_class()`, `path_text()`, `time_text()`, `number()`, `bytes_text()`, `act()`, `show()`, `render_nav()`, `render_header()`, `render_banner()`, `render_requests()`, `open_pairing()`, `render_onboarding()`, `test_line()`, `svg()`, `traffic_of()`, `traffic_chart()`, `render_devices()`, `render_sessions()`, `session_row()`, `render_grants()`, `render_incoming()`, `render_access()`, `render_service()`, `account_phase()`, `open_account()`, `account_button()`, `code_field()`, `render_account()`, `submit_account()`, `open_rename()`, `open_access_password()`, `close_access_password()`, `submit_access_password()`, `exec_labels()`, `open_exec()`, `render_exec_buttons()`, `exec_status()`, `render_exec_status()`, `clipped()`, `show_exec_result()`, `submit_exec()`, `end_exec_access()`, `ask()`, `render_confirm()`, `refresh_dialogs()`, `render()`, `map_public()`, `map_model()`, `map_radii()`, `map_build()`, `map_physics()`, `map_point()`, `map_bend()`, `map_path()`, `map_at()`, `map_colors()`, `map_rates()`, `map_latency()`, `map_rows()`, `map_callouts()`, `map_frame()`, `render_map()`, `wire_map()`, `wire()` |
