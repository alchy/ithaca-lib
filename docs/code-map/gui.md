# Mapa kódu – ithaca-lib: `gui`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["<b>app.h</b><br/>DisplayInfo<br/>AppSpec<br/>FramePacing<br/>AppServices<br/>setTitle()<br/>requestQuit()<br/>openUrl()<br/>revealInFileManager()<br/>… +35"]:::c58
        n_include_ithaca_gui_embedded_view_h["<b>embedded_view.h</b><br/>NativeViewHandle<br/>EmbeddedViewSpec<br/>EmbeddedView<br/>detach()<br/>isAttached()<br/>setSize()<br/>setPixelScale()<br/>setPaused()<br/>… +16"]:::c58
        n_include_ithaca_gui_fake_system_port_h["<b>fake_system_port.h</b><br/>FakeSystemPort<br/>setLocked()<br/>showTray()<br/>showNotification()<br/>takeEvents()"]:::c58
        n_include_ithaca_gui_images_h["<b>images.h</b><br/>PixelRect<br/>Images<br/>load()<br/>create()<br/>update()<br/>release()<br/>size()<br/>postUpdate()<br/>… +10"]:::c58
        n_include_ithaca_gui_system_h["<b>system.h</b><br/>TrayMenuItem<br/>TrayIcon<br/>NotificationPrivacy<br/>Notification<br/>SystemNotification<br/>SystemEventKind<br/>SystemEvent<br/>SystemState<br/>… +7"]:::c58
        n_include_ithaca_gui_texts_h["<b>texts.h</b><br/>addLibraryTranslations()<br/>libraryTextKeys()"]:::c58
        n_include_ithaca_gui_theme_h["<b>theme.h</b><br/>ThemeId<br/>calmThemeIndex()<br/>themeDisplayName()<br/>setTheme()<br/>currentTheme()<br/>isDarkTheme()<br/>themeKey()<br/>themeLabel()<br/>… +3"]:::c58
        n_src_gui_app_host_cpp["<b>app_host.cpp</b><br/>DialogCall<br/>onDialogDone()<br/>SdlDialogs<br/>openFile()<br/>openFolder()<br/>saveFile()<br/>makeCall()<br/>WindowState<br/>… +55"]:::c58
        n_src_gui_d3d11_renderer_cpp["<b>d3d11_renderer.cpp</b><br/>ComPtr<br/>reset()<br/>put()<br/>fromBorrow()<br/>imageBytes()<br/>expandToRgba8()<br/>out()<br/>makeSampler()<br/>… +24"]:::c58
        n_src_gui_d3d11_renderer_h["<b>d3d11_renderer.h</b><br/>d3d11TargetRtv()"]:::c58
        n_src_gui_dialog_results_h["<b>dialog_results.h</b><br/>DialogResults<br/>begin()<br/>complete()<br/>take()<br/>pending()<br/>Entry"]:::c58
        n_src_gui_embedded_view_macos_mm["<b>embedded_view_macos.mm</b><br/>millisecondsSince()<br/>toNs()<br/>fromNs()<br/>readPasteboardText()<br/>writePasteboardText()<br/>macKeyCodeToImGuiKey()<br/>syncModifiersFromFlags()<br/>cursorForImGui()<br/>… +53"]:::c58
        n_src_gui_embedded_view_stub_cpp["<b>embedded_view_stub.cpp</b><br/>isValidEmbeddedAppId()<br/>StubDialogs<br/>StubImages<br/>load()<br/>create()<br/>update()<br/>wrapTexture()<br/>StubServices<br/>… +5"]:::c58
        n_src_gui_embedded_view_windows_cpp["<b>embedded_view_windows.cpp</b><br/>millisecondsSince()<br/>ComPtr<br/>reset()<br/>put()<br/>utf8ToWide()<br/>out()<br/>wideToUtf8()<br/>currentModuleInstance()<br/>… +55"]:::c58
        n_src_gui_fonts_cpp["<b>fonts.cpp</b><br/>roleIndex()<br/>loadFonts()<br/>applyFontScale()<br/>resolveFont()<br/>measureText()"]:::c58
        n_src_gui_fonts_h["<b>fonts.h</b><br/>ResolvedFont<br/>loadFonts()<br/>applyFontScale()<br/>resolveFont()<br/>measureText()"]:::c58
        n_src_gui_gui_context_cpp["<b>gui_context.cpp</b><br/>fallbackState()<br/>activeGuiContextState()<br/>prev_imgui_()"]:::c58
        n_src_gui_gui_context_h["<b>gui_context.h</b><br/>RoleFont<br/>GuiContextState<br/>activeGuiContextState()<br/>ScopedGuiContext"]:::c58
        n_src_gui_images_cpp["<b>images.cpp</b><br/>Pending<br/>Entry<br/>bytesOf()<br/>copyRows()<br/>ImageStore<br/>ImageStore::load()<br/>create()<br/>ImageStore::create()<br/>… +12"]:::c58
        n_src_gui_imgui_canvas_cpp["<b>imgui_canvas.cpp</b><br/>cornerFlags()<br/>intersect()<br/>ClipScope<br/>Noise<br/>next()<br/>makeGrainImage()<br/>values()<br/>makeBlotImage()<br/>… +46"]:::c58
        n_src_gui_imgui_canvas_h["<b>imgui_canvas.h</b><br/>PointerState<br/>FolderEntry<br/>FolderCache<br/>UiShared<br/>grainTexture()<br/>blotTexture()<br/>releaseBrushTextures()<br/>reportOnce()<br/>… +41"]:::c58
        n_src_gui_imgui_ui_cpp["<b>imgui_ui.cpp</b><br/>resizeString()<br/>ImGuiUi::beginFrame()<br/>ImGuiUi::endFrame()<br/>ImGuiUi::finishCanvases()<br/>ImGuiUi::nextCanvas()<br/>ImGuiUi::area()<br/>ImGuiUi::metrics()<br/>ImGuiUi::setMouseCursor()<br/>… +68"]:::c58
        n_src_gui_imgui_ui_h["<b>imgui_ui.h</b><br/>ImGuiUi<br/>ImGuiUi()<br/>beginFrame()<br/>endFrame()<br/>findBox()<br/>area()<br/>scale()<br/>metrics()<br/>… +114"]:::c58
        n_src_gui_imgui_ui_more_cpp["<b>imgui_ui_more.cpp</b><br/>popupName()<br/>toUnit()<br/>std::clamp()<br/>fromUnit()<br/>drawIcon()<br/>c()<br/>ImGuiUi::lineRowHeight()<br/>ImGuiUi::openPopup()<br/>… +35"]:::c58
        n_src_gui_imgui_ui_util_h["<b>imgui_ui_util.h</b><br/>labelOf()<br/>dirOf()<br/>drawIcon()"]:::c58
        n_src_gui_input_map_h["<b>input_map.h</b><br/>toImGuiKey()<br/>modsFromImGui()<br/>currentMods()<br/>sendModsToImGui()<br/>fillInput()"]:::c58
        n_src_gui_metal_renderer_h["<b>metal_renderer.h</b><br/>createMetalRenderer()<br/>metalTargetTexture()"]:::c58
        n_src_gui_metal_renderer_mm["<b>metal_renderer.mm</b><br/>imageBytes()<br/>convertToRgba8()<br/>makeTexture2D()<br/>MetalTexture<br/>MetalTarget<br/>MetalRenderer<br/>createTexture()<br/>updateTexture()<br/>… +20"]:::c58
        n_src_gui_system_macos_mm["<b>system_macos.mm</b><br/>EventQueue<br/>toNs()<br/>fromNs()<br/>makeImage()<br/>MacSystemPort<br/>showTray()<br/>hideTray()<br/>showNotification()<br/>… +4"]:::c58
        n_src_gui_system_ports_cpp["<b>system_ports.cpp</b><br/>NullSystemPort<br/>showNotification()<br/>validateTrayIcon()<br/>okStatus()<br/>applyNotificationPrivacy()"]:::c58
        n_src_gui_system_ports_h["<b>system_ports.h</b><br/>makeNativeSystemPort()<br/>makeNullSystemPort()<br/>activateCurrentProcessWindow()<br/>setProcessApplicationIcon()<br/>validateTrayIcon()<br/>applyNotificationPrivacy()"]:::c58
        n_src_gui_system_windows_cpp["<b>system_windows.cpp</b><br/>toWide()<br/>out()<br/>copyField()<br/>makeIcon()<br/>WindowsSystemPort<br/>showTray()<br/>hideTray()<br/>showNotification()<br/>… +10"]:::c58
        n_src_gui_texts_cpp["<b>texts.cpp</b><br/>TextPair<br/>addLibraryTranslations()<br/>libraryTextKeys()"]:::c58
        n_src_gui_theme_cpp["<b>theme.cpp</b><br/>ThemeDef<br/>themeDef()<br/>setTheme()<br/>setUiScale()<br/>themeDisplayName()<br/>themeFromKey()<br/>colorOf()<br/>IM_COL32()<br/>… +3"]:::c58
        n_src_gui_theme_internal_h["<b>theme_internal.h</b><br/>Palette<br/>palette()<br/>colorOf()<br/>mixRgb()<br/>accentRgb()<br/>applyImGuiStyle()<br/>S()"]:::c58
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_3d_main_cpp["main.cpp"]:::c57
        n_examples_hello_gui_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_example_gui_cpp["example_gui.cpp"]:::c61
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c61
        n_tests_gui_test_dialogs_theme_cpp["test_dialogs_theme.cpp"]:::c61
        n_tests_gui_test_embedded_view_cpp["test_embedded_view.cpp"]:::c61
        n_tests_gui_test_headless_cpp["test_headless.cpp"]:::c61
        n_tests_gui_test_images_cpp["test_images.cpp"]:::c61
        n_tests_gui_test_input_map_cpp["test_input_map.cpp"]:::c61
        n_tests_gui_test_last_box_cpp["test_last_box.cpp"]:::c61
        n_tests_gui_test_status_texts_cpp["test_status_texts.cpp"]:::c61
        n_tests_gui_test_system_cpp["test_system.cpp"]:::c61
        n_tests_gui_test_table_cpp["test_table.cpp"]:::c61
        n_tests_gui_test_widgets_cpp["test_widgets.cpp"]:::c61
        n_tests_gui_test_window_cpp["test_window.cpp"]:::c61
    end
    subgraph n_sg_gui_c["gui_c"]
        n_src_gui_c_api_gui_c_cpp["gui_c.cpp"]:::c62
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c69
        n_include_ithaca_io_image_h["image.h"]:::c69
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c71
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c87
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_memory_renderer_h["memory_renderer.h"]:::c89
        n_include_ithaca_render_renderer_h["renderer.h"]:::c89
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c97
        n_include_ithaca_util_i18n_h["i18n.h"]:::c97
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c97
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_app_h["app.h"]:::c99
        n_include_ithaca_view_canvas_h["canvas.h"]:::c99
        n_include_ithaca_view_dialogs_h["dialogs.h"]:::c99
        n_include_ithaca_view_format_h["format.h"]:::c99
        n_include_ithaca_view_geometry_h["geometry.h"]:::c99
        n_include_ithaca_view_input_h["input.h"]:::c99
        n_include_ithaca_view_spacing_h["spacing.h"]:::c99
        n_include_ithaca_view_style_h["style.h"]:::c99
        n_include_ithaca_view_ui_h["ui.h"]:::c99
    end
    subgraph n_sg_view3d["view3d"]
        n_src_view3d_viewport_cpp["viewport.cpp"]:::c101
    end
    subgraph n_sg_view3d_tests["view3d-tests"]
        n_tests_view3d_test_input_cpp["test_input.cpp"]:::c102
        n_tests_view3d_test_render_cpp["test_render.cpp"]:::c102
        n_tests_view3d_view3d_test_app_h["view3d_test_app.h"]:::c102
    end
    n_examples_hello_3d_main_cpp --> n_include_ithaca_gui_app_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_gui_images_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_gui_app_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_gui_images_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_gui_system_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_gui_theme_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_app_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_dialogs_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_view_input_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_gui_app_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_gui_theme_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_view_app_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_view_input_h
    n_include_ithaca_gui_fake_system_port_h --> n_include_ithaca_gui_system_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_gui_system_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_system_h --> n_include_ithaca_io_image_h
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
    n_src_gui_app_host_cpp --> n_src_gui_gui_context_h
    n_src_gui_app_host_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_app_host_cpp --> n_src_gui_input_map_h
    n_src_gui_app_host_cpp --> n_src_gui_system_ports_h
    n_src_gui_app_host_cpp --> n_src_gui_theme_internal_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_app_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_core_result_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_io_image_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_log_log_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_d3d11_renderer_cpp --> n_src_gui_d3d11_renderer_h
    n_src_gui_d3d11_renderer_h --> n_include_ithaca_core_result_h
    n_src_gui_d3d11_renderer_h --> n_include_ithaca_io_image_h
    n_src_gui_d3d11_renderer_h --> n_include_ithaca_render_renderer_h
    n_src_gui_dialog_results_h --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_core_result_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_gui_embedded_view_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_gui_images_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_gui_texts_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_gui_theme_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_io_image_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_io_native_vfs_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_log_log_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_render_renderer_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_util_config_dir_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_util_utf8_path_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_app_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_geometry_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_view_input_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_dialog_results_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_fonts_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_gui_context_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_imgui_ui_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_input_map_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_metal_renderer_h
    n_src_gui_embedded_view_macos_mm --> n_src_gui_theme_internal_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_core_result_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_gui_embedded_view_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_gui_images_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_io_image_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_render_memory_renderer_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_view_app_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_core_result_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_gui_embedded_view_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_gui_texts_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_io_image_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_log_log_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_util_config_dir_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_view_app_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_view_dialogs_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_view_input_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_d3d11_renderer_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_dialog_results_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_fonts_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_gui_context_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_input_map_h
    n_src_gui_embedded_view_windows_cpp --> n_src_gui_theme_internal_h
    n_src_gui_fonts_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_fonts_cpp --> n_src_gui_fonts_h
    n_src_gui_fonts_cpp --> n_src_gui_gui_context_h
    n_src_gui_fonts_h --> n_include_ithaca_view_style_h
    n_src_gui_gui_context_cpp --> n_src_gui_gui_context_h
    n_src_gui_gui_context_h --> n_include_ithaca_gui_theme_h
    n_src_gui_gui_context_h --> n_include_ithaca_view_style_h
    n_src_gui_images_cpp --> n_include_ithaca_gui_images_h
    n_src_gui_images_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_images_cpp --> n_include_ithaca_log_log_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_io_image_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_log_log_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_render_renderer_h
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
    n_src_gui_metal_renderer_h --> n_include_ithaca_core_result_h
    n_src_gui_metal_renderer_h --> n_include_ithaca_io_image_h
    n_src_gui_metal_renderer_h --> n_include_ithaca_render_renderer_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_core_result_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_io_image_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_log_log_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_render_renderer_h
    n_src_gui_metal_renderer_mm --> n_src_gui_metal_renderer_h
    n_src_gui_system_macos_mm --> n_include_ithaca_log_log_h
    n_src_gui_system_macos_mm --> n_src_gui_system_ports_h
    n_src_gui_system_ports_cpp --> n_src_gui_system_ports_h
    n_src_gui_system_ports_h --> n_include_ithaca_core_result_h
    n_src_gui_system_ports_h --> n_include_ithaca_gui_system_h
    n_src_gui_system_windows_cpp --> n_include_ithaca_log_log_h
    n_src_gui_system_windows_cpp --> n_src_gui_system_ports_h
    n_src_gui_texts_cpp --> n_include_ithaca_gui_texts_h
    n_src_gui_texts_cpp --> n_include_ithaca_util_i18n_h
    n_src_gui_theme_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_theme_cpp --> n_include_ithaca_util_i18n_h
    n_src_gui_theme_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_theme_cpp --> n_src_gui_fonts_h
    n_src_gui_theme_cpp --> n_src_gui_gui_context_h
    n_src_gui_theme_cpp --> n_src_gui_theme_internal_h
    n_src_gui_theme_internal_h --> n_include_ithaca_view_style_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_gui_app_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_gui_app_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_gui_texts_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_dialog_results_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_theme_internal_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_gui_embedded_view_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_test_input_map_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_input_map_cpp --> n_src_gui_input_map_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_gui_texts_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_gui_fake_system_port_h
    n_tests_gui_test_system_cpp --> n_src_gui_system_ports_h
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
| `include/ithaca/gui/app.h` | Spusteni aplikace v okne: AppSpec, AppServices (vcetne ikony v oznamovaci oblasti, notifikaci a udalosti relace OS), runApp, runHeadless a krokovatelny hostitel AppHost. | core, io, view, render_api | gui | `DisplayInfo`, `AppSpec`, `FramePacing`, `AppServices`, `setTitle()`, `requestQuit()`, `openUrl()`, `revealInFileManager()`, `setClipboardText()`, `setSensitiveClipboardText()`, `setScreenCaptureProtected()`, `dialogs()`, `images()`, `defer()`, `requestScreenshot()`, `setFramePacing()`, `setWindowSize()`, `windowSize()`, `pixelScale()`, `renderer()`, `setFullscreen()`, `setTrayIcon()`, `showNotification()`, `runApp()`, `runHeadless()`, `AppHost`, `open()`, `frame()`, `services()`, `lastFrame()`, `framePixelSize()`, `captureFrame()`, `close()`, `lastBox()`, `injectMouseMove()`, `injectMouseButton()`, `injectMouseWheel()`, `injectKey()`, `injectModifiers()`, `injectText()`, `injectCloseRequest()`, `injectDrop()`, `injectSystemEvent()` |
| `include/ithaca/gui/embedded_view.h` | Vlozene graficke rozhrani do ciziho nativniho okna (DAW pluginy AUv3 / AU / VST3): NativeViewHandle, EmbeddedViewSpec a EmbeddedView. | core, io, view, render_api | gui | `NativeViewHandle`, `EmbeddedViewSpec`, `EmbeddedView`, `detach()`, `isAttached()`, `setSize()`, `setPixelScale()`, `setPaused()`, `isPaused()`, `renderFrame()`, `services()`, `renderer()`, `lastFrame()`, `framePixelSize()`, `captureFrame()`, `lastBox()`, `injectMouseMove()`, `injectMouseButton()`, `injectMouseWheel()`, `injectKey()`, `injectModifiers()`, `injectText()`, `injectDrop()`, `injectSystemEvent()` |
| `include/ithaca/gui/fake_system_port.h` | Falesny port systemove integrace pro testy: zaznamena ikonu a notifikace, ktere by sly do OS, a vyda podstrcene udalosti, necinnost a zamceni relace. | – | gui | `FakeSystemPort`, `setLocked()`, `showTray()`, `showNotification()`, `takeEvents()` |
| `include/ithaca/gui/images.h` | Obrazky pro Ui a Canvas (Images): nacteni, zmena za behu i z jineho vlakna s rozpoctem nahravani na snimek. | core, io, view, render_api | gui | `PixelRect`, `Images`, `load()`, `create()`, `update()`, `release()`, `size()`, `postUpdate()`, `postRegion()`, `version()`, `setUploadBudget()`, `wrapTexture()`, `textureOf()`, `UploadReport`, `ImageStore`, `ImageStore()`, `pumpUploads()`, `count()` |
| `include/ithaca/gui/system.h` | Systemova integrace okna: ikona v oznamovaci oblasti, lokalni notifikace se skrytim textu, udalosti okna a relace OS, necinnost uzivatele; port SystemPort pro adaptery OS a testy. | core, io | gui | `TrayMenuItem`, `TrayIcon`, `NotificationPrivacy`, `Notification`, `SystemNotification`, `SystemEventKind`, `SystemEvent`, `SystemState`, `SystemPort`, `showTray()`, `hideTray()`, `showNotification()`, `userIdleMilliseconds()`, `sessionLocked()`, `takeEvents()` |
| `include/ithaca/gui/texts.h` | Ceske preklady textu, ktere vypisuje sama knihovna (seznam uloh, odznak uloh, ovladani sluzby, prohlizec slozek, stavy uloh a sluzeb). | – | gui | `addLibraryTranslations()`, `libraryTextKeys()` |
| `include/ithaca/gui/theme.h` | Motivy rozhrani: vyber motivu (ThemeId), klice do predvoleb a dotaz svetly / tmavy. | – | gui | `ThemeId`, `calmThemeIndex()`, `themeDisplayName()`, `setTheme()`, `currentTheme()`, `isDarkTheme()`, `themeKey()`, `themeLabel()`, `setUiScale()`, `uiScale()`, `themeFromKey()` |
| `src/gui/app_host.cpp` | Okno a smycka aplikace (AppHost, runApp, runHeadless): SDL3, kontext OpenGL 3.3, ImGui, sluzby okna vcetne systemove integrace, snimek okna. | log, util, io, render_api, render | gui | `DialogCall`, `onDialogDone()`, `SdlDialogs`, `openFile()`, `openFolder()`, `saveFile()`, `makeCall()`, `WindowState`, `positionVisible()`, `setNativeWindowCaptureProtection()`, `markNativeClipboardSensitive()`, `AppHost`, `setTitle()`, `openUrl()`, `revealInFileManager()`, `setFramePacing()`, `setWindowSize()`, `setClipboardText()`, `clipboardText()`, `setSensitiveClipboardText()`, `setScreenCaptureProtected()`, `isScreenCaptureProtected()`, `setTrayIcon()`, `showNotification()`, `setWindowVisible()`, `defer()`, `windowSize()`, `displays()`, `isFullscreen()`, `setFullscreen()`, `openWindow()`, `openHeadless()`, `loadWindowState()`, `saveWindowState()`, `pollEvents()`, `dispatchSystemEvents()`, `capture()`, `close()`, `AppHost::Impl::loadWindowState()`, `AppHost::Impl::saveWindowState()`, `AppHost::Impl::openWindow()`, `ctx_guard()`, `okStatus()`, `AppHost::Impl::openHeadless()`, `AppHost::Impl::pollEvents()`, `AppHost::Impl::dispatchSystemEvents()`, `AppHost::Impl::capture()`, `AppHost::Impl::close()`, `AppHost::open()`, `host()`, `AppHost::frame()`, `AppHost::framePixelSize()`, `AppHost::lastBox()`, `AppHost::injectMouseMove()`, `AppHost::injectMouseButton()`, `AppHost::injectMouseWheel()`, `AppHost::injectKey()`, `AppHost::injectModifiers()`, `AppHost::injectText()`, `AppHost::injectDrop()`, `positiveInt()`, `runApp()`, `runHeadless()` |
| `src/gui/d3d11_renderer.cpp` | Implementace render::IRenderer nad Direct3D 11: 2D textury (Gray8/Rgb8/Rgba8 -> DXGI_FORMAT_R8G8B8A8_UNORM), offscreen cile, readTarget pres staging texturu a vlastni RAII ComPtr bez ATL. | core, log, io, render_api | gui | `ComPtr`, `reset()`, `put()`, `fromBorrow()`, `imageBytes()`, `expandToRgba8()`, `out()`, `makeSampler()`, `D3D11Renderer`, `updateTexture()`, `updateTextureRegion()`, `destroyTexture()`, `textureSize()`, `createMesh()`, `updateMeshPositions()`, `createTarget()`, `resizeTarget()`, `destroyTarget()`, `beginTarget()`, `endTarget()`, `targetTexture()`, `readTarget()`, `beginFrame()`, `setViewport()`, `stats()`, `nativeHandle()`, `targetRtv()`, `Texture`, `Target`, `buildTargetResources()`, `countUpload()`, `d3d11TargetRtv()` |
| `src/gui/d3d11_renderer.h` | 2D renderer nad Direct3D 11 (implementace render::IRenderer pro Windows EmbeddedView) a pomocny pristup k RTV offscreen cile. | core, io, render_api | gui | `d3d11TargetRtv()` |
| `src/gui/dialog_results.h` | Uloziste vysledku asynchronnich dialogu: cislo dialogu, dokonceni z libovolneho vlakna, vyzvednuti prave jednou. | view | any | `DialogResults`, `begin()`, `complete()`, `take()`, `pending()`, `Entry` |
| `src/gui/embedded_view_macos.mm` | macOS Metal implementace EmbeddedView: izolovany NSView/CAMetalLayer hostitel pro AUv3 / AU / VST3 (-fapplication-extension safe). | core, log, util, io, view, render_api | gui | `millisecondsSince()`, `toNs()`, `fromNs()`, `readPasteboardText()`, `writePasteboardText()`, `macKeyCodeToImGuiKey()`, `syncModifiersFromFlags()`, `cursorForImGui()`, `applyFiltersToPanel()`, `MacEmbeddedDialogs`, `openFolder()`, `saveFile()`, `EmbeddedMacHost`, `openUrl()`, `revealInFileManager()`, `setClipboardText()`, `setSensitiveClipboardText()`, `setScreenCaptureProtected()`, `defer()`, `setWindowSize()`, `windowSize()`, `currentPixelSize()`, `syncDrawableSize()`, `applyLogicalSize()`, `onViewResized()`, `onBackingScaleChanged()`, `startTimer()`, `stopTimer()`, `onTimerTick()`, `dispatchSystemEvents()`, `updateMouseCursor()`, `renderFrame()`, `capture()`, `detach()`, `imguiGetClipboard()`, `imguiSetClipboard()`, `guard()`, `EmbeddedMacHost::applyLogicalSize()`, `EmbeddedMacHost::onViewResized()`, `EmbeddedMacHost::onBackingScaleChanged()`, `EmbeddedMacHost::startTimer()`, `EmbeddedMacHost::stopTimer()`, `EmbeddedMacHost::onTimerTick()`, `EmbeddedMacHost::dispatchSystemEvents()`, `EmbeddedMacHost::updateMouseCursor()`, `EmbeddedMacHost::renderFrame()`, `EmbeddedMacHost::capture()`, `EmbeddedMacHost::detach()`, `view()`, `EmbeddedView::setSize()`, `EmbeddedView::setPixelScale()`, `EmbeddedView::setPaused()`, `EmbeddedView::lastBox()`, `EmbeddedView::injectMouseMove()`, `EmbeddedView::injectMouseButton()`, `EmbeddedView::injectMouseWheel()`, `EmbeddedView::injectKey()`, `EmbeddedView::injectModifiers()`, `EmbeddedView::injectText()`, `EmbeddedView::injectDrop()`, `EmbeddedView::injectSystemEvent()` |
| `src/gui/embedded_view_stub.cpp` | Zastupna implementace EmbeddedView pro platformy mimo macOS a Windows (Linux apod.): validace a ErrorCode::Unsupported. | core, io, view, render_api | gui | `isValidEmbeddedAppId()`, `StubDialogs`, `StubImages`, `load()`, `create()`, `update()`, `wrapTexture()`, `StubServices`, `openUrl()`, `revealInFileManager()`, `EmbeddedView`, `makeError()`, `EmbeddedView::captureFrame()` |
| `src/gui/embedded_view_windows.cpp` | Windows implementace EmbeddedView nad dcerinym HWND a Direct3D 11 (hardware s automatickym WARP fallbackem), izolovanym kontextem ImGui, Win32 schrankou a asynchronnimi dialogy IFileDialog. | core, log, util, io, view, render_api | gui | `millisecondsSince()`, `ComPtr`, `reset()`, `put()`, `utf8ToWide()`, `out()`, `wideToUtf8()`, `currentModuleInstance()`, `GetModuleHandleW()`, `ensureWindowClassRegistered()`, `queryWindowPixelScale()`, `markWin32ClipboardSensitive()`, `buildFilterPattern()`, `firstExtensionFromFilters()`, `normalizeBackslashes()`, `Win32Dialogs`, `openFolder()`, `take()`, `ComInitGuard`, `setDialogFolder()`, `renderDrawDataScaled()`, `EmbeddedView`, `openUrl()`, `revealInFileManager()`, `setClipboardText()`, `clipboardText()`, `setSensitiveClipboardText()`, `defer()`, `setWindowSize()`, `windowSize()`, `setSystemEventHandler()`, `userIdleMilliseconds()`, `setWindowVisible()`, `createMainRtv()`, `initD3D11()`, `resizeSwapChain()`, `applySize()`, `rebuildFonts()`, `applyPixelScale()`, `updateTimer()`, `dispatchSystemEvents()`, `captureImpl()`, `renderFrameImpl()`, `detach()`, `handleMessage()`, `wndProc()`, `view()`, `EmbeddedView::setSize()`, `EmbeddedView::setPixelScale()`, `guard()`, `EmbeddedView::setPaused()`, `EmbeddedView::renderFrame()`, `EmbeddedView::framePixelSize()`, `EmbeddedView::captureFrame()`, `EmbeddedView::lastBox()`, `EmbeddedView::injectMouseMove()`, `EmbeddedView::injectMouseButton()`, `EmbeddedView::injectMouseWheel()`, `EmbeddedView::injectKey()`, `EmbeddedView::injectModifiers()`, `EmbeddedView::injectText()`, `EmbeddedView::injectDrop()`, `EmbeddedView::injectSystemEvent()` |
| `src/gui/fonts.cpp` | Zabudovana pisma (Inter, JetBrains Mono, Barlow Condensed) a tabulka roli pisem. | – | gui | `roleIndex()`, `loadFonts()`, `applyFontScale()`, `resolveFont()`, `measureText()` |
| `src/gui/fonts.h` | Vnitrni cast pisem: nacteni zabudovanych pisem do atlasu ImGui a prevod role pisma (FontSpec) na pismo a velikost. | view | gui | `ResolvedFont`, `loadFonts()`, `applyFontScale()`, `resolveFont()`, `measureText()` |
| `src/gui/gui_context.cpp` | Implementace per-instance stavu kontextu GUI (activeGuiContextState) a RAII prepinace ScopedGuiContext. | – | gui | `fallbackState()`, `activeGuiContextState()`, `prev_imgui_()` |
| `src/gui/gui_context.h` | Vnitrni per-instance stav kontextu GUI (tabulka pisem, motiv, meritko) a RAII vazba ScopedGuiContext pro bezpecny beh vice oken v jednom procesu. | view | gui | `RoleFont`, `GuiContextState`, `activeGuiContextState()`, `ScopedGuiContext` |
| `src/gui/images.cpp` | ImageStore: obrazky nad rendererem a fronta aktualizaci z jinych vlaken s rozpoctem na snimek. | log, io | gui | `Pending`, `Entry`, `bytesOf()`, `copyRows()`, `ImageStore`, `ImageStore::load()`, `create()`, `ImageStore::create()`, `ImageStore::wrapTexture()`, `ImageStore::update()`, `okStatus()`, `ImageStore::release()`, `ImageStore::size()`, `ImageStore::postUpdate()`, `lock()`, `ImageStore::postRegion()`, `ImageStore::version()`, `ImageStore::setUploadBudget()`, `ImageStore::pumpUploads()`, `ImageStore::textureOf()` |
| `src/gui/imgui_canvas.cpp` | Implementace view::Canvas nad kreslicim seznamem ImGui, spolecna oblast ukazatele a textury stetce. | log, util, io, render_api | gui | `cornerFlags()`, `intersect()`, `ClipScope`, `Noise`, `next()`, `makeGrainImage()`, `values()`, `makeBlotImage()`, `alpha()`, `UiShared::reportOnce()`, `UiShared::notImplemented()`, `UiShared::textureOf()`, `UiShared::grainTexture()`, `UiShared::blotTexture()`, `UiShared::releaseBrushTextures()`, `pointerArea()`, `ImGuiCanvas::begin()`, `ImGuiCanvas::finish()`, `ImGuiCanvas::clipBox()`, `ImGuiCanvas::line()`, `ImGuiCanvas::polyline()`, `ImGuiCanvas::fill()`, `ImGuiCanvas::rect()`, `ImGuiCanvas::frame()`, `ImGuiCanvas::disc()`, `ImGuiCanvas::circle()`, `ImGuiCanvas::triangle()`, `ImGuiCanvas::bezier()`, `ImGuiCanvas::bezierCubic()`, `ImGuiCanvas::arc()`, `ImGuiCanvas::gradient()`, `ImGuiCanvas::lines()`, `ImGuiCanvas::image()`, `uv0()`, `uv1()`, `ImGuiCanvas::imageTiled()`, `clip_scope()`, `ImGuiCanvas::popClip()`, `ImGuiCanvas::setLayer()`, `ImGuiCanvas::glow()`, `ImGuiCanvas::shadow()`, `ImGuiCanvas::grain()`, `paint()`, `ImGuiCanvas::paper()`, `ImGuiCanvas::text()`, `ImGuiCanvas::textWidth()`, `measureText()`, `ImGuiCanvas::textFit()`, `ImGuiCanvas::plotFrame()`, `inner()`, `ImGuiCanvas::plotCurve()`, `ImGuiCanvas::pointer()`, `ImGuiCanvas::tapped()`, `ImGuiCanvas::dragged()` |
| `src/gui/imgui_canvas.h` | Vnitrni cast implementace view::Canvas nad ImGui a stav sdileny mezi Ui a platny (vstup, obrazky, hlaseni neimplementovanych funkci). | view, render_api | gui | `PointerState`, `FolderEntry`, `FolderCache`, `UiShared`, `grainTexture()`, `blotTexture()`, `releaseBrushTextures()`, `reportOnce()`, `textureOf()`, `pointerArea()`, `ImGuiCanvas`, `begin()`, `clipBox()`, `finish()`, `scale()`, `line()`, `polyline()`, `fill()`, `rect()`, `frame()`, `disc()`, `circle()`, `triangle()`, `bezier()`, `bezierCubic()`, `arc()`, `gradient()`, `lines()`, `mesh()`, `image()`, `imageTiled()`, `pushClip()`, `popClip()`, `setLayer()`, `glow()`, `shadow()`, `grain()`, `paper()`, `text()`, `textWidth()`, `lineHeight()`, `textFit()`, `label()`, `plotFrame()`, `plotRadius()`, `plotCurve()`, `pointer()`, `tapped()`, `dragged()` |
| `src/gui/imgui_ui.cpp` | Implementace view::Ui nad Dear ImGui: prostredi, rozvrzeni, kontejnery, text, tlacitka, hodnoty, tabulky, platno, obrazky. | view | gui | `resizeString()`, `ImGuiUi::beginFrame()`, `ImGuiUi::endFrame()`, `ImGuiUi::finishCanvases()`, `ImGuiUi::nextCanvas()`, `ImGuiUi::area()`, `ImGuiUi::metrics()`, `ImGuiUi::setMouseCursor()`, `ImGuiUi::cursorPos()`, `ImGuiUi::spacing()`, `ImGui::Dummy()`, `ImGuiUi::available()`, `ImGuiUi::textWidth()`, `measureText()`, `ImGuiUi::alignTextToFrame()`, `ImGuiUi::endGroup()`, `ImGuiUi::pushId()`, `ImGuiUi::popId()`, `ImGuiUi::pushItemId()`, `ImGuiUi::pathOf()`, `ImGuiUi::recordBox()`, `ImGuiUi::recordPart()`, `ImGuiUi::findBox()`, `ImGuiUi::pushTextScope()`, `ImGuiUi::popTextScope()`, `ImGuiUi::beginLocked()`, `ImGuiUi::endLocked()`, `ImGuiUi::nextListRow()`, `ImGuiUi::prepareItem()`, `size()`, `ImGuiUi::finishItem()`, `ImGuiUi::rememberBox()`, `ImGuiUi::beginPanel()`, `ImGuiUi::endPanel()`, `ImGuiUi::card()`, `ImGuiUi::beginScroll()`, `ImGuiUi::endScroll()`, `ImGuiUi::setContentHeight()`, `ImGuiUi::drawText()`, `ImGuiUi::text()`, `ImGuiUi::textStyled()`, `ImGuiUi::textWrapped()`, `ImGuiUi::textFit()`, `ImGuiUi::eyebrow()`, `ImGuiUi::hint()`, `ImGuiUi::bullet()`, `ImGuiUi::hairline()`, `ImGuiUi::tooltip()`, `ImGuiUi::brand()`, `ImGuiUi::smallButton()`, `finishItem()`, `ImGuiUi::arrowButton()`, `ImGuiUi::toggle()`, `pill_lo()`, `pill_hi()`, `ImGuiUi::checkbox()`, `ImGuiUi::radio()`, `ImGuiUi::segmented()`, `ImGuiUi::pager()`, `ImGuiUi::inputText()`, `ImGuiUi::inputTextMultiline()`, `ImGuiUi::inputInt()`, `ImGuiUi::inputFloat()`, `ImGuiUi::combo()`, `ImGuiUi::progressBar()`, `ImGuiUi::meter()`, `ImGuiUi::valueField()`, `hi()`, `ImGuiUi::beginTable()`, `ImGuiUi::tableColumn()`, `ImGui::TableSetupColumn()`, `ImGuiUi::endTable()`, `ImGuiUi::selectable()`, `ImGuiUi::canvas()`, `ImGuiUi::pointer()`, `points()` |
| `src/gui/imgui_ui.h` | Vnitrni deklarace implementace view::Ui nad ImGui (ImGuiUi). | util, view | gui | `ImGuiUi`, `ImGuiUi()`, `beginFrame()`, `endFrame()`, `findBox()`, `area()`, `scale()`, `metrics()`, `setMouseCursor()`, `place()`, `cursorPos()`, `setCursorPos()`, `sameLine()`, `sameLineAt()`, `newLine()`, `spacing()`, `indent()`, `unindent()`, `setNextWidth()`, `available()`, `textWidth()`, `lineHeight()`, `alignTextToFrame()`, `beginGroup()`, `endGroup()`, `pushId()`, `popId()`, `pushTextScope()`, `popTextScope()`, `focusNext()`, `beginDisabled()`, `endDisabled()`, `beginLocked()`, `endLocked()`, `beginPanel()`, `endPanel()`, `card()`, `beginScroll()`, `endScroll()`, `scrollY()`, `setScrollY()`, `scrollMaxY()`, `setContentHeight()`, `openPopup()`, `beginPopup()`, `endPopup()`, `closePopup()`, `beginModal()`, `endModal()`, `menuItem()`, `splitter()`, `text()`, `textStyled()`, `textWrapped()`, `textFit()`, `eyebrow()`, `hint()`, `bullet()`, `separator()`, `separatorText()`, `hairline()`, `tooltip()`, `brand()`, `button()`, `smallButton()`, `arrowButton()`, `iconButton()`, `toggle()`, `checkbox()`, `radio()`, `chipRow()`, `chipRowMask()`, `tabBar()`, `segmented()`, `stepTabs()`, `pager()`, `sliderFloat()`, `sliderInt()`, `inputText()`, `inputTextMultiline()`, `inputInt()`, `inputFloat()`, `combo()`, `progressBar()`, `lamp()`, `meter()`, `valueField()`, `beginTable()`, `tableColumn()`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()`, `selectable()`, `itemRow()`, `listClip()`, `logView()`, `canvas()`, `backgroundCanvas()`, `pointer()`, `image()`, `imageStyled()`, `imageButton()`, `prefsSwitch()`, `statusBar()`, `SliderCore`, `sliderCore()`, `chips()`, `drawImage()`, `lineRowHeight()`, `nextListRow()`, `prepareItem()`, `finishItem()`, `rememberBox()`, `drawText()`, `finishCanvases()`, `nextCanvas()`, `pushItemId()`, `pathOf()`, `recordBox()`, `recordPart()`, `ListState` |
| `src/gui/imgui_ui_more.cpp` | Druha cast implementace view::Ui nad ImGui: popupy, modal, tahlo, ikony, chipy, zalozky, kroky workflow, posuvniky, seznamy, log, obrazky, hotove celky. | util, view | gui | `popupName()`, `toUnit()`, `std::clamp()`, `fromUnit()`, `drawIcon()`, `c()`, `ImGuiUi::lineRowHeight()`, `ImGuiUi::openPopup()`, `ImGuiUi::beginPopup()`, `ImGuiUi::endPopup()`, `ImGuiUi::closePopup()`, `ImGuiUi::beginModal()`, `ImGuiUi::endModal()`, `ImGuiUi::menuItem()`, `ImGuiUi::splitter()`, `ImGuiUi::button()`, `finishItem()`, `ImGuiUi::iconButton()`, `ImGuiUi::chips()`, `ImGuiUi::chipRow()`, `chips()`, `ImGuiUi::chipRowMask()`, `ImGuiUi::tabBar()`, `ImGuiUi::stepTabs()`, `ImGuiUi::sliderCore()`, `hi()`, `std::snprintf()`, `ImGuiUi::sliderFloat()`, `sliderCore()`, `ImGuiUi::sliderInt()`, `ImGuiUi::lamp()`, `center()`, `ImGuiUi::itemRow()`, `ImGuiUi::listClip()`, `ImGuiUi::logView()`, `ImGuiUi::drawImage()`, `uv0()`, `uv1()`, `ImGuiUi::image()`, `ImGuiUi::imageStyled()`, `ImGuiUi::imageButton()`, `ImGuiUi::prefsSwitch()`, `ImGuiUi::statusBar()` |
| `src/gui/imgui_ui_util.h` | Drobne pomucky sdilene soubory implementace view::Ui: prevody typu, popisek s pevnym id, barvy se stylem, kresleni ikon. | util, view | gui | `labelOf()`, `dirOf()`, `drawIcon()` |
| `src/gui/input_map.h` | Prevod klaves kontraktu (view::Key) na klavesy ImGui a zpet naplneni view::Input ze stavu ImGui. | view | gui | `toImGuiKey()`, `modsFromImGui()`, `currentMods()`, `sendModsToImGui()`, `fillInput()` |
| `src/gui/metal_renderer.h` | Vnitrni 2D Metal renderer (IRenderer) pro EmbeddedView na macOS bez SDL a OpenGL. | core, io, render_api | gui | `createMetalRenderer()`, `metalTargetTexture()` |
| `src/gui/metal_renderer.mm` | Implementace 2D Metal rendereru (IRenderer) pro EmbeddedView na macOS: textury, offscreen cile, pocitadla. | core, log, io, render_api | gui | `imageBytes()`, `convertToRgba8()`, `makeTexture2D()`, `MetalTexture`, `MetalTarget`, `MetalRenderer`, `createTexture()`, `updateTexture()`, `updateTextureRegion()`, `destroyTexture()`, `textureSize()`, `createMesh()`, `updateMeshPositions()`, `createTarget()`, `resizeTarget()`, `destroyTarget()`, `beginTarget()`, `targetTexture()`, `readTarget()`, `beginFrame()`, `stats()`, `nativeHandle()`, `rawTargetTexture()`, `eraseTexture()`, `uploadRegion()`, `countUpload()`, `createMetalRenderer()`, `metalTargetTexture()` |
| `src/gui/system_macos.mm` | Adapter SystemPort pro macOS: ikona v liste nabidek (NSStatusItem), lokalni notifikace (UNUserNotificationCenter, jen v balicku .app), zamceni relace (com.apple.screenIsLocked) a necinnost (CGEventSource). | log | gui | `EventQueue`, `toNs()`, `fromNs()`, `makeImage()`, `MacSystemPort`, `showTray()`, `hideTray()`, `showNotification()`, `userIdleMilliseconds()`, `takeEvents()`, `activateCurrentProcessWindow()`, `setProcessApplicationIcon()` |
| `src/gui/system_ports.cpp` | Prazdny port systemove integrace a pravidla nad portem (kontrola ikony, skryti textu notifikace podle urovne soukromi). | – | gui | `NullSystemPort`, `showNotification()`, `validateTrayIcon()`, `okStatus()`, `applyNotificationPrivacy()` |
| `src/gui/system_ports.h` | Vnitrni tovarny portu systemove integrace a pravidla nad portem: kontrola ikony v oznamovaci oblasti a skryti textu notifikace podle urovne soukromi. | core | gui | `makeNativeSystemPort()`, `makeNullSystemPort()`, `activateCurrentProcessWindow()`, `setProcessApplicationIcon()`, `validateTrayIcon()`, `applyNotificationPrivacy()` |
| `src/gui/system_windows.cpp` | Adapter SystemPort pro Windows: jedno skryte okno pro ikonu v oblasti oznameni a jeji menu (Shell_NotifyIcon), notifikace jako bublina (NIF_INFO, Windows 10+ ji ukaze jako toast), zamceni relace (WTS_SESSION_LOCK) a necinnost (GetLastInputInfo). | log | gui | `toWide()`, `out()`, `copyField()`, `makeIcon()`, `WindowsSystemPort`, `showTray()`, `hideTray()`, `showNotification()`, `userIdleMilliseconds()`, `sessionLocked()`, `takeEvents()`, `baseData()`, `addOrUpdateIcon()`, `removeIcon()`, `balloonGone()`, `showMenu()`, `handle()`, `windowProc()` |
| `src/gui/texts.cpp` | Tabulka vychozich ceskych prekladu textu knihovny (viz gui/texts.h). | util | gui | `TextPair`, `addLibraryTranslations()`, `libraryTextKeys()` |
| `src/gui/theme.cpp` | Tabulka motivu (N1..M4 a 10 klidnych produkcnich motivu), prevod roli barev a styl ovladacu ImGui. | view, util | gui | `ThemeDef`, `themeDef()`, `setTheme()`, `setUiScale()`, `themeDisplayName()`, `themeFromKey()`, `colorOf()`, `IM_COL32()`, `mixRgb()`, `accentRgb()`, `applyImGuiStyle()` |
| `src/gui/theme_internal.h` | Vnitrni cast motivu: paleta, prevod roli barev (Ink, Paint) na barvu ImGui a styl ovladacu. | view | gui | `Palette`, `palette()`, `colorOf()`, `mixRgb()`, `accentRgb()`, `applyImGuiStyle()`, `S()` |
