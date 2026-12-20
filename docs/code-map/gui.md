# Mapa kódu – ithaca-lib: `gui`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["<b>app.h</b><br/>DisplayInfo<br/>AppSpec<br/>FramePacing<br/>AppServices<br/>setTitle()<br/>requestQuit()<br/>openUrl()<br/>revealInFileManager()<br/>… +32"]:::c54
        n_include_ithaca_gui_camera_h["<b>camera.h</b><br/>CameraPermission<br/>CameraDeviceInfo<br/>CameraCapture<br/>listDevices()<br/>open()<br/>close()<br/>isOpen()<br/>permission()<br/>… +2"]:::c54
        n_include_ithaca_gui_images_h["<b>images.h</b><br/>PixelRect<br/>Images<br/>load()<br/>create()<br/>update()<br/>release()<br/>size()<br/>postUpdate()<br/>… +10"]:::c54
        n_include_ithaca_gui_texts_h["<b>texts.h</b><br/>addLibraryTranslations()<br/>libraryTextKeys()"]:::c54
        n_include_ithaca_gui_theme_h["<b>theme.h</b><br/>ThemeId<br/>setTheme()<br/>currentTheme()<br/>isDarkTheme()<br/>themeKey()<br/>themeLabel()<br/>setUiScale()<br/>uiScale()<br/>… +1"]:::c54
        n_src_gui_app_host_cpp["<b>app_host.cpp</b><br/>ClipboardToken<br/>secureWipeString()<br/>makeClipboardSeed()<br/>computeClipboardToken()<br/>DialogCall<br/>onDialogDone()<br/>SdlDialogs<br/>openFile()<br/>… +57"]:::c54
        n_src_gui_camera_cpp["<b>camera.cpp</b><br/>ensureCameraSubsystemInitialized()<br/>SDL_InitSubSystem()<br/>CameraCapture<br/>CameraCapture::listDevices()<br/>CameraCapture::open()<br/>CameraCapture::close()<br/>CameraCapture::isOpen()<br/>CameraCapture::permission()<br/>… +2"]:::c54
        n_src_gui_dialog_results_h["<b>dialog_results.h</b><br/>DialogResults<br/>begin()<br/>complete()<br/>take()<br/>pending()<br/>Entry"]:::c54
        n_src_gui_fonts_cpp["<b>fonts.cpp</b><br/>readBe16()<br/>readBe32()<br/>isValidStbVectorFont()<br/>loadFirstExistingSystemFont()<br/>cachedTextFallbackFont()<br/>cachedSymbolFallbackFont()<br/>RoleFont<br/>roleIndex()<br/>… +7"]:::c54
        n_src_gui_fonts_h["<b>fonts.h</b><br/>ResolvedFont<br/>computeDisplayUiScale()<br/>computeFontRasterScale()<br/>loadFonts()<br/>applyFontScale()<br/>resolveFont()<br/>measureText()"]:::c54
        n_src_gui_images_cpp["<b>images.cpp</b><br/>Pending<br/>Entry<br/>bytesOf()<br/>copyRows()<br/>ImageStore<br/>ImageStore::load()<br/>create()<br/>ImageStore::create()<br/>… +12"]:::c54
        n_src_gui_imgui_canvas_cpp["<b>imgui_canvas.cpp</b><br/>cornerFlags()<br/>intersect()<br/>ClipScope<br/>Noise<br/>next()<br/>makeGrainImage()<br/>values()<br/>makeBlotImage()<br/>… +46"]:::c54
        n_src_gui_imgui_canvas_h["<b>imgui_canvas.h</b><br/>PointerState<br/>FolderEntry<br/>FolderCache<br/>UiShared<br/>grainTexture()<br/>blotTexture()<br/>releaseBrushTextures()<br/>reportOnce()<br/>… +41"]:::c54
        n_src_gui_imgui_ui_cpp["<b>imgui_ui.cpp</b><br/>resizeString()<br/>ImGuiUi::beginFrame()<br/>ImGuiUi::endFrame()<br/>ImGuiUi::finishCanvases()<br/>ImGuiUi::nextCanvas()<br/>ImGuiUi::area()<br/>ImGuiUi::metrics()<br/>ImGuiUi::setMouseCursor()<br/>… +68"]:::c54
        n_src_gui_imgui_ui_h["<b>imgui_ui.h</b><br/>ImGuiUi<br/>ImGuiUi()<br/>beginFrame()<br/>endFrame()<br/>findBox()<br/>area()<br/>scale()<br/>metrics()<br/>… +114"]:::c54
        n_src_gui_imgui_ui_more_cpp["<b>imgui_ui_more.cpp</b><br/>popupName()<br/>toUnit()<br/>std::clamp()<br/>fromUnit()<br/>drawIcon()<br/>c()<br/>ImGuiUi::lineRowHeight()<br/>ImGuiUi::openPopup()<br/>… +35"]:::c54
        n_src_gui_imgui_ui_util_h["<b>imgui_ui_util.h</b><br/>labelOf()<br/>dirOf()<br/>drawIcon()"]:::c54
        n_src_gui_input_map_h["<b>input_map.h</b><br/>toImGuiKey()<br/>modsFromImGui()<br/>currentMods()<br/>sendModsToImGui()<br/>fillInput()"]:::c54
        n_src_gui_texts_cpp["<b>texts.cpp</b><br/>TextPair<br/>addLibraryTranslations()<br/>libraryTextKeys()"]:::c54
        n_src_gui_theme_cpp["<b>theme.cpp</b><br/>ThemeDef<br/>themeDef()<br/>setTheme()<br/>setUiScale()<br/>themeFromKey()<br/>colorOf()<br/>IM_COL32()<br/>mixRgb()<br/>… +2"]:::c54
        n_src_gui_theme_internal_h["<b>theme_internal.h</b><br/>Palette<br/>palette()<br/>colorOf()<br/>mixRgb()<br/>accentRgb()<br/>applyImGuiStyle()<br/>S()"]:::c54
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c49
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_3d_main_cpp["main.cpp"]:::c53
        n_examples_hello_gui_main_cpp["main.cpp"]:::c53
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_example_gui_cpp["example_gui.cpp"]:::c57
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c57
        n_tests_gui_test_dialogs_theme_cpp["test_dialogs_theme.cpp"]:::c57
        n_tests_gui_test_headless_cpp["test_headless.cpp"]:::c57
        n_tests_gui_test_images_cpp["test_images.cpp"]:::c57
        n_tests_gui_test_input_map_cpp["test_input_map.cpp"]:::c57
        n_tests_gui_test_last_box_cpp["test_last_box.cpp"]:::c57
        n_tests_gui_test_status_texts_cpp["test_status_texts.cpp"]:::c57
        n_tests_gui_test_table_cpp["test_table.cpp"]:::c57
        n_tests_gui_test_widgets_cpp["test_widgets.cpp"]:::c57
        n_tests_gui_test_window_cpp["test_window.cpp"]:::c57
    end
    subgraph n_sg_gui_c["gui_c"]
        n_src_gui_c_api_gui_c_cpp["gui_c.cpp"]:::c58
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c65
        n_include_ithaca_io_image_h["image.h"]:::c65
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c65
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c67
        n_include_ithaca_log_log_h["log.h"]:::c67
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c81
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_memory_renderer_h["memory_renderer.h"]:::c83
        n_include_ithaca_render_renderer_h["renderer.h"]:::c83
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c91
        n_include_ithaca_util_i18n_h["i18n.h"]:::c91
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c91
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_app_h["app.h"]:::c93
        n_include_ithaca_view_canvas_h["canvas.h"]:::c93
        n_include_ithaca_view_dialogs_h["dialogs.h"]:::c93
        n_include_ithaca_view_format_h["format.h"]:::c93
        n_include_ithaca_view_geometry_h["geometry.h"]:::c93
        n_include_ithaca_view_input_h["input.h"]:::c93
        n_include_ithaca_view_spacing_h["spacing.h"]:::c93
        n_include_ithaca_view_style_h["style.h"]:::c93
        n_include_ithaca_view_ui_h["ui.h"]:::c93
    end
    subgraph n_sg_view3d["view3d"]
        n_src_view3d_viewport_cpp["viewport.cpp"]:::c95
    end
    subgraph n_sg_view3d_tests["view3d-tests"]
        n_tests_view3d_test_input_cpp["test_input.cpp"]:::c96
        n_tests_view3d_test_render_cpp["test_render.cpp"]:::c96
        n_tests_view3d_view3d_test_app_h["view3d_test_app.h"]:::c96
    end
    n_examples_hello_3d_main_cpp --> n_include_ithaca_gui_app_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_gui_images_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_gui_app_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_gui_images_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_gui_theme_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_app_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_dialogs_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_input_h
    n_include_ithaca_gui_camera_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_camera_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_view_geometry_h
    n_src_gui_app_host_cpp --> n_include_ithaca_gui_app_h
    n_src_gui_app_host_cpp --> n_include_ithaca_gui_texts_h
    n_src_gui_app_host_cpp --> n_include_ithaca_io_flat_json_h
    n_src_gui_app_host_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_app_host_cpp --> n_include_ithaca_log_app_log_h
    n_src_gui_app_host_cpp --> n_include_ithaca_log_log_h
    n_src_gui_app_host_cpp --> n_include_ithaca_render_memory_renderer_h
    n_src_gui_app_host_cpp --> n_include_ithaca_render_opengl_h
    n_src_gui_app_host_cpp --> n_include_ithaca_util_config_dir_h
    n_src_gui_app_host_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_app_host_cpp --> n_src_gui_dialog_results_h
    n_src_gui_app_host_cpp --> n_src_gui_fonts_h
    n_src_gui_app_host_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_app_host_cpp --> n_src_gui_input_map_h
    n_src_gui_app_host_cpp --> n_src_gui_theme_internal_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_app_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_camera_cpp --> n_include_ithaca_gui_camera_h
    n_src_gui_dialog_results_h --> n_include_ithaca_view_dialogs_h
    n_src_gui_fonts_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_fonts_cpp --> n_src_gui_fonts_h
    n_src_gui_fonts_h --> n_include_ithaca_view_style_h
    n_src_gui_images_cpp --> n_include_ithaca_gui_images_h
    n_src_gui_images_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_images_cpp --> n_include_ithaca_log_log_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_io_image_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_log_log_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_render_opengl_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_util_i18n_h
    n_src_gui_imgui_canvas_cpp --> n_src_gui_fonts_h
    n_src_gui_imgui_canvas_cpp --> n_src_gui_imgui_canvas_h
    n_src_gui_imgui_canvas_cpp --> n_src_gui_input_map_h
    n_src_gui_imgui_canvas_cpp --> n_src_gui_theme_internal_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_gui_images_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_render_renderer_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_view_canvas_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_view_input_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_view_ui_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_view_format_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_fonts_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_imgui_ui_util_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_input_map_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_theme_internal_h
    n_src_gui_imgui_ui_h --> n_include_ithaca_util_i18n_h
    n_src_gui_imgui_ui_h --> n_include_ithaca_view_ui_h
    n_src_gui_imgui_ui_h --> n_src_gui_imgui_canvas_h
    n_src_gui_imgui_ui_more_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_imgui_ui_more_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_imgui_ui_more_cpp --> n_include_ithaca_view_format_h
    n_src_gui_imgui_ui_more_cpp --> n_src_gui_fonts_h
    n_src_gui_imgui_ui_more_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_imgui_ui_more_cpp --> n_src_gui_imgui_ui_util_h
    n_src_gui_imgui_ui_util_h --> n_include_ithaca_util_i18n_h
    n_src_gui_imgui_ui_util_h --> n_include_ithaca_view_geometry_h
    n_src_gui_imgui_ui_util_h --> n_include_ithaca_view_style_h
    n_src_gui_imgui_ui_util_h --> n_src_gui_theme_internal_h
    n_src_gui_input_map_h --> n_include_ithaca_view_input_h
    n_src_gui_texts_cpp --> n_include_ithaca_gui_texts_h
    n_src_gui_texts_cpp --> n_include_ithaca_util_i18n_h
    n_src_gui_theme_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_theme_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_theme_cpp --> n_src_gui_fonts_h
    n_src_gui_theme_cpp --> n_src_gui_theme_internal_h
    n_src_gui_theme_internal_h --> n_include_ithaca_view_style_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_gui_app_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_gui_app_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_dialog_results_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_theme_internal_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_headless_cpp --> n_src_gui_fonts_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_input_map_cpp --> n_src_gui_input_map_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_gui_texts_h
    n_tests_gui_test_table_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_widgets_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_widgets_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_window_cpp --> n_include_ithaca_gui_app_h
    n_tests_view3d_test_input_cpp --> n_include_ithaca_gui_app_h
    n_tests_view3d_test_render_cpp --> n_include_ithaca_gui_app_h
    n_tests_view3d_view3d_test_app_h --> n_include_ithaca_gui_app_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/gui/app.h` | Spusteni aplikace v okne: AppSpec, AppServices, runApp, runHeadless a krokovatelny hostitel AppHost. | core, io, view, render_api | gui | `DisplayInfo`, `AppSpec`, `FramePacing`, `AppServices`, `setTitle()`, `requestQuit()`, `openUrl()`, `revealInFileManager()`, `setClipboardText()`, `setSensitiveClipboardText()`, `setScreenCaptureProtected()`, `dialogs()`, `images()`, `defer()`, `requestScreenshot()`, `setFramePacing()`, `setWindowSize()`, `windowSize()`, `pixelScale()`, `renderer()`, `setFullscreen()`, `runApp()`, `runHeadless()`, `AppHost`, `open()`, `frame()`, `services()`, `lastFrame()`, `framePixelSize()`, `captureFrame()`, `close()`, `lastBox()`, `injectMouseMove()`, `injectMouseButton()`, `injectMouseWheel()`, `injectKey()`, `injectModifiers()`, `injectText()`, `injectCloseRequest()`, `injectDrop()` |
| `include/ithaca/gui/camera.h` | Snimani obrazu z lokalni webkamery (CameraCapture) pro zivy nahled v Ui a offline skenovani QR kodu bez sitovych zavislosti. | core, io | gui | `CameraPermission`, `CameraDeviceInfo`, `CameraCapture`, `listDevices()`, `open()`, `close()`, `isOpen()`, `permission()`, `deviceName()`, `pollFrame()` |
| `include/ithaca/gui/images.h` | Obrazky pro Ui a Canvas (Images): nacteni, zmena za behu i z jineho vlakna s rozpoctem nahravani na snimek. | core, io, view, render_api | gui | `PixelRect`, `Images`, `load()`, `create()`, `update()`, `release()`, `size()`, `postUpdate()`, `postRegion()`, `version()`, `setUploadBudget()`, `wrapTexture()`, `textureOf()`, `UploadReport`, `ImageStore`, `ImageStore()`, `pumpUploads()`, `count()` |
| `include/ithaca/gui/texts.h` | Ceske preklady textu, ktere vypisuje sama knihovna (seznam uloh, odznak uloh, ovladani sluzby, prohlizec slozek, stavy uloh a sluzeb). | – | gui | `addLibraryTranslations()`, `libraryTextKeys()` |
| `include/ithaca/gui/theme.h` | Motivy rozhrani: vyber motivu (ThemeId), klice do predvoleb a dotaz svetly / tmavy. | – | gui | `ThemeId`, `setTheme()`, `currentTheme()`, `isDarkTheme()`, `themeKey()`, `themeLabel()`, `setUiScale()`, `uiScale()`, `themeFromKey()` |
| `src/gui/app_host.cpp` | Okno a smycka aplikace (AppHost, runApp, runHeadless): SDL3, kontext OpenGL 3.3, ImGui, HiDPI meritko, bezpecna schranka, ochrana snimani a snimek okna. | log, util, io, render_api, render | gui | `ClipboardToken`, `secureWipeString()`, `makeClipboardSeed()`, `computeClipboardToken()`, `DialogCall`, `onDialogDone()`, `SdlDialogs`, `openFile()`, `openFolder()`, `saveFile()`, `makeCall()`, `WindowState`, `positionVisible()`, `setNativeWindowCaptureProtection()`, `setNativeSensitiveClipboard()`, `wide()`, `clearNativeClipboard()`, `AppHost`, `clearClipboardNow()`, `clearSensitiveClipboardIfArmed()`, `refreshWindowScales()`, `setTitle()`, `openUrl()`, `revealInFileManager()`, `setFramePacing()`, `setWindowSize()`, `setClipboardText()`, `clipboardText()`, `setSensitiveClipboardText()`, `setScreenCaptureProtected()`, `isScreenCaptureProtected()`, `defer()`, `requestScreenshot()`, `windowSize()`, `displays()`, `isFullscreen()`, `setFullscreen()`, `openWindow()`, `openHeadless()`, `loadWindowState()`, `saveWindowState()`, `pollEvents()`, `capture()`, `close()`, `AppHost::Impl::loadWindowState()`, `AppHost::Impl::saveWindowState()`, `AppHost::Impl::openWindow()`, `okStatus()`, `AppHost::Impl::openHeadless()`, `AppHost::Impl::pollEvents()`, `AppHost::Impl::capture()`, `makeError()`, `AppHost::Impl::close()`, `AppHost::open()`, `host()`, `AppHost::frame()`, `AppHost::framePixelSize()`, `AppHost::lastBox()`, `AppHost::injectMouseButton()`, `AppHost::injectKey()`, `AppHost::injectModifiers()`, `AppHost::injectDrop()`, `positiveInt()`, `runApp()`, `runHeadless()` |
| `src/gui/camera.cpp` | Implementace CameraCapture nad SDL3 SDL_Camera s automatickou konverzi do RGBA8 pro zivy nahled a offline dekodovani QR kodu. | – | gui | `ensureCameraSubsystemInitialized()`, `SDL_InitSubSystem()`, `CameraCapture`, `CameraCapture::listDevices()`, `CameraCapture::open()`, `CameraCapture::close()`, `CameraCapture::isOpen()`, `CameraCapture::permission()`, `CameraCapture::deviceName()`, `CameraCapture::pollFrame()` |
| `src/gui/dialog_results.h` | Uloziste vysledku asynchronnich dialogu: cislo dialogu, dokonceni z libovolneho vlakna, vyzvednuti prave jednou. | view | any | `DialogResults`, `begin()`, `complete()`, `take()`, `pending()`, `Entry` |
| `src/gui/fonts.cpp` | Zabudovana pisma (Inter, JetBrains Mono, Barlow Condensed), rozsirene rozsahy Unicode (latinka A/B, cyrilice, symboly), systemovy fallback font OS a tabulka roli pisem. | – | gui | `readBe16()`, `readBe32()`, `isValidStbVectorFont()`, `loadFirstExistingSystemFont()`, `cachedTextFallbackFont()`, `cachedSymbolFallbackFont()`, `RoleFont`, `roleIndex()`, `computeDisplayUiScale()`, `std::clamp()`, `computeFontRasterScale()`, `loadFonts()`, `applyFontScale()`, `resolveFont()`, `measureText()` |
| `src/gui/fonts.h` | Vnitrni cast pisem: nacteni zabudovanych pisem a systemoveho fallbacku do atlasu ImGui, vypocet HiDPI meritka a prevod role pisma (FontSpec). | view | gui | `ResolvedFont`, `computeDisplayUiScale()`, `computeFontRasterScale()`, `loadFonts()`, `applyFontScale()`, `resolveFont()`, `measureText()` |
| `src/gui/images.cpp` | ImageStore: obrazky nad rendererem a fronta aktualizaci z jinych vlaken s rozpoctem na snimek. | log, io | gui | `Pending`, `Entry`, `bytesOf()`, `copyRows()`, `ImageStore`, `ImageStore::load()`, `create()`, `ImageStore::create()`, `ImageStore::wrapTexture()`, `ImageStore::update()`, `okStatus()`, `ImageStore::release()`, `ImageStore::size()`, `ImageStore::postUpdate()`, `lock()`, `ImageStore::postRegion()`, `ImageStore::version()`, `ImageStore::setUploadBudget()`, `ImageStore::pumpUploads()`, `ImageStore::textureOf()` |
| `src/gui/imgui_canvas.cpp` | Implementace view::Canvas nad kreslicim seznamem ImGui, spolecna oblast ukazatele a textury stetce. | log, util, io, render | gui | `cornerFlags()`, `intersect()`, `ClipScope`, `Noise`, `next()`, `makeGrainImage()`, `values()`, `makeBlotImage()`, `alpha()`, `UiShared::reportOnce()`, `UiShared::notImplemented()`, `UiShared::textureOf()`, `UiShared::grainTexture()`, `UiShared::blotTexture()`, `UiShared::releaseBrushTextures()`, `pointerArea()`, `ImGuiCanvas::begin()`, `ImGuiCanvas::finish()`, `ImGuiCanvas::clipBox()`, `ImGuiCanvas::line()`, `ImGuiCanvas::polyline()`, `ImGuiCanvas::fill()`, `ImGuiCanvas::rect()`, `ImGuiCanvas::frame()`, `ImGuiCanvas::disc()`, `ImGuiCanvas::circle()`, `ImGuiCanvas::triangle()`, `ImGuiCanvas::bezier()`, `ImGuiCanvas::bezierCubic()`, `ImGuiCanvas::arc()`, `ImGuiCanvas::gradient()`, `ImGuiCanvas::lines()`, `ImGuiCanvas::image()`, `uv0()`, `uv1()`, `ImGuiCanvas::imageTiled()`, `clip_scope()`, `ImGuiCanvas::popClip()`, `ImGuiCanvas::setLayer()`, `ImGuiCanvas::glow()`, `ImGuiCanvas::shadow()`, `ImGuiCanvas::grain()`, `paint()`, `ImGuiCanvas::paper()`, `ImGuiCanvas::text()`, `ImGuiCanvas::textWidth()`, `measureText()`, `ImGuiCanvas::textFit()`, `ImGuiCanvas::plotFrame()`, `inner()`, `ImGuiCanvas::plotCurve()`, `ImGuiCanvas::pointer()`, `ImGuiCanvas::tapped()`, `ImGuiCanvas::dragged()` |
| `src/gui/imgui_canvas.h` | Vnitrni cast implementace view::Canvas nad ImGui a stav sdileny mezi Ui a platny (vstup, obrazky, hlaseni neimplementovanych funkci). | view, render_api | gui | `PointerState`, `FolderEntry`, `FolderCache`, `UiShared`, `grainTexture()`, `blotTexture()`, `releaseBrushTextures()`, `reportOnce()`, `textureOf()`, `pointerArea()`, `ImGuiCanvas`, `begin()`, `clipBox()`, `finish()`, `scale()`, `line()`, `polyline()`, `fill()`, `rect()`, `frame()`, `disc()`, `circle()`, `triangle()`, `bezier()`, `bezierCubic()`, `arc()`, `gradient()`, `lines()`, `mesh()`, `image()`, `imageTiled()`, `pushClip()`, `popClip()`, `setLayer()`, `glow()`, `shadow()`, `grain()`, `paper()`, `text()`, `textWidth()`, `lineHeight()`, `textFit()`, `label()`, `plotFrame()`, `plotRadius()`, `plotCurve()`, `pointer()`, `tapped()`, `dragged()` |
| `src/gui/imgui_ui.cpp` | Implementace view::Ui nad Dear ImGui: prostredi, rozvrzeni, kontejnery, text, tlacitka, hodnoty, tabulky, platno, obrazky. | view | gui | `resizeString()`, `ImGuiUi::beginFrame()`, `ImGuiUi::endFrame()`, `ImGuiUi::finishCanvases()`, `ImGuiUi::nextCanvas()`, `ImGuiUi::area()`, `ImGuiUi::metrics()`, `ImGuiUi::setMouseCursor()`, `ImGuiUi::cursorPos()`, `ImGuiUi::spacing()`, `ImGui::Dummy()`, `ImGuiUi::available()`, `ImGuiUi::textWidth()`, `measureText()`, `ImGuiUi::alignTextToFrame()`, `ImGuiUi::endGroup()`, `ImGuiUi::pushId()`, `ImGuiUi::popId()`, `ImGuiUi::pushItemId()`, `ImGuiUi::pathOf()`, `ImGuiUi::recordBox()`, `ImGuiUi::recordPart()`, `ImGuiUi::findBox()`, `ImGuiUi::pushTextScope()`, `ImGuiUi::popTextScope()`, `ImGuiUi::beginLocked()`, `ImGuiUi::endLocked()`, `ImGuiUi::nextListRow()`, `ImGuiUi::prepareItem()`, `size()`, `ImGuiUi::finishItem()`, `ImGuiUi::rememberBox()`, `ImGuiUi::beginPanel()`, `ImGuiUi::endPanel()`, `ImGuiUi::card()`, `ImGuiUi::beginScroll()`, `ImGuiUi::endScroll()`, `ImGuiUi::setContentHeight()`, `ImGuiUi::drawText()`, `ImGuiUi::text()`, `ImGuiUi::textStyled()`, `ImGuiUi::textWrapped()`, `ImGuiUi::textFit()`, `ImGuiUi::eyebrow()`, `ImGuiUi::hint()`, `ImGuiUi::bullet()`, `ImGuiUi::hairline()`, `ImGuiUi::tooltip()`, `ImGuiUi::brand()`, `ImGuiUi::smallButton()`, `finishItem()`, `ImGuiUi::arrowButton()`, `ImGuiUi::toggle()`, `pill_lo()`, `pill_hi()`, `ImGuiUi::checkbox()`, `ImGuiUi::radio()`, `ImGuiUi::segmented()`, `ImGuiUi::pager()`, `ImGuiUi::inputText()`, `ImGuiUi::inputTextMultiline()`, `ImGuiUi::inputInt()`, `ImGuiUi::inputFloat()`, `ImGuiUi::combo()`, `ImGuiUi::progressBar()`, `ImGuiUi::meter()`, `ImGuiUi::valueField()`, `hi()`, `ImGuiUi::beginTable()`, `ImGuiUi::tableColumn()`, `ImGui::TableSetupColumn()`, `ImGuiUi::endTable()`, `ImGuiUi::selectable()`, `ImGuiUi::canvas()`, `ImGuiUi::pointer()`, `points()` |
| `src/gui/imgui_ui.h` | Vnitrni deklarace implementace view::Ui nad ImGui (ImGuiUi). | util, view | gui | `ImGuiUi`, `ImGuiUi()`, `beginFrame()`, `endFrame()`, `findBox()`, `area()`, `scale()`, `metrics()`, `setMouseCursor()`, `place()`, `cursorPos()`, `setCursorPos()`, `sameLine()`, `sameLineAt()`, `newLine()`, `spacing()`, `indent()`, `unindent()`, `setNextWidth()`, `available()`, `textWidth()`, `lineHeight()`, `alignTextToFrame()`, `beginGroup()`, `endGroup()`, `pushId()`, `popId()`, `pushTextScope()`, `popTextScope()`, `focusNext()`, `beginDisabled()`, `endDisabled()`, `beginLocked()`, `endLocked()`, `beginPanel()`, `endPanel()`, `card()`, `beginScroll()`, `endScroll()`, `scrollY()`, `setScrollY()`, `scrollMaxY()`, `setContentHeight()`, `openPopup()`, `beginPopup()`, `endPopup()`, `closePopup()`, `beginModal()`, `endModal()`, `menuItem()`, `splitter()`, `text()`, `textStyled()`, `textWrapped()`, `textFit()`, `eyebrow()`, `hint()`, `bullet()`, `separator()`, `separatorText()`, `hairline()`, `tooltip()`, `brand()`, `button()`, `smallButton()`, `arrowButton()`, `iconButton()`, `toggle()`, `checkbox()`, `radio()`, `chipRow()`, `chipRowMask()`, `tabBar()`, `segmented()`, `stepTabs()`, `pager()`, `sliderFloat()`, `sliderInt()`, `inputText()`, `inputTextMultiline()`, `inputInt()`, `inputFloat()`, `combo()`, `progressBar()`, `lamp()`, `meter()`, `valueField()`, `beginTable()`, `tableColumn()`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()`, `selectable()`, `itemRow()`, `listClip()`, `logView()`, `canvas()`, `backgroundCanvas()`, `pointer()`, `image()`, `imageStyled()`, `imageButton()`, `prefsSwitch()`, `statusBar()`, `SliderCore`, `sliderCore()`, `chips()`, `drawImage()`, `lineRowHeight()`, `nextListRow()`, `prepareItem()`, `finishItem()`, `rememberBox()`, `drawText()`, `finishCanvases()`, `nextCanvas()`, `pushItemId()`, `pathOf()`, `recordBox()`, `recordPart()`, `ListState` |
| `src/gui/imgui_ui_more.cpp` | Druha cast implementace view::Ui nad ImGui: popupy, modal, tahlo, ikony, chipy, zalozky, kroky workflow, posuvniky, seznamy, log, obrazky, hotove celky. | util, view | gui | `popupName()`, `toUnit()`, `std::clamp()`, `fromUnit()`, `drawIcon()`, `c()`, `ImGuiUi::lineRowHeight()`, `ImGuiUi::openPopup()`, `ImGuiUi::beginPopup()`, `ImGuiUi::endPopup()`, `ImGuiUi::closePopup()`, `ImGuiUi::beginModal()`, `ImGuiUi::endModal()`, `ImGuiUi::menuItem()`, `ImGuiUi::splitter()`, `ImGuiUi::button()`, `finishItem()`, `ImGuiUi::iconButton()`, `ImGuiUi::chips()`, `ImGuiUi::chipRow()`, `chips()`, `ImGuiUi::chipRowMask()`, `ImGuiUi::tabBar()`, `ImGuiUi::stepTabs()`, `ImGuiUi::sliderCore()`, `hi()`, `std::snprintf()`, `ImGuiUi::sliderFloat()`, `sliderCore()`, `ImGuiUi::sliderInt()`, `ImGuiUi::lamp()`, `center()`, `ImGuiUi::itemRow()`, `ImGuiUi::listClip()`, `ImGuiUi::logView()`, `ImGuiUi::drawImage()`, `uv0()`, `uv1()`, `ImGuiUi::image()`, `ImGuiUi::imageStyled()`, `ImGuiUi::imageButton()`, `ImGuiUi::prefsSwitch()`, `ImGuiUi::statusBar()` |
| `src/gui/imgui_ui_util.h` | Drobne pomucky sdilene soubory implementace view::Ui: prevody typu, popisek s pevnym id, barvy se stylem, kresleni ikon. | util, view | gui | `labelOf()`, `dirOf()`, `drawIcon()` |
| `src/gui/input_map.h` | Prevod klaves kontraktu (view::Key) na klavesy ImGui a zpet naplneni view::Input ze stavu ImGui. | view | gui | `toImGuiKey()`, `modsFromImGui()`, `currentMods()`, `sendModsToImGui()`, `fillInput()` |
| `src/gui/texts.cpp` | Tabulka vychozich ceskych prekladu textu knihovny (viz gui/texts.h). | util | gui | `TextPair`, `addLibraryTranslations()`, `libraryTextKeys()` |
| `src/gui/theme.cpp` | Tabulka motivu (N1..M4 a 8 klidnych produkcnich motivu), prevod roli barev a styl ovladacu ImGui. | view | gui | `ThemeDef`, `themeDef()`, `setTheme()`, `setUiScale()`, `themeFromKey()`, `colorOf()`, `IM_COL32()`, `mixRgb()`, `accentRgb()`, `applyImGuiStyle()` |
| `src/gui/theme_internal.h` | Vnitrni cast motivu: paleta, prevod roli barev (Ink, Paint) na barvu ImGui a styl ovladacu. | view | gui | `Palette`, `palette()`, `colorOf()`, `mixRgb()`, `accentRgb()`, `applyImGuiStyle()`, `S()` |
