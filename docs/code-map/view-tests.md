# Mapa kódu – ithaca-lib: `view-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_example_view_cpp["<b>example_view.cpp</b><br/>drawMasterPage()"]:::c100
        n_tests_view_make_qr_decode_fixtures_py["<b>make_qr_decode_fixtures.py</b><br/>add()<br/>cpp_string()"]:::c100
        n_tests_view_qr_decode_fixtures_h["<b>qr_decode_fixtures.h</b><br/>Case"]:::c100
        n_tests_view_sample_page_h["<b>sample_page.h</b><br/>SampleState<br/>SampleHooks<br/>state()<br/>params()<br/>listJobs()<br/>cancelJob()<br/>dismissJob()<br/>SamplePage<br/>… +6"]:::c100
        n_tests_view_test_canvas_cpp["<b>test_canvas.cpp</b><br/>legacyModuleView()<br/>background()<br/>points()"]:::c100
        n_tests_view_test_grid_cpp["<b>test_grid.cpp</b><br/>a()<br/>b()"]:::c100
        n_tests_view_test_input_style_cpp["<b>test_input_style.cpp</b><br/>press()<br/>role()<br/>big()<br/>long_text()"]:::c100
        n_tests_view_test_music_widgets_cpp["<b>test_music_widgets.cpp</b><br/>pressAt()<br/>canvas()"]:::c100
        n_tests_view_test_public_headers_cpp["<b>test_public_headers.cpp</b><br/>includeLines()<br/>in()<br/>lower()"]:::c100
        n_tests_view_test_qr_and_widgets_cpp["<b>test_qr_and_widgets.cpp</b><br/>checkFinderAt()<br/>readFormatCopies()<br/>fn()<br/>extracted()<br/>payload_v7()<br/>payload_666()<br/>payload_800()<br/>payload_858()<br/>… +1"]:::c100
        n_tests_view_test_qr_decode_cpp["<b>test_qr_decode.cpp</b><br/>modulesOf()<br/>modules()<br/>renderRgba()<br/>rgba()<br/>buffer()<br/>blank()<br/>rng()<br/>noise()<br/>… +2"]:::c100
        n_tests_view_test_sample_page_cpp["<b>test_sample_page.cpp</b><br/>FakeSampleHooks<br/>drawFrame()<br/>transcriptHas()<br/>sampleJobs()<br/>page()"]:::c100
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_gui_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c61
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c64
        n_include_ithaca_hooks_params_h["params.h"]:::c64
        n_include_ithaca_hooks_state_h["state.h"]:::c64
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c92
        n_include_ithaca_testkit_golden_h["golden.h"]:::c92
        n_include_ithaca_testkit_probe_canvas_h["probe_canvas.h"]:::c92
        n_include_ithaca_testkit_recording_ui_h["recording_ui.h"]:::c92
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_app_h["app.h"]:::c99
        n_include_ithaca_view_canvas_h["canvas.h"]:::c99
        n_include_ithaca_view_format_h["format.h"]:::c99
        n_include_ithaca_view_geometry_h["geometry.h"]:::c99
        n_include_ithaca_view_grid_h["grid.h"]:::c99
        n_include_ithaca_view_input_h["input.h"]:::c99
        n_include_ithaca_view_keyboard_h["keyboard.h"]:::c99
        n_include_ithaca_view_level_meter_h["level_meter.h"]:::c99
        n_include_ithaca_view_qr_code_h["qr_code.h"]:::c99
        n_include_ithaca_view_qr_decode_h["qr_decode.h"]:::c99
        n_include_ithaca_view_spacing_h["spacing.h"]:::c99
        n_include_ithaca_view_style_h["style.h"]:::c99
        n_include_ithaca_view_ui_h["ui.h"]:::c99
        n_include_ithaca_view_widgets_ext_h["widgets_ext.h"]:::c99
    end
    n_examples_hello_gui_main_cpp --> n_tests_view_sample_page_h
    n_tests_gui_gui_test_app_h --> n_tests_view_sample_page_h
    n_tests_view_example_view_cpp --> n_include_ithaca_hooks_params_h
    n_tests_view_example_view_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_view_example_view_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_canvas_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_format_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_grid_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_ui_h
    n_tests_view_sample_page_h --> n_include_ithaca_hooks_jobs_h
    n_tests_view_sample_page_h --> n_include_ithaca_hooks_params_h
    n_tests_view_sample_page_h --> n_include_ithaca_hooks_state_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_app_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_canvas_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_format_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_grid_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_ui_h
    n_tests_view_test_canvas_cpp --> n_include_ithaca_testkit_probe_canvas_h
    n_tests_view_test_canvas_cpp --> n_include_ithaca_view_canvas_h
    n_tests_view_test_grid_cpp --> n_include_ithaca_view_geometry_h
    n_tests_view_test_grid_cpp --> n_include_ithaca_view_grid_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_format_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_input_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_spacing_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_style_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_testkit_probe_canvas_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_view_keyboard_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_view_level_meter_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_view_ui_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_testkit_probe_canvas_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_view_qr_code_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_view_widgets_ext_h
    n_tests_view_test_qr_decode_cpp --> n_include_ithaca_core_result_h
    n_tests_view_test_qr_decode_cpp --> n_include_ithaca_view_qr_code_h
    n_tests_view_test_qr_decode_cpp --> n_include_ithaca_view_qr_decode_h
    n_tests_view_test_qr_decode_cpp --> n_tests_view_qr_decode_fixtures_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_hooks_params_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_testkit_golden_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_view_geometry_h
    n_tests_view_test_sample_page_cpp --> n_tests_view_sample_page_h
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
| `tests/view/example_view.cpp` | Prekladany priklad ze stranky docs/api/view.md (kod mezi znackami je v dokumentaci). | view, hooks, testkit | – | `drawMasterPage()` |
| `tests/view/make_qr_decode_fixtures.py` | Generator nezavislych QR matic pro test_qr_decode.cpp (knihovna segno, ne vlastni koder ithaca). | – | – | `add()`, `cpp_string()` |
| `tests/view/qr_decode_fixtures.h` | Nezavisle QR matice (segno 1.6.6) pro test_qr_decode.cpp; generuje make_qr_decode_fixtures.py. | – | – | `Case` |
| `tests/view/sample_page.h` | Ukazkova stranka napsana jen proti view::Ui a hooks: panel parametru, platno s grafem, seznam uloh. | view, hooks | gui | `SampleState`, `SampleHooks`, `state()`, `params()`, `listJobs()`, `cancelJob()`, `dismissJob()`, `SamplePage`, `draw()`, `drawStatusBar()`, `drawParams()`, `drawGraph()`, `drawJobs()`, `drawStatus()` |
| `tests/view/test_canvas.cpp` | Test kontraktu platna: pohled modulu v puvodnim zapisu legacy, nove tvary, davkove kresleni, barvy z dat, ukazatel. | view, testkit | – | `legacyModuleView()`, `background()`, `points()` |
| `tests/view/test_grid.cpp` | Test mrizky GUI (view/grid.h): stopy, bunky, ukrajovani pasu, zalamovani a pojmenovane oblasti. | view | – | `a()`, `b()` |
| `tests/view/test_input_style.cpp` | Test vstupu (klavesy, zkratky, KeypadEnter), stylu (Paint, FontSpec), typograficke rezervy a formatovani. | view | – | `press()`, `role()`, `big()`, `long_text()` |
| `tests/view/test_music_widgets.cpp` | Test klaviatury a mericu hladiny bez okna: geometrie klaves, stisk / tah / pusteni jako noty se silou, Ui::keyboard pres RecordingUi; pad, drzeni spicky a prebuzeni mericu, Ui::levelMeter. | view, testkit | gui | `pressAt()`, `canvas()` |
| `tests/view/test_public_headers.cpp` | Test verejnych hlavicek view, hooks, testkit, render, gui a view3d: zadne vlozeni ImGui, SDL, OpenGL ani jineho ciziho kodu. | – | – | `includeLines()`, `in()`, `lower()` |
| `tests/view/test_qr_and_widgets.cpp` | Unit testy ISO/IEC 18004 QR koderu (findery, timing, format/version BCH, Reed-Solomon syndromy, limity az ~800 B), vykresleni QR, DiagnosticBanner a StepHeader. | testkit, view | – | `checkFinderAt()`, `readFormatCopies()`, `fn()`, `extracted()`, `payload_v7()`, `payload_666()`, `payload_800()`, `payload_858()`, `payload_859()` |
| `tests/view/test_qr_decode.cpp` | Test dekoderu QR: nezavisle matice (vsechny ECC, rezimy, masky, verze 1..20), oprava chyb, cizi a poskozeny vstup, snimek kamery. | view, core | – | `modulesOf()`, `modules()`, `renderRgba()`, `rgba()`, `buffer()`, `blank()`, `rng()`, `noise()`, `board()`, `padded()` |
| `tests/view/test_sample_page.cpp` | Headless test ukazkove stranky: golden prepis, klik posle prikaz, zamek zamkne jen panel parametru. | view, hooks, testkit | – | `FakeSampleHooks`, `drawFrame()`, `transcriptHas()`, `sampleJobs()`, `page()` |
