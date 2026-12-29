# Mapa kódu – ithaca-lib: `gui-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_example_gui_cpp["<b>example_gui.cpp</b><br/>CounterApp<br/>CounterApp()<br/>draw()<br/>runCounterHeadless()"]:::c61
        n_tests_gui_gui_test_app_h["<b>gui_test_app.h</b><br/>TempDir<br/>testSpec()<br/>solidImage()<br/>FakeSampleHooks<br/>ProbeLog<br/>ProbeApp<br/>draw()<br/>onDrop()<br/>… +2"]:::c61
        n_tests_gui_test_dialogs_theme_cpp["<b>test_dialogs_theme.cpp</b>"]:::c61
        n_tests_gui_test_embedded_view_cpp["<b>test_embedded_view.cpp</b><br/>solidImage()<br/>NoopApp<br/>TestNativeHost<br/>InstanceState<br/>EmbeddedProbeApp<br/>draw()<br/>injectClick()<br/>distinctColors()<br/>… +3"]:::c61
        n_tests_gui_test_headless_cpp["<b>test_headless.cpp</b><br/>openProbe()<br/>frames()<br/>click()<br/>EverythingApp<br/>draw()"]:::c61
        n_tests_gui_test_images_cpp["<b>test_images.cpp</b><br/>solid()<br/>firstByte()<br/>images()"]:::c61
        n_tests_gui_test_input_map_cpp["<b>test_input_map.cpp</b><br/>ShortcutLog<br/>ShortcutApp<br/>draw()<br/>openShortcutApp()<br/>pressS()"]:::c61
        n_tests_gui_test_last_box_cpp["<b>test_last_box.cpp</b><br/>BoxLog<br/>BoxApp<br/>draw()<br/>clickAt()<br/>ParamApp"]:::c61
        n_tests_gui_test_status_texts_cpp["<b>test_status_texts.cpp</b><br/>StatusLog<br/>StatusApp<br/>draw()<br/>badgeText()<br/>jobs()"]:::c61
        n_tests_gui_test_system_cpp["<b>test_system.cpp</b><br/>SystemApp<br/>SystemApp()<br/>Fixture<br/>Fixture()<br/>icon()<br/>f()<br/>MinimalServices<br/>TrayApp<br/>… +5"]:::c61
        n_tests_gui_test_table_cpp["<b>test_table.cpp</b><br/>TableLog<br/>TableApp<br/>draw()"]:::c61
        n_tests_gui_test_widgets_cpp["<b>test_widgets.cpp</b><br/>GalleryApp<br/>GalleryApp()<br/>draw()<br/>Gallery<br/>frames()<br/>move()<br/>press()<br/>release()<br/>… +3"]:::c61
        n_tests_gui_test_window_cpp["<b>test_window.cpp</b><br/>openProbe()<br/>pixelAt()<br/>distinctColors()<br/>PixelApp<br/>PixelApp()<br/>draw()<br/>redLevels()<br/>main()<br/>… +1"]:::c61
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c58
        n_include_ithaca_gui_embedded_view_h["embedded_view.h"]:::c58
        n_include_ithaca_gui_fake_system_port_h["fake_system_port.h"]:::c58
        n_include_ithaca_gui_images_h["images.h"]:::c58
        n_include_ithaca_gui_texts_h["texts.h"]:::c58
        n_include_ithaca_gui_theme_h["theme.h"]:::c58
        n_src_gui_dialog_results_h["dialog_results.h"]:::c58
        n_src_gui_input_map_h["input_map.h"]:::c58
        n_src_gui_system_ports_h["system_ports.h"]:::c58
        n_src_gui_theme_internal_h["theme_internal.h"]:::c58
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c64
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_image_h["image.h"]:::c69
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c89
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c92
        n_include_ithaca_testkit_fake_renderer_h["fake_renderer.h"]:::c92
        n_include_ithaca_testkit_recording_ui_h["recording_ui.h"]:::c92
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_i18n_h["i18n.h"]:::c97
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_app_h["app.h"]:::c99
        n_include_ithaca_view_canvas_h["canvas.h"]:::c99
        n_include_ithaca_view_grid_h["grid.h"]:::c99
        n_include_ithaca_view_input_h["input.h"]:::c99
        n_include_ithaca_view_keyboard_h["keyboard.h"]:::c99
        n_include_ithaca_view_style_h["style.h"]:::c99
        n_include_ithaca_view_ui_h["ui.h"]:::c99
    end
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_sample_page_h["sample_page.h"]:::c100
    end
    n_tests_gui_example_gui_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_io_image_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_example_gui_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_gui_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_hooks_jobs_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_io_image_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_view_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_view_ui_h
    n_tests_gui_gui_test_app_h --> n_tests_view_sample_page_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_gui_texts_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_util_i18n_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_view_style_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_dialog_results_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_theme_internal_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_core_result_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_gui_embedded_view_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_io_image_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_render_renderer_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_testkit_fake_renderer_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_view_canvas_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_view_canvas_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_view_grid_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_headless_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_io_image_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_testkit_fake_renderer_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_view_input_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_input_map_cpp --> n_src_gui_input_map_h
    n_tests_gui_test_input_map_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_view_keyboard_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_last_box_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_gui_texts_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_util_i18n_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_status_texts_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_gui_fake_system_port_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_log_log_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_system_cpp --> n_src_gui_system_ports_h
    n_tests_gui_test_system_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_table_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_table_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_table_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_table_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_widgets_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_widgets_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_widgets_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_widgets_cpp --> n_tests_gui_gui_test_app_h
    n_tests_gui_test_window_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_window_cpp --> n_include_ithaca_io_image_h
    n_tests_gui_test_window_cpp --> n_tests_gui_gui_test_app_h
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
| `tests/gui/example_gui.cpp` | Prekladany priklad ze stranky docs/api/gui.md: aplikace s tlacitkem, obrazkem a odlozenou zmenou, spustena bez okna. | gui, view, io | gui | `CounterApp`, `CounterApp()`, `draw()`, `runCounterHeadless()` |
| `tests/gui/gui_test_app.h` | Spolecne pomucky testu gui: falesna fasada ukazkove stranky, zkusebni aplikace s tlacitkem a obrazkem, docasna slozka. | gui, view, hooks, io, testkit, view-tests | gui | `TempDir`, `testSpec()`, `solidImage()`, `FakeSampleHooks`, `ProbeLog`, `ProbeApp`, `draw()`, `onDrop()`, `allowClose()`, `SamplePageApp` |
| `tests/gui/test_dialogs_theme.cpp` | Test uloziste vysledku dialogu (vyzvednuti prave jednou, dokonceni z jineho vlakna), klicu motivu, 10 klidnych motivu a stropu jasu 0xEE u novych svetlych motivu. | gui, view, util | gui | – |
| `tests/gui/test_embedded_view.cpp` | Test vlozeneho pohledu EmbeddedView (bez SDL3 a bez OpenGL): validace vstupu, 2 soubezne instance s ruznymi motivy/meritky/DPI, klik, captureFrame, resize/setPixelScale a detach bez uniku a UAF. | gui, core, io, view, render_api, testkit | gui | `solidImage()`, `NoopApp`, `TestNativeHost`, `InstanceState`, `EmbeddedProbeApp`, `draw()`, `injectClick()`, `distinctColors()`, `host()`, `main()`, `context()` |
| `tests/gui/test_headless.cpp` | Test behu aplikace bez okna: poradi hooku, vstriknuty vstup (klik, text, klavesa, tah), zavirani, pretazeni, ukazkova stranka ve vsech motivech, neimplementovane funkce. | gui, view | gui | `openProbe()`, `frames()`, `click()`, `EverythingApp`, `draw()` |
| `tests/gui/test_images.cpp` | Test fronty aktualizaci obrazku bez okna: slucovani, rozpocet nahravani po pruzich, oblasti, zmena rozmeru, jine vlakno. | gui, io, testkit | gui | `solid()`, `firstByte()`, `images()` |
| `tests/gui/test_input_map.cpp` | Test prevodu modifikatoru ImGui na view::Mod: Cmd na macOS = ModPrimary i pres prohozeni Super/Ctrl v ImGui, fyzicke ModCtrl a ModSuper, zkratky pres vstriknuty vstup. | gui, view | gui | `ShortcutLog`, `ShortcutApp`, `draw()`, `openShortcutApp()`, `pressS()` |
| `tests/gui/test_last_box.cpp` | Test AppHost::lastBox: obdelnik prvku podle uplneho id (pushId, panel, tabulka, zalozky po jednotlivych castech, platno, ukazatel), konec cesty, nejednoznacnost; klik na zalozku a klavesu klaviatury vstriknutym vstupem. | gui, view, testkit | gui | `BoxLog`, `BoxApp`, `draw()`, `clickAt()`, `ParamApp` |
| `tests/gui/test_status_texts.cpp` | Test stavoveho radku s place() (okno i RecordingUi) a prekladu textu knihovny: formatovaci retezce odznaku uloh pres Ui::translate, vychozi ceske texty knihovny s prednosti prekladu aplikace. | gui, view, hooks, util, testkit | gui | `StatusLog`, `StatusApp`, `draw()`, `badgeText()`, `jobs()` |
| `tests/gui/test_system.cpp` | Test systemove integrace pres AppServices nad falesnym portem (bez okna): ikona v oznamovaci oblasti, skryti textu notifikace podle urovne soukromi, udalosti okna a relace OS, necinnost, prazdny port. | gui, view, log | gui | `SystemApp`, `SystemApp()`, `Fixture`, `Fixture()`, `icon()`, `f()`, `MinimalServices`, `TrayApp`, `TrayApp()`, `allowClose()`, `onFrameBegin()`, `notifyNewMessage()`, `onSystemEvent()` |
| `tests/gui/test_table.cpp` | Test tabulky nad ImGui bez okna: pevna sirka sloupce v bodech vedle vah, zkraceni dlouheho textu v bunce s vypustkou a plnym textem v napovede. | gui, view | gui | `TableLog`, `TableApp`, `draw()` |
| `tests/gui/test_widgets.cpp` | Test widgetu doplnenych v M7 pres vstriknuty vstup bez okna: popup, modal, tahlo, ikony, chipy, zalozky, kroky, posuvniky, seznamy, prohlizec slozek, meritko, sluzby okna. | gui, view | gui | `GalleryApp`, `GalleryApp()`, `draw()`, `Gallery`, `frames()`, `move()`, `press()`, `release()`, `click()`, `key()`, `endsWith()` |
| `tests/gui/test_window.cpp` | Test se skrytym oknem: ukazkova stranka se vykresli, snimek okna, klik pres vstriknuty vstup, zive okno pri zatizenem vlakne, textura z jineho vlakna, unik zdroju. | gui, io | gui | `openProbe()`, `pixelAt()`, `distinctColors()`, `PixelApp`, `PixelApp()`, `draw()`, `redLevels()`, `main()`, `context()` |
