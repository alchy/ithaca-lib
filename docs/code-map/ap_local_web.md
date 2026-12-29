# Mapa kódu – ithaca-lib: `ap_local_web`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_local_web["ap_local_web"]
        n_include_ithaca_ap_local_ui_http_server_h["<b>http_server.h</b><br/>HttpRequest<br/>header()<br/>HttpLimits<br/>HttpRequestParser<br/>feed()<br/>take()<br/>next()<br/>fail()<br/>… +14"]:::c18
        n_include_ithaca_ap_local_ui_local_ui_h["<b>local_ui.h</b><br/>Asset<br/>bearerMatches()<br/>writeLauncher()<br/>LocalUi<br/>Options<br/>start()<br/>port()<br/>token()<br/>… +4"]:::c18
        n_include_ithaca_ap_local_ui_ui_backend_h["<b>ui_backend.h</b><br/>UiBackend<br/>Reply<br/>snapshot()<br/>action()<br/>setOnChange()<br/>errorBody()"]:::c18
        n_src_ap_local_ui_http_server_cpp["<b>http_server.cpp</b><br/>tokenChar()<br/>trimmed()<br/>remainingMs()<br/>singleHeader()<br/>HttpRequest::header()<br/>HttpRequestParser::fail()<br/>HttpRequestParser::feed()<br/>parse()<br/>… +22"]:::c18
        n_src_ap_local_ui_local_ui_cpp["<b>local_ui.cpp</b><br/>securityHeaders()<br/>lowered()<br/>out()<br/>trimmed()<br/>jsonResponse()<br/>errorText()<br/>refuse()<br/>actionName()<br/>… +21"]:::c18
    end
    subgraph n_sg_ap_local_ui_tests["ap_local_ui-tests"]
        n_tests_ap_local_ui_test_http_server_cpp["test_http_server.cpp"]:::c17
        n_tests_ap_local_ui_test_local_ui_cpp["test_local_ui.cpp"]:::c17
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_random_h["random.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_private_file_h["private_file.h"]:::c69
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_socket_h["socket.h"]:::c77
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c97
    end
    n_include_ithaca_ap_local_ui_http_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_local_ui_local_ui_h --> n_include_ithaca_ap_local_ui_http_server_h
    n_include_ithaca_ap_local_ui_local_ui_h --> n_include_ithaca_ap_local_ui_ui_backend_h
    n_include_ithaca_ap_local_ui_local_ui_h --> n_include_ithaca_core_result_h
    n_src_ap_local_ui_http_server_cpp --> n_include_ithaca_ap_local_ui_http_server_h
    n_src_ap_local_ui_http_server_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_local_ui_http_server_cpp --> n_include_ithaca_net_socket_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_ap_local_ui_local_ui_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_io_private_file_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_ap_local_ui_test_http_server_cpp --> n_include_ithaca_ap_local_ui_http_server_h
    n_tests_ap_local_ui_test_local_ui_cpp --> n_include_ithaca_ap_local_ui_local_ui_h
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
    classDef c84 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c85 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c86 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c87 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c88 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c89 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c90 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c91 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c92 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c93 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c94 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c95 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c96 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c97 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c98 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c99 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c100 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c101 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c102 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c103 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c104 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c105 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c106 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c107 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/ap/local_ui/http_server.h` | Maly server HTTP/1.1 jen pro smycku 127.0.0.1: prisny rozbor pozadavku s mezemi (HttpRequestParser, bez I/O), odpovedi, proud udalosti (EventStream) a vlakno na spojeni (HttpServer). | core | any | `HttpRequest`, `header()`, `HttpLimits`, `HttpRequestParser`, `feed()`, `take()`, `next()`, `fail()`, `parse()`, `parseHead()`, `EventStream`, `push()`, `close()`, `closed()`, `HttpResponse`, `httpStatusText()`, `HttpServer`, `Options`, `start()`, `port()`, `stop()`, `HttpServer()` |
| `include/ithaca/ap/local_ui/local_ui.h` | Mistni webove rozhrani aplikace: server HTTP na 127.0.0.1 nad UiBackend - stranka vlozena do programu, JSON API, proud udalosti a ochrana (token sezeni, Host, Origin, Sec-Fetch-Site, hlavicky bezpecnosti). | core | any | `Asset`, `bearerMatches()`, `writeLauncher()`, `LocalUi`, `Options`, `start()`, `port()`, `token()`, `url()`, `stop()`, `handle()`, `LocalUi()` |
| `include/ithaca/ap/local_ui/ui_backend.h` | Rozhrani sluzby za webovym rozhranim (LocalUi): snimek stavu jako JSON, akce a odber zmen - plni ho aplikace nad knihovnou. | – | any | `UiBackend`, `Reply`, `snapshot()`, `action()`, `setOnChange()`, `errorBody()` |
| `src/ap/local_ui/http_server.cpp` | Implementace maleho serveru HTTP/1.1 pro smycku: rozbor pozadavku s mezemi, vlakno prijimani, vlakno na spojeni, odpovedi a proud udalosti. | crypto, net | any | `tokenChar()`, `trimmed()`, `remainingMs()`, `singleHeader()`, `HttpRequest::header()`, `HttpRequestParser::fail()`, `HttpRequestParser::feed()`, `parse()`, `HttpRequestParser::next()`, `HttpRequestParser::parse()`, `HttpRequestParser::parseHead()`, `HttpRequestParser::take()`, `EventStream::push()`, `EventStream::close()`, `EventStream::closed()`, `lock()`, `httpStatusText()`, `HttpServer`, `Connection`, `errorResponse()`, `headOf()`, `writeAll()`, `finish()`, `sendAndClose()`, `serveStream()`, `serve()`, `reap()`, `acceptLoop()`, `HttpServer::start()`, `HttpServer::stop()` |
| `src/ap/local_ui/local_ui.cpp` | Implementace weboveho rozhrani: ochrana pozadavku (Host, Origin, Sec-Fetch-Site, token), smerovani na stranku / snimek / proud / akce, rozesilani snimku do proudu udalosti. | crypto, io, util | any | `securityHeaders()`, `lowered()`, `out()`, `trimmed()`, `jsonResponse()`, `errorText()`, `refuse()`, `actionName()`, `tokenText()`, `base64Url()`, `errorBody()`, `writeLauncher()`, `bearerMatches()`, `LocalUi`, `asset()`, `notify()`, `runHub()`, `allowedHosts()`, `hostAllowed()`, `originAllowed()`, `pageNavigation()`, `handle()`, `login()`, `loggedIn()`, `api()`, `snapshotOf()`, `events()`, `LocalUi::start()`, `LocalUi::stop()` |
