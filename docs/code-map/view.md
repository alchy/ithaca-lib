# Mapa kódu – ithaca-lib: `view`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_view["view"]
        n_include_ithaca_view_app_h["<b>app.h</b><br/>IPage<br/>id()<br/>title()<br/>draw()<br/>IApp"]:::c99
        n_include_ithaca_view_canvas_h["<b>canvas.h</b><br/>Canvas<br/>area()<br/>time()<br/>line()<br/>polyline()<br/>fill()<br/>rect()<br/>frame()<br/>… +28"]:::c99
        n_include_ithaca_view_dialogs_h["<b>dialogs.h</b><br/>FileFilter<br/>FileDialogRequest<br/>PickedFileInfo<br/>mimeTypeForPath()<br/>describePickedFiles()<br/>Dialogs<br/>openFile()<br/>openFolder()<br/>… +4"]:::c99
        n_include_ithaca_view_format_h["<b>format.h</b><br/>format()<br/>utf8DropLast()<br/>fitText()"]:::c99
        n_include_ithaca_view_geometry_h["<b>geometry.h</b><br/>Vec<br/>Box<br/>inset()<br/>ImageId"]:::c99
        n_include_ithaca_view_grid_h["<b>grid.h</b><br/>Track<br/>Span<br/>out()<br/>size()<br/>pinned()<br/>Layout<br/>cell()<br/>span()<br/>… +16"]:::c99
        n_include_ithaca_view_input_h["<b>input.h</b><br/>Key<br/>normalizeMods()<br/>Shortcut<br/>Input<br/>keyPressed()<br/>keyDown()<br/>keyReleased()<br/>shortcut()<br/>… +2"]:::c99
        n_include_ithaca_view_keyboard_h["<b>keyboard.h</b><br/>KeyboardOptions<br/>KeyboardState<br/>KeyboardEvent<br/>isBlackKey()<br/>whiteIndex()<br/>whiteWidth()"]:::c99
        n_include_ithaca_view_level_meter_h["<b>level_meter.h</b><br/>LevelMeterOptions<br/>LevelMeterState"]:::c99
        n_include_ithaca_view_qr_code_h["<b>qr_code.h</b><br/>QrEcc<br/>QrMatrix<br/>module()<br/>qrEccPerBlock()<br/>qrNumBlocks()<br/>qrRawDataModules()<br/>qrTotalCodewords()<br/>qrDataCodewords()<br/>… +28"]:::c99
        n_include_ithaca_view_qr_decode_h["<b>qr_decode.h</b><br/>QrFullEcc<br/>qrFullEccPerBlock()<br/>qrFullNumBlocks()<br/>QrGfTables<br/>QrGfTables()<br/>mul()<br/>inv()<br/>pow2()<br/>… +23"]:::c99
        n_include_ithaca_view_spacing_h["<b>spacing.h</b><br/>Inset<br/>padFor()"]:::c99
        n_include_ithaca_view_style_h["<b>style.h</b><br/>Ink<br/>Rgba<br/>rgba8()<br/>Paint<br/>data()<br/>Font<br/>FontSpec<br/>FontSpec()<br/>… +1"]:::c99
        n_include_ithaca_view_ui_h["<b>ui.h</b><br/>Response<br/>Metrics<br/>TextStyle<br/>ButtonStyle<br/>PanelStyle<br/>CardStyle<br/>ScrollOptions<br/>ModalOptions<br/>… +119"]:::c99
        n_include_ithaca_view_widgets_ext_h["<b>widgets_ext.h</b><br/>DiagnosticKind<br/>DiagnosticBannerOptions<br/>DiagnosticBannerResult<br/>StepHeaderOptions"]:::c99
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_3d_main_cpp["main.cpp"]:::c57
        n_examples_hello_gui_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c58
        n_include_ithaca_gui_embedded_view_h["embedded_view.h"]:::c58
        n_include_ithaca_gui_images_h["images.h"]:::c58
        n_src_gui_dialog_results_h["dialog_results.h"]:::c58
        n_src_gui_embedded_view_macos_mm["embedded_view_macos.mm"]:::c58
        n_src_gui_embedded_view_stub_cpp["embedded_view_stub.cpp"]:::c58
        n_src_gui_embedded_view_windows_cpp["embedded_view_windows.cpp"]:::c58
        n_src_gui_fonts_h["fonts.h"]:::c58
        n_src_gui_gui_context_h["gui_context.h"]:::c58
        n_src_gui_imgui_canvas_h["imgui_canvas.h"]:::c58
        n_src_gui_imgui_ui_cpp["imgui_ui.cpp"]:::c58
        n_src_gui_imgui_ui_h["imgui_ui.h"]:::c58
        n_src_gui_imgui_ui_more_cpp["imgui_ui_more.cpp"]:::c58
        n_src_gui_imgui_ui_util_h["imgui_ui_util.h"]:::c58
        n_src_gui_input_map_h["input_map.h"]:::c58
        n_src_gui_theme_cpp["theme.cpp"]:::c58
        n_src_gui_theme_internal_h["theme_internal.h"]:::c58
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_example_gui_cpp["example_gui.cpp"]:::c61
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c61
        n_tests_gui_test_dialogs_theme_cpp["test_dialogs_theme.cpp"]:::c61
        n_tests_gui_test_embedded_view_cpp["test_embedded_view.cpp"]:::c61
        n_tests_gui_test_headless_cpp["test_headless.cpp"]:::c61
        n_tests_gui_test_input_map_cpp["test_input_map.cpp"]:::c61
        n_tests_gui_test_last_box_cpp["test_last_box.cpp"]:::c61
        n_tests_gui_test_status_texts_cpp["test_status_texts.cpp"]:::c61
        n_tests_gui_test_system_cpp["test_system.cpp"]:::c61
        n_tests_gui_test_table_cpp["test_table.cpp"]:::c61
        n_tests_gui_test_widgets_cpp["test_widgets.cpp"]:::c61
    end
    subgraph n_sg_gui_c["gui_c"]
        n_src_gui_c_api_gui_c_cpp["gui_c.cpp"]:::c62
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c64
        n_include_ithaca_hooks_params_h["params.h"]:::c64
        n_include_ithaca_hooks_service_h["service.h"]:::c64
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c92
        n_include_ithaca_testkit_probe_canvas_h["probe_canvas.h"]:::c92
        n_include_ithaca_testkit_recording_ui_h["recording_ui.h"]:::c92
        n_include_ithaca_testkit_transcript_h["transcript.h"]:::c92
    end
    subgraph n_sg_testkit_tests["testkit-tests"]
        n_tests_testkit_example_testkit_cpp["example_testkit.cpp"]:::c93
        n_tests_testkit_test_fake_dialogs_cpp["test_fake_dialogs.cpp"]:::c93
        n_tests_testkit_test_recording_ui_cpp["test_recording_ui.cpp"]:::c93
    end
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_example_view_cpp["example_view.cpp"]:::c100
        n_tests_view_sample_page_h["sample_page.h"]:::c100
        n_tests_view_test_canvas_cpp["test_canvas.cpp"]:::c100
        n_tests_view_test_grid_cpp["test_grid.cpp"]:::c100
        n_tests_view_test_input_style_cpp["test_input_style.cpp"]:::c100
        n_tests_view_test_music_widgets_cpp["test_music_widgets.cpp"]:::c100
        n_tests_view_test_qr_and_widgets_cpp["test_qr_and_widgets.cpp"]:::c100
        n_tests_view_test_qr_decode_cpp["test_qr_decode.cpp"]:::c100
        n_tests_view_test_sample_page_cpp["test_sample_page.cpp"]:::c100
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c101
    end
    subgraph n_sg_view3d_tests["view3d-tests"]
        n_tests_view3d_view3d_test_app_h["view3d_test_app.h"]:::c102
    end
    subgraph n_sg_view3d_core["view3d_core"]
        n_include_ithaca_view3d_labels_h["labels.h"]:::c103
        n_include_ithaca_view3d_stereo_h["stereo.h"]:::c103
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_step_h["step.h"]:::c105
    end
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view_format_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view_grid_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view_ui_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_view_format_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_view_grid_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_view_ui_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_app_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_dialogs_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_input_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_view_app_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_view_input_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_view_dialogs_h
    n_include_ithaca_testkit_probe_canvas_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_testkit_transcript_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_testkit_transcript_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_app_h --> n_include_ithaca_view_input_h
    n_include_ithaca_view_app_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_view_canvas_h --> n_include_ithaca_view_format_h
    n_include_ithaca_view_canvas_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_canvas_h --> n_include_ithaca_view_input_h
    n_include_ithaca_view_canvas_h --> n_include_ithaca_view_spacing_h
    n_include_ithaca_view_canvas_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_grid_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_input_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_keyboard_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view_keyboard_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_keyboard_h --> n_include_ithaca_view_input_h
    n_include_ithaca_view_keyboard_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_level_meter_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view_level_meter_h --> n_include_ithaca_view_format_h
    n_include_ithaca_view_level_meter_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_level_meter_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_qr_code_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view_qr_code_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view_qr_code_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_qr_code_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_qr_code_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_view_qr_decode_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view_qr_decode_h --> n_include_ithaca_view_qr_code_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_hooks_params_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_hooks_service_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_format_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_input_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_keyboard_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_level_meter_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_widgets_ext_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view_widgets_ext_h --> n_include_ithaca_view_format_h
    n_include_ithaca_view_widgets_ext_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view_widgets_ext_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view_widgets_ext_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_view3d_labels_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view3d_stereo_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_view_ui_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_view_qr_code_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_view_qr_decode_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_view_widgets_ext_h
    n_src_gui_dialog_results_h --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_app_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_geometry_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_input_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_view_app_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_view_app_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_view_input_h
    n_src_gui_fonts_h --> n_include_ithaca_view_style_h
    n_src_gui_gui_context_h --> n_include_ithaca_view_style_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_view_canvas_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_view_input_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_view_ui_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_view_format_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_imgui_ui_h --> n_include_ithaca_view_ui_h
    n_src_gui_imgui_ui_more_cpp --> n_include_ithaca_view_format_h
    n_src_gui_imgui_ui_util_h --> n_include_ithaca_view_geometry_h
    n_src_gui_imgui_ui_util_h --> n_include_ithaca_view_style_h
    n_src_gui_input_map_h --> n_include_ithaca_view_input_h
    n_src_gui_theme_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_theme_internal_h --> n_include_ithaca_view_style_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_view_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_view_ui_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_view_style_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_view_canvas_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_view_canvas_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_view_grid_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_view_input_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_view_keyboard_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_table_cpp --> n_include_ithaca_view_app_h
    n_tests_gui_test_table_cpp --> n_include_ithaca_view_ui_h
    n_tests_gui_test_widgets_cpp --> n_include_ithaca_view_ui_h
    n_tests_testkit_example_testkit_cpp --> n_include_ithaca_view_ui_h
    n_tests_testkit_test_fake_dialogs_cpp --> n_include_ithaca_view_dialogs_h
    n_tests_testkit_test_recording_ui_cpp --> n_include_ithaca_view_ui_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_canvas_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_format_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_grid_h
    n_tests_view_example_view_cpp --> n_include_ithaca_view_ui_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_app_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_canvas_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_format_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_grid_h
    n_tests_view_sample_page_h --> n_include_ithaca_view_ui_h
    n_tests_view_test_canvas_cpp --> n_include_ithaca_view_canvas_h
    n_tests_view_test_grid_cpp --> n_include_ithaca_view_geometry_h
    n_tests_view_test_grid_cpp --> n_include_ithaca_view_grid_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_format_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_input_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_spacing_h
    n_tests_view_test_input_style_cpp --> n_include_ithaca_view_style_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_view_keyboard_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_view_level_meter_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_view_ui_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_view_qr_code_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_view_widgets_ext_h
    n_tests_view_test_qr_decode_cpp --> n_include_ithaca_view_qr_code_h
    n_tests_view_test_qr_decode_cpp --> n_include_ithaca_view_qr_decode_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_view_geometry_h
    n_tests_view3d_view3d_test_app_h --> n_include_ithaca_view_app_h
    n_tests_view3d_view3d_test_app_h --> n_include_ithaca_view_ui_h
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
| `include/ithaca/view/app.h` | Stranka (IPage) a hooky aplikace (IApp) v rozsahu, ktery nepotrebuje okno. | – | gui | `IPage`, `id()`, `title()`, `draw()`, `IApp` |
| `include/ithaca/view/canvas.h` | Kreslici platno (Canvas): tvary, davkove kresleni, text, obrazky, efekty motivu a vstup v oblasti. | – | gui | `Canvas`, `area()`, `time()`, `line()`, `polyline()`, `fill()`, `rect()`, `frame()`, `disc()`, `circle()`, `triangle()`, `bezier()`, `bezierCubic()`, `arc()`, `gradient()`, `lines()`, `imageTiled()`, `pushClip()`, `popClip()`, `setLayer()`, `glow()`, `shadow()`, `grain()`, `paper()`, `text()`, `textWidth()`, `lineHeight()`, `textFit()`, `label()`, `plotFrame()`, `plotCurve()`, `inner()`, `panel()`, `pointer()`, `tapped()`, `dragged()` |
| `include/ithaca/view/dialogs.h` | Rozhrani asynchronnich systemovych dialogu (otevrit soubor, slozku, ulozit) bez SDL; vyber souboru s druhem, typem MIME a velikosti. | – | gui | `FileFilter`, `FileDialogRequest`, `PickedFileInfo`, `mimeTypeForPath()`, `describePickedFiles()`, `Dialogs`, `openFile()`, `openFolder()`, `saveFile()`, `take()`, `openFileTyped()`, `takeFiles()` |
| `include/ithaca/view/format.h` | Formatovani textu pro widgety (format ve stylu printf do std::string). | – | any | `format()`, `utf8DropLast()`, `fitText()` |
| `include/ithaca/view/geometry.h` | Geometrie GUI: bod (Vec), obdelnik (Box) a neprusvitne cislo obrazku (ImageId). | – | any | `Vec`, `Box`, `inset()`, `ImageId` |
| `include/ithaca/view/grid.h` | Mrizka GUI jako cista geometrie: stopy px/fr, Layout, ukrajovani pasu, Flow, pojmenovane oblasti. | – | any | `Track`, `Span`, `out()`, `size()`, `pinned()`, `Layout`, `cell()`, `span()`, `takeTop()`, `takeBottom()`, `takeLeft()`, `takeRight()`, `Flow`, `perRow()`, `item()`, `height()`, `NamedArea`, `NamedLayout`, `area()`, `has()`, `dragColumn()`, `dragRow()`, `dragTrack()`, `setTrackSize()` |
| `include/ithaca/view/input.h` | Vstup: klavesy, modifikatory, zkratky, stav mysi (Input), ukazatel v oblasti (Pointer), casy snimku. | – | gui | `Key`, `normalizeMods()`, `Shortcut`, `Input`, `keyPressed()`, `keyDown()`, `keyReleased()`, `shortcut()`, `Pointer`, `FrameInfo` |
| `include/ithaca/view/keyboard.h` | Klaviatura na platne: rozvrzeni klaves (keyBox, keyAt), zvyrazneni hranych not, klik a tah mysi jako noty se silou podle mista stisku. | – | gui | `KeyboardOptions`, `KeyboardState`, `KeyboardEvent`, `isBlackKey()`, `whiteIndex()`, `whiteWidth()` |
| `include/ithaca/view/level_meter.h` | Stereo meric hladiny na platne: stupnice dB, pad zobrazene hodnoty, drzeni spicky a znacka prebuzeni; stav mezi snimky (LevelMeterState). | – | gui | `LevelMeterOptions`, `LevelMeterState` |
| `include/ithaca/view/qr_code.h` | Deterministicky ISO/IEC 18004 QR Code generator (Byte mode, verze 1..20, Reed-Solomon ECC M/L, masky 0..7) a vykresleni na Canvas / Ui. | core | any | `QrEcc`, `QrMatrix`, `module()`, `qrEccPerBlock()`, `qrNumBlocks()`, `qrRawDataModules()`, `qrTotalCodewords()`, `qrDataCodewords()`, `qrByteCountBits()`, `qrByteCapacity()`, `qrGfMul()`, `qrRsDivisor()`, `result()`, `qrRsRemainder()`, `qrAlignmentPositions()`, `out()`, `QrBuilder`, `setFunctionModule()`, `get()`, `drawFinderPattern()`, `drawAlignmentPattern()`, `drawFormatBits()`, `drawVersionBits()`, `drawFunctionPatterns()`, `drawCodewords()`, `applyMask()`, `penaltyScore()`, `qrBuildAllCodewords()`, `blocks_data()`, `blocks_ecc()`, `encodeQrCode()`, `base()`, `drawQrCode()`, `qrCodeWidget()`, `id_str()`, `okStatus()` |
| `include/ithaca/view/qr_decode.h` | Bez-zavislostni ISO/IEC 18004 QR dekoder (verze 1..20, ECC L/M/Q/H, Reed-Solomon oprava chyb, Numeric / Alphanumeric / Byte mode) z matice modulu i z rastroveho snimku kamery. | core | any | `QrFullEcc`, `qrFullEccPerBlock()`, `qrFullNumBlocks()`, `QrGfTables`, `QrGfTables()`, `mul()`, `inv()`, `pow2()`, `qrRsCorrectBlock()`, `synd()`, `C()`, `B()`, `omega()`, `qrDecodeFormatWord()`, `qrDecodeDataStream()`, `decodeQrModules()`, `fn_map()`, `raw_cw()`, `blocks()`, `detail::qrDecodeDataStream()`, `decodeQrMatrix()`, `QrFinderCenter`, `qrRatio11311()`, `QrHomography`, `map()`, `decodeQrImageGrayscale()`, `integral()`, `bin()`, `TriadCandidate`, `decodeQrImageRgba()`, `luma()` |
| `include/ithaca/view/spacing.h` | Typograficka rezerva: vnitrni okraj textu v ramecku podle zaobleni rohu (padFor). | – | any | `Inset`, `padFor()` |
| `include/ithaca/view/style.h` | Role barev a pisem (Ink, Font), barva z dat (Rgba, Paint), zarovnani, rohy, kurzor, ikony. | – | any | `Ink`, `Rgba`, `rgba8()`, `Paint`, `data()`, `Font`, `FontSpec`, `FontSpec()`, `Corners` |
| `include/ithaca/view/ui.h` | Kontrakt ovladacich prvku (Ui): okamzity rezim, retezcova id, rozvrzeni, widgety, tabulky, platno, hotove celky. | hooks | gui | `Response`, `Metrics`, `TextStyle`, `ButtonStyle`, `PanelStyle`, `CardStyle`, `ScrollOptions`, `ModalOptions`, `SliderSpec`, `ParamSliderStyle`, `InputTextOptions`, `TableOptions`, `TableColumn`, `SelectableOptions`, `ItemRow`, `ListRange`, `LogLine`, `StepTab`, `ImageStyle`, `PrefsChoice`, `FolderItemInfo`, `FolderBrowserState`, `FolderBrowserEvent`, `ParamPanelOptions`, `ParamPanelEvent`, `JobListAction`, `Ui`, `area()`, `scale()`, `frame()`, `input()`, `metrics()`, `setMouseCursor()`, `place()`, `cursorPos()`, `setCursorPos()`, `sameLine()`, `sameLineAt()`, `newLine()`, `spacing()`, `indent()`, `unindent()`, `setNextWidth()`, `available()`, `textWidth()`, `lineHeight()`, `alignTextToFrame()`, `beginGroup()`, `endGroup()`, `pushId()`, `popId()`, `pushTextScope()`, `popTextScope()`, `focusNext()`, `beginDisabled()`, `endDisabled()`, `beginLocked()`, `endLocked()`, `lastBox()`, `lastHovered()`, `endPanel()`, `endScroll()`, `scrollY()`, `setScrollY()`, `scrollMaxY()`, `setContentHeight()`, `openPopup()`, `beginPopup()`, `endPopup()`, `closePopup()`, `endModal()`, `menuItem()`, `splitter()`, `text()`, `textStyled()`, `textWrapped()`, `eyebrow()`, `hint()`, `bullet()`, `separator()`, `separatorText()`, `hairline()`, `tooltip()`, `brand()`, `textInk()`, `textFont()`, `smallButton()`, `arrowButton()`, `toggle()`, `checkbox()`, `radio()`, `chipRow()`, `chipRowMask()`, `tabBar()`, `segmented()`, `stepTabs()`, `pager()`, `sliderFloat()`, `sliderInt()`, `inputInt()`, `inputFloat()`, `combo()`, `progressBar()`, `lamp()`, `meter()`, `valueField()`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()`, `itemRow()`, `listClip()`, `logView()`, `canvas()`, `backgroundCanvas()`, `pointer()`, `image()`, `imageButton()`, `prefsSwitch()`, `statusBar()`, `jobList()`, `jobBadge()`, `serviceControls()`, `Ui::paramPanel()`, `Ui::jobList()`, `Ui::jobBadge()`, `Ui::serviceControls()` |
| `include/ithaca/view/widgets_ext.h` | Sdilene vysokourovnove widgety nad view::Ui a view::Canvas: DiagnosticBanner (vcetne nezaviratelneho DangerLocked) a StepHeader. | – | gui | `DiagnosticKind`, `DiagnosticBannerOptions`, `DiagnosticBannerResult`, `StepHeaderOptions` |
