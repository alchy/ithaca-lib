# Mapa kódu – ithaca-lib: `gui`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["<b>app.h</b><br/>AppSpec<br/>AppServices<br/>setTitle()<br/>requestQuit()<br/>openUrl()<br/>setClipboardText()<br/>dialogs()<br/>images()<br/>… +22"]:::c11
        n_include_ithaca_gui_images_h["<b>images.h</b><br/>PixelRect<br/>Images<br/>load()<br/>create()<br/>update()<br/>release()<br/>size()<br/>postUpdate()<br/>… +9"]:::c11
        n_include_ithaca_gui_theme_h["<b>theme.h</b><br/>setTheme()<br/>currentTheme()<br/>isDarkTheme()<br/>themeKey()<br/>themeLabel()<br/>themeFromKey()"]:::c11
        n_src_gui_app_host_cpp["<b>app_host.cpp</b><br/>DialogCall<br/>onDialogDone()<br/>SdlDialogs<br/>openFile()<br/>openFolder()<br/>saveFile()<br/>makeCall()<br/>WindowState<br/>… +32"]:::c11
        n_src_gui_dialog_results_h["<b>dialog_results.h</b><br/>DialogResults<br/>begin()<br/>complete()<br/>take()<br/>pending()<br/>Entry"]:::c11
        n_src_gui_fonts_cpp["<b>fonts.cpp</b><br/>RoleFont<br/>roleIndex()<br/>loadFonts()<br/>resolveFont()<br/>measureText()"]:::c11
        n_src_gui_fonts_h["<b>fonts.h</b><br/>ResolvedFont<br/>loadFonts()<br/>resolveFont()<br/>measureText()"]:::c11
        n_src_gui_images_cpp["<b>images.cpp</b><br/>Pending<br/>Entry<br/>bytesOf()<br/>copyRows()<br/>ImageStore<br/>ImageStore::load()<br/>create()<br/>ImageStore::create()<br/>… +11"]:::c11
        n_src_gui_imgui_canvas_cpp["<b>imgui_canvas.cpp</b><br/>cornerFlags()<br/>UiShared::reportOnce()<br/>UiShared::notImplemented()<br/>UiShared::textureOf()<br/>pointerArea()<br/>ImGuiCanvas::begin()<br/>ImGuiCanvas::finish()<br/>ImGuiCanvas::polyline()<br/>… +28"]:::c11
        n_src_gui_imgui_canvas_h["<b>imgui_canvas.h</b><br/>PointerState<br/>UiShared<br/>reportOnce()<br/>textureOf()<br/>pointerArea()<br/>ImGuiCanvas<br/>begin()<br/>finish()<br/>… +34"]:::c11
        n_src_gui_imgui_ui_cpp["<b>imgui_ui.cpp</b><br/>labelOf()<br/>dirOf()<br/>resizeString()<br/>ImGuiUi::beginFrame()<br/>ImGuiUi::endFrame()<br/>ImGuiUi::finishCanvases()<br/>ImGuiUi::nextCanvas()<br/>ImGuiUi::area()<br/>… +84"]:::c11
        n_src_gui_imgui_ui_h["<b>imgui_ui.h</b><br/>ImGuiUi<br/>ImGuiUi()<br/>beginFrame()<br/>endFrame()<br/>area()<br/>metrics()<br/>setMouseCursor()<br/>place()<br/>… +100"]:::c11
        n_src_gui_input_map_h["<b>input_map.h</b><br/>toImGuiKey()<br/>currentMods()<br/>fillInput()"]:::c11
        n_src_gui_theme_cpp["<b>theme.cpp</b><br/>ThemeDef<br/>themeDef()<br/>setTheme()<br/>themeFromKey()<br/>colorOf()<br/>IM_COL32()<br/>mixRgb()<br/>accentRgb()<br/>… +1"]:::c11
        n_src_gui_theme_internal_h["<b>theme_internal.h</b><br/>Palette<br/>palette()<br/>colorOf()<br/>mixRgb()<br/>accentRgb()<br/>applyImGuiStyle()"]:::c11
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c8
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_gui_main_cpp["main.cpp"]:::c10
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_example_gui_cpp["example_gui.cpp"]:::c12
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c12
        n_tests_gui_test_dialogs_theme_cpp["test_dialogs_theme.cpp"]:::c12
        n_tests_gui_test_headless_cpp["test_headless.cpp"]:::c12
        n_tests_gui_test_images_cpp["test_images.cpp"]:::c12
        n_tests_gui_test_window_cpp["test_window.cpp"]:::c12
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c15
        n_include_ithaca_io_image_h["image.h"]:::c15
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c15
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c17
        n_include_ithaca_log_log_h["log.h"]:::c17
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c28
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_memory_renderer_h["memory_renderer.h"]:::c30
        n_include_ithaca_render_renderer_h["renderer.h"]:::c30
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c38
        n_include_ithaca_util_i18n_h["i18n.h"]:::c38
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_app_h["app.h"]:::c40
        n_include_ithaca_view_canvas_h["canvas.h"]:::c40
        n_include_ithaca_view_dialogs_h["dialogs.h"]:::c40
        n_include_ithaca_view_format_h["format.h"]:::c40
        n_include_ithaca_view_geometry_h["geometry.h"]:::c40
        n_include_ithaca_view_input_h["input.h"]:::c40
        n_include_ithaca_view_spacing_h["spacing.h"]:::c40
        n_include_ithaca_view_style_h["style.h"]:::c40
        n_include_ithaca_view_ui_h["ui.h"]:::c40
    end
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
    n_include_ithaca_gui_images_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_view_geometry_h
    n_src_gui_app_host_cpp --> n_include_ithaca_gui_app_h
    n_src_gui_app_host_cpp --> n_include_ithaca_io_flat_json_h
    n_src_gui_app_host_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_app_host_cpp --> n_include_ithaca_log_app_log_h
    n_src_gui_app_host_cpp --> n_include_ithaca_log_log_h
    n_src_gui_app_host_cpp --> n_include_ithaca_render_memory_renderer_h
    n_src_gui_app_host_cpp --> n_include_ithaca_render_opengl_h
    n_src_gui_app_host_cpp --> n_include_ithaca_util_config_dir_h
    n_src_gui_app_host_cpp --> n_src_gui_dialog_results_h
    n_src_gui_app_host_cpp --> n_src_gui_fonts_h
    n_src_gui_app_host_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_app_host_cpp --> n_src_gui_input_map_h
    n_src_gui_app_host_cpp --> n_src_gui_theme_internal_h
    n_src_gui_dialog_results_h --> n_include_ithaca_view_dialogs_h
    n_src_gui_fonts_cpp --> n_src_gui_fonts_h
    n_src_gui_fonts_h --> n_include_ithaca_view_style_h
    n_src_gui_images_cpp --> n_include_ithaca_gui_images_h
    n_src_gui_images_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_images_cpp --> n_include_ithaca_log_log_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_gui_theme_h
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
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_view_format_h
    n_src_gui_imgui_ui_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_fonts_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_imgui_ui_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_input_map_h
    n_src_gui_imgui_ui_cpp --> n_src_gui_theme_internal_h
    n_src_gui_imgui_ui_h --> n_include_ithaca_util_i18n_h
    n_src_gui_imgui_ui_h --> n_include_ithaca_view_ui_h
    n_src_gui_imgui_ui_h --> n_src_gui_imgui_canvas_h
    n_src_gui_input_map_h --> n_include_ithaca_view_input_h
    n_src_gui_theme_cpp --> n_include_ithaca_gui_theme_h
    n_src_gui_theme_cpp --> n_include_ithaca_view_spacing_h
    n_src_gui_theme_cpp --> n_src_gui_theme_internal_h
    n_src_gui_theme_internal_h --> n_include_ithaca_view_style_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_gui_app_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_dialogs_theme_cpp --> n_src_gui_dialog_results_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_app_h
    n_tests_gui_test_headless_cpp --> n_include_ithaca_gui_theme_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_gui_images_h
    n_tests_gui_test_window_cpp --> n_include_ithaca_gui_app_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/gui/app.h` | Spusteni aplikace v okne: AppSpec, AppServices, runApp, runHeadless a krokovatelny hostitel AppHost. | core, io, view, render_api | gui | `AppSpec`, `AppServices`, `setTitle()`, `requestQuit()`, `openUrl()`, `setClipboardText()`, `dialogs()`, `images()`, `defer()`, `requestScreenshot()`, `windowSize()`, `pixelScale()`, `runApp()`, `runHeadless()`, `AppHost`, `open()`, `frame()`, `services()`, `renderer()`, `lastFrame()`, `framePixelSize()`, `captureFrame()`, `close()`, `injectMouseMove()`, `injectMouseButton()`, `injectMouseWheel()`, `injectKey()`, `injectText()`, `injectCloseRequest()`, `injectDrop()` |
| `include/ithaca/gui/images.h` | Obrazky pro Ui a Canvas (Images): nacteni, zmena za behu i z jineho vlakna s rozpoctem nahravani na snimek. | core, io, view, render_api | gui | `PixelRect`, `Images`, `load()`, `create()`, `update()`, `release()`, `size()`, `postUpdate()`, `postRegion()`, `version()`, `setUploadBudget()`, `UploadReport`, `ImageStore`, `ImageStore()`, `pumpUploads()`, `textureOf()`, `count()` |
| `include/ithaca/gui/theme.h` | Motivy rozhrani: vyber motivu (ThemeId), klice do predvoleb a dotaz svetly / tmavy. | – | gui | `setTheme()`, `currentTheme()`, `isDarkTheme()`, `themeKey()`, `themeLabel()`, `themeFromKey()` |
| `src/gui/app_host.cpp` | Okno a smycka aplikace (AppHost, runApp, runHeadless): SDL3, kontext OpenGL 3.3, ImGui, sluzby okna, snimek okna. | log, util, io, render_api, render | gui | `DialogCall`, `onDialogDone()`, `SdlDialogs`, `openFile()`, `openFolder()`, `saveFile()`, `makeCall()`, `WindowState`, `positionVisible()`, `AppHost`, `setTitle()`, `openUrl()`, `setClipboardText()`, `defer()`, `windowSize()`, `openWindow()`, `openHeadless()`, `loadWindowState()`, `saveWindowState()`, `pollEvents()`, `capture()`, `close()`, `AppHost::Impl::loadWindowState()`, `AppHost::Impl::saveWindowState()`, `AppHost::Impl::openWindow()`, `okStatus()`, `AppHost::Impl::openHeadless()`, `AppHost::Impl::pollEvents()`, `AppHost::Impl::capture()`, `AppHost::Impl::close()`, `AppHost::open()`, `host()`, `AppHost::frame()`, `AppHost::framePixelSize()`, `AppHost::injectMouseButton()`, `AppHost::injectKey()`, `AppHost::injectDrop()`, `positiveInt()`, `runApp()`, `runHeadless()` |
| `src/gui/dialog_results.h` | Uloziste vysledku asynchronnich dialogu: cislo dialogu, dokonceni z libovolneho vlakna, vyzvednuti prave jednou. | view | any | `DialogResults`, `begin()`, `complete()`, `take()`, `pending()`, `Entry` |
| `src/gui/fonts.cpp` | Zabudovana pisma (Inter, JetBrains Mono, Barlow Condensed) a tabulka roli pisem. | – | gui | `RoleFont`, `roleIndex()`, `loadFonts()`, `resolveFont()`, `measureText()` |
| `src/gui/fonts.h` | Vnitrni cast pisem: nacteni zabudovanych pisem do atlasu ImGui a prevod role pisma (FontSpec) na pismo a velikost. | view | gui | `ResolvedFont`, `loadFonts()`, `resolveFont()`, `measureText()` |
| `src/gui/images.cpp` | ImageStore: obrazky nad rendererem a fronta aktualizaci z jinych vlaken s rozpoctem na snimek. | log, io | gui | `Pending`, `Entry`, `bytesOf()`, `copyRows()`, `ImageStore`, `ImageStore::load()`, `create()`, `ImageStore::create()`, `ImageStore::update()`, `okStatus()`, `ImageStore::release()`, `ImageStore::size()`, `ImageStore::postUpdate()`, `lock()`, `ImageStore::postRegion()`, `ImageStore::version()`, `ImageStore::setUploadBudget()`, `ImageStore::pumpUploads()`, `ImageStore::textureOf()` |
| `src/gui/imgui_canvas.cpp` | Implementace view::Canvas nad kreslicim seznamem ImGui a spolecna oblast ukazatele. | log, util, render | gui | `cornerFlags()`, `UiShared::reportOnce()`, `UiShared::notImplemented()`, `UiShared::textureOf()`, `pointerArea()`, `ImGuiCanvas::begin()`, `ImGuiCanvas::finish()`, `ImGuiCanvas::polyline()`, `ImGuiCanvas::fill()`, `ImGuiCanvas::rect()`, `ImGuiCanvas::frame()`, `ImGuiCanvas::circle()`, `ImGuiCanvas::triangle()`, `ImGuiCanvas::bezier()`, `ImGuiCanvas::bezierCubic()`, `ImGuiCanvas::arc()`, `ImGuiCanvas::gradient()`, `ImGuiCanvas::lines()`, `ImGuiCanvas::image()`, `uv0()`, `uv1()`, `ImGuiCanvas::pushClip()`, `ImGuiCanvas::popClip()`, `ImGuiCanvas::setLayer()`, `ImGuiCanvas::glow()`, `ImGuiCanvas::shadow()`, `ImGuiCanvas::text()`, `ImGuiCanvas::textWidth()`, `measureText()`, `ImGuiCanvas::textFit()`, `ImGuiCanvas::plotFrame()`, `inner()`, `ImGuiCanvas::plotCurve()`, `ImGuiCanvas::pointer()`, `ImGuiCanvas::tapped()`, `ImGuiCanvas::dragged()` |
| `src/gui/imgui_canvas.h` | Vnitrni cast implementace view::Canvas nad ImGui a stav sdileny mezi Ui a platny (vstup, obrazky, hlaseni neimplementovanych funkci). | view, render_api | gui | `PointerState`, `UiShared`, `reportOnce()`, `textureOf()`, `pointerArea()`, `ImGuiCanvas`, `begin()`, `finish()`, `line()`, `polyline()`, `fill()`, `rect()`, `frame()`, `disc()`, `circle()`, `triangle()`, `bezier()`, `bezierCubic()`, `arc()`, `gradient()`, `lines()`, `mesh()`, `image()`, `imageTiled()`, `pushClip()`, `popClip()`, `setLayer()`, `glow()`, `shadow()`, `grain()`, `paper()`, `text()`, `textWidth()`, `lineHeight()`, `textFit()`, `label()`, `plotFrame()`, `plotRadius()`, `plotCurve()`, `pointer()`, `tapped()`, `dragged()` |
| `src/gui/imgui_ui.cpp` | Implementace view::Ui nad Dear ImGui: prostredi, rozvrzeni, kontejnery, text, tlacitka, hodnoty, tabulky, platno, obrazky. | view | gui | `labelOf()`, `dirOf()`, `resizeString()`, `ImGuiUi::beginFrame()`, `ImGuiUi::endFrame()`, `ImGuiUi::finishCanvases()`, `ImGuiUi::nextCanvas()`, `ImGuiUi::area()`, `ImGuiUi::metrics()`, `ImGuiUi::setMouseCursor()`, `ImGuiUi::cursorPos()`, `ImGuiUi::spacing()`, `ImGui::Dummy()`, `ImGuiUi::available()`, `ImGuiUi::textWidth()`, `measureText()`, `ImGuiUi::alignTextToFrame()`, `ImGuiUi::endGroup()`, `ImGuiUi::pushTextScope()`, `ImGuiUi::popTextScope()`, `ImGuiUi::beginLocked()`, `ImGuiUi::endLocked()`, `ImGuiUi::prepareItem()`, `size()`, `ImGuiUi::finishItem()`, `ImGuiUi::rememberBox()`, `ImGuiUi::beginPanel()`, `ImGuiUi::endPanel()`, `ImGuiUi::card()`, `ImGuiUi::beginScroll()`, `ImGuiUi::endScroll()`, `ImGuiUi::setContentHeight()`, `ImGuiUi::beginPopup()`, `ImGuiUi::beginModal()`, `ImGuiUi::endModal()`, `ImGuiUi::menuItem()`, `ImGuiUi::splitter()`, `ImGuiUi::drawText()`, `ImGuiUi::text()`, `ImGuiUi::textStyled()`, `ImGuiUi::textWrapped()`, `ImGuiUi::textFit()`, `ImGuiUi::eyebrow()`, `ImGuiUi::hint()`, `ImGuiUi::bullet()`, `ImGuiUi::hairline()`, `ImGuiUi::tooltip()`, `ImGuiUi::brand()`, `ImGuiUi::button()`, `finishItem()`, `ImGuiUi::smallButton()`, `ImGuiUi::arrowButton()`, `ImGuiUi::iconButton()`, `ImGuiUi::toggle()`, `pill_lo()`, `pill_hi()`, `ImGuiUi::checkbox()`, `ImGuiUi::radio()`, `ImGuiUi::chipRow()`, `ImGuiUi::chipRowMask()`, `ImGuiUi::tabBar()`, `ImGuiUi::segmented()`, `ImGuiUi::stepTabs()`, `ImGuiUi::pager()`, `ImGuiUi::sliderFloat()`, `ImGuiUi::sliderInt()`, `ImGuiUi::inputText()`, `ImGuiUi::inputTextMultiline()`, `ImGuiUi::inputInt()`, `ImGuiUi::inputFloat()`, `ImGuiUi::combo()`, `ImGuiUi::progressBar()`, `ImGuiUi::meter()`, `ImGuiUi::valueField()`, `hi()`, `ImGuiUi::beginTable()`, `ImGuiUi::tableColumn()`, `ImGui::TableSetupColumn()`, `ImGuiUi::endTable()`, `ImGuiUi::selectable()`, `ImGuiUi::itemRow()`, `ImGuiUi::listClip()`, `ImGuiUi::canvas()`, `ImGuiUi::pointer()`, `points()`, `ImGuiUi::image()`, `uv0()`, `uv1()`, `ImGuiUi::imageButton()`, `ImGuiUi::prefsSwitch()`, `ImGuiUi::folderBrowser()`, `ImGuiUi::statusBar()` |
| `src/gui/imgui_ui.h` | Vnitrni deklarace implementace view::Ui nad ImGui (ImGuiUi). | util, view | gui | `ImGuiUi`, `ImGuiUi()`, `beginFrame()`, `endFrame()`, `area()`, `metrics()`, `setMouseCursor()`, `place()`, `cursorPos()`, `setCursorPos()`, `sameLine()`, `sameLineAt()`, `newLine()`, `spacing()`, `indent()`, `unindent()`, `setNextWidth()`, `available()`, `textWidth()`, `lineHeight()`, `alignTextToFrame()`, `beginGroup()`, `endGroup()`, `pushId()`, `popId()`, `pushTextScope()`, `popTextScope()`, `focusNext()`, `beginDisabled()`, `endDisabled()`, `beginLocked()`, `endLocked()`, `beginPanel()`, `endPanel()`, `card()`, `beginScroll()`, `endScroll()`, `scrollY()`, `setScrollY()`, `scrollMaxY()`, `setContentHeight()`, `openPopup()`, `beginPopup()`, `endPopup()`, `closePopup()`, `beginModal()`, `endModal()`, `menuItem()`, `splitter()`, `text()`, `textStyled()`, `textWrapped()`, `textFit()`, `eyebrow()`, `hint()`, `bullet()`, `separator()`, `separatorText()`, `hairline()`, `tooltip()`, `brand()`, `button()`, `smallButton()`, `arrowButton()`, `iconButton()`, `toggle()`, `checkbox()`, `radio()`, `chipRow()`, `chipRowMask()`, `tabBar()`, `segmented()`, `stepTabs()`, `pager()`, `sliderFloat()`, `sliderInt()`, `inputText()`, `inputTextMultiline()`, `inputInt()`, `inputFloat()`, `combo()`, `progressBar()`, `lamp()`, `meter()`, `valueField()`, `beginTable()`, `tableColumn()`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()`, `selectable()`, `itemRow()`, `listClip()`, `logView()`, `canvas()`, `backgroundCanvas()`, `pointer()`, `image()`, `imageButton()`, `prefsSwitch()`, `statusBar()`, `prepareItem()`, `finishItem()`, `rememberBox()`, `drawText()`, `finishCanvases()`, `nextCanvas()` |
| `src/gui/input_map.h` | Prevod klaves kontraktu (view::Key) na klavesy ImGui a zpet naplneni view::Input ze stavu ImGui. | view | gui | `toImGuiKey()`, `currentMods()`, `fillInput()` |
| `src/gui/theme.cpp` | Tabulka motivu (N1, M1, S1, M2, M3, M4), prevod roli barev a styl ovladacu ImGui. | view | gui | `ThemeDef`, `themeDef()`, `setTheme()`, `themeFromKey()`, `colorOf()`, `IM_COL32()`, `mixRgb()`, `accentRgb()`, `applyImGuiStyle()` |
| `src/gui/theme_internal.h` | Vnitrni cast motivu: paleta, prevod roli barev (Ink, Paint) na barvu ImGui a styl ovladacu. | view | gui | `Palette`, `palette()`, `colorOf()`, `mixRgb()`, `accentRgb()`, `applyImGuiStyle()` |
