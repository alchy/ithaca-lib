# Mapa kódu – ithaca-lib: `gui_c`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_gui_c["gui_c"]
        n_include_ithaca_gui_gui_c_h["<b>gui_c.h</b><br/>void()<br/>ithaca_gui_api_version()<br/>ithaca_gui_buffer_free()<br/>ithaca_gui_last_error()<br/>ithaca_gui_error_name()<br/>ithaca_gui_set_theme()<br/>ithaca_gui_current_theme()<br/>ithaca_gui_is_dark_theme()<br/>… +55"]:::c62
        n_src_gui_c_api_gui_c_cpp["<b>gui_c.cpp</b><br/>clearError()<br/>fail()<br/>failStatus()<br/>fillBuffer()<br/>fillStringBuffer()<br/>lowerAscii()<br/>out()<br/>resolveThemeKey()<br/>… +81"]:::c62
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c58
        n_include_ithaca_gui_theme_h["theme.h"]:::c58
    end
    subgraph n_sg_gui_c_tests["gui_c-tests"]
        n_tests_gui_c_api_header_check_c["header_check.c"]:::c63
        n_tests_gui_c_api_test_gui_c_cpp["test_gui_c.cpp"]:::c63
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_image_h["image.h"]:::c69
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_qr_code_h["qr_code.h"]:::c99
        n_include_ithaca_view_qr_decode_h["qr_decode.h"]:::c99
        n_include_ithaca_view_widgets_ext_h["widgets_ext.h"]:::c99
    end
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_core_result_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_app_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_gui_c_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_io_image_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_log_log_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_view_qr_code_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_view_qr_decode_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_view_widgets_ext_h
    n_tests_gui_c_api_header_check_c --> n_include_ithaca_gui_gui_c_h
    n_tests_gui_c_api_test_gui_c_cpp --> n_include_ithaca_gui_gui_c_h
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
| `include/ithaca/gui/gui_c.h` | Ploche C11 ABI sdilene knihovny libithaca_gui pro Python (cffi/ctypes) a C aplikace: okno, AppHost, widgety, motivy, schranka, ochrana snimani a QR kod. | – | gui | `void()`, `ithaca_gui_api_version()`, `ithaca_gui_buffer_free()`, `ithaca_gui_last_error()`, `ithaca_gui_error_name()`, `ithaca_gui_set_theme()`, `ithaca_gui_current_theme()`, `ithaca_gui_is_dark_theme()`, `ithaca_gui_theme_count()`, `ithaca_gui_theme_key_at()`, `ithaca_gui_theme_label_at()`, `ithaca_gui_set_ui_scale()`, `ithaca_gui_ui_scale()`, `ithaca_gui_app_config_init()`, `ithaca_gui_host_frame()`, `ithaca_gui_host_close()`, `ithaca_gui_host_free()`, `ithaca_gui_host_set_title()`, `ithaca_gui_host_set_clipboard()`, `ithaca_gui_host_request_quit()`, `ithaca_gui_host_user_idle_ms()`, `ithaca_gui_host_session_locked()`, `ithaca_gui_host_set_window_visible()`, `ithaca_gui_host_inject_system_event()`, `ithaca_gui_host_inject_mouse_move()`, `ithaca_gui_host_inject_mouse_button()`, `ithaca_gui_host_inject_mouse_wheel()`, `ithaca_gui_host_inject_text()`, `ithaca_gui_host_inject_key()`, `ithaca_gui_host_inject_key_name()`, `ithaca_gui_host_capture_frame_png()`, `ithaca_gui_ui_window_size()`, `ithaca_gui_ui_set_title()`, `ithaca_gui_ui_set_clipboard()`, `ithaca_gui_ui_get_clipboard()`, `ithaca_gui_ui_set_screen_capture_protected()`, `ithaca_gui_ui_is_screen_capture_protected()`, `ithaca_gui_ui_request_quit()`, `ithaca_gui_ui_label()`, `ithaca_gui_ui_heading()`, `ithaca_gui_ui_eyebrow()`, `ithaca_gui_ui_muted_text()`, `ithaca_gui_ui_wrapped_text()`, `ithaca_gui_ui_monospace_text()`, `ithaca_gui_ui_button()`, `ithaca_gui_ui_primary_button()`, `ithaca_gui_ui_danger_button()`, `ithaca_gui_ui_small_button()`, `ithaca_gui_ui_row_begin()`, `ithaca_gui_ui_row_end()`, `ithaca_gui_ui_same_line()`, `ithaca_gui_ui_panel_end()`, `ithaca_gui_ui_scroll_end()`, `ithaca_gui_ui_separator()`, `ithaca_gui_ui_spacer()`, `ithaca_gui_ui_set_next_width()`, `ithaca_gui_ui_place()`, `ithaca_gui_ui_available()`, `ithaca_gui_ui_begin_disabled()`, `ithaca_gui_ui_end_disabled()`, `ithaca_gui_ui_push_id()`, `ithaca_gui_ui_pop_id()`, `ithaca_gui_ui_status_bar()` |
| `src/gui/c_api/gui_c.cpp` | Implementace plocheho C11 ABI libithaca_gui nad ithaca::gui a ithaca::view. | core, log, gui, io, view | gui | `clearError()`, `fail()`, `failStatus()`, `fillBuffer()`, `fillStringBuffer()`, `lowerAscii()`, `out()`, `resolveThemeKey()`, `buildSpec()`, `parseKeyName()`, `ContainerLevel`, `ithaca_gui_ui`, `beforeWidget()`, `CCallbackApp`, `onFrameBegin()`, `draw()`, `ithaca_gui_host`, `ithaca_gui_api_version()`, `ithaca_gui_buffer_free()`, `ithaca_gui_last_error()`, `ithaca_gui_error_name()`, `errorCodeName()`, `ithaca_gui_set_theme()`, `ithaca_gui_current_theme()`, `gui::themeKey()`, `ithaca_gui_is_dark_theme()`, `ithaca_gui_theme_count()`, `ithaca_gui_theme_key_at()`, `ithaca_gui_theme_label_at()`, `gui::themeLabel()`, `ithaca_gui_set_ui_scale()`, `ithaca_gui_ui_scale()`, `gui::uiScale()`, `ithaca_gui_app_config_init()`, `ithaca_gui_host_frame()`, `ithaca_gui_host_close()`, `ithaca_gui_host_free()`, `ithaca_gui_host_set_title()`, `ithaca_gui_host_set_clipboard()`, `ithaca_gui_host_get_clipboard()`, `ithaca_gui_host_user_idle_ms()`, `ithaca_gui_host_session_locked()`, `ithaca_gui_host_set_window_visible()`, `ithaca_gui_host_next_system_event()`, `ithaca_gui_host_inject_system_event()`, `ithaca_gui_host_request_quit()`, `ithaca_gui_host_inject_mouse_move()`, `ithaca_gui_host_inject_mouse_button()`, `ithaca_gui_host_inject_mouse_wheel()`, `ithaca_gui_host_inject_text()`, `ithaca_gui_host_inject_key()`, `ithaca_gui_host_inject_key_name()`, `ithaca_gui_host_capture_frame_png()`, `ithaca_gui_ui_window_size()`, `ithaca_gui_ui_set_title()`, `ithaca_gui_ui_set_clipboard()`, `ithaca_gui_ui_get_clipboard()`, `ithaca_gui_ui_set_screen_capture_protected()`, `ithaca_gui_ui_is_screen_capture_protected()`, `ithaca_gui_ui_request_quit()`, `ithaca_gui_ui_label()`, `ithaca_gui_ui_heading()`, `ithaca_gui_ui_eyebrow()`, `ithaca_gui_ui_muted_text()`, `ithaca_gui_ui_wrapped_text()`, `ithaca_gui_ui_monospace_text()`, `ithaca_gui_ui_button()`, `ithaca_gui_ui_primary_button()`, `ithaca_gui_ui_danger_button()`, `ithaca_gui_ui_small_button()`, `runInputText()`, `ithaca_gui_ui_progress_bar()`, `ithaca_gui_ui_row_begin()`, `ithaca_gui_ui_row_end()`, `ithaca_gui_ui_same_line()`, `ithaca_gui_ui_panel_end()`, `ithaca_gui_ui_scroll_begin()`, `ithaca_gui_ui_scroll_end()`, `ithaca_gui_ui_separator()`, `ithaca_gui_ui_spacer()`, `ithaca_gui_ui_set_next_width()`, `ithaca_gui_ui_place()`, `ithaca_gui_ui_available()`, `ithaca_gui_ui_begin_disabled()`, `ithaca_gui_ui_end_disabled()`, `ithaca_gui_ui_push_id()`, `ithaca_gui_ui_pop_id()`, `ithaca_gui_ui_status_bar()`, `ithaca_gui_decode_qr_modules()` |
