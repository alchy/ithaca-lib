# Mapa kódu – ithaca-lib: `testkit`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["<b>fake_hooks.h</b><br/>FakeParamSet<br/>SetCall<br/>add()<br/>setDefault()<br/>setHasEnable()<br/>info()<br/>indexOf()<br/>get()<br/>… +23"]:::c92
        n_include_ithaca_testkit_fake_renderer_h["<b>fake_renderer.h</b><br/>FakeRenderer<br/>count()<br/>updateTexture()<br/>updateTextureRegion()<br/>destroyTexture()<br/>createMesh()<br/>updateMeshPositions()<br/>destroyMesh()<br/>… +12"]:::c92
        n_include_ithaca_testkit_golden_h["<b>golden.h</b><br/>GoldenResult<br/>goldenUpdateRequested()<br/>splitLines()<br/>compareGolden()<br/>in()"]:::c92
        n_include_ithaca_testkit_probe_canvas_h["<b>probe_canvas.h</b><br/>ProbeCanvas<br/>setSink()<br/>reset()<br/>tap()<br/>line()<br/>polyline()<br/>fill()<br/>rect()<br/>… +28"]:::c92
        n_include_ithaca_testkit_recording_ui_h["<b>recording_ui.h</b><br/>RecordingUi<br/>beginFrame()<br/>endFrame()<br/>transcript()<br/>boxOf()<br/>canvasOf()<br/>tap()<br/>pressKey()<br/>… +93"]:::c92
        n_include_ithaca_testkit_step_conformance_h["<b>step_conformance.h</b><br/>StepFixture<br/>jobs()<br/>watcher()<br/>context()"]:::c92
        n_include_ithaca_testkit_transcript_h["<b>transcript.h</b><br/>inkName()<br/>fontName()<br/>num()<br/>quote()<br/>paintText()<br/>fontText()<br/>utf8Length()<br/>fakeLineHeight()<br/>… +1"]:::c92
        n_tests_support_doctest_main_cpp["<b>doctest_main.cpp</b>"]:::c92
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c26
        n_include_ithaca_artifact_watcher_h["watcher.h"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c61
        n_tests_gui_test_embedded_view_cpp["test_embedded_view.cpp"]:::c61
        n_tests_gui_test_images_cpp["test_images.cpp"]:::c61
        n_tests_gui_test_last_box_cpp["test_last_box.cpp"]:::c61
        n_tests_gui_test_status_texts_cpp["test_status_texts.cpp"]:::c61
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_command_h["command.h"]:::c64
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c64
        n_include_ithaca_hooks_params_h["params.h"]:::c64
        n_include_ithaca_hooks_service_h["service.h"]:::c64
        n_include_ithaca_hooks_state_h["state.h"]:::c64
    end
    subgraph n_sg_hooks_tests["hooks-tests"]
        n_tests_hooks_example_hooks_cpp["example_hooks.cpp"]:::c65
        n_tests_hooks_test_jobs_cpp["test_jobs.cpp"]:::c65
        n_tests_hooks_test_params_cpp["test_params.cpp"]:::c65
        n_tests_hooks_test_service_state_cpp["test_service_state.cpp"]:::c65
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_memory_renderer_h["memory_renderer.h"]:::c89
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
    end
    subgraph n_sg_testkit_tests["testkit-tests"]
        n_tests_testkit_example_testkit_cpp["example_testkit.cpp"]:::c93
        n_tests_testkit_test_fake_dialogs_cpp["test_fake_dialogs.cpp"]:::c93
        n_tests_testkit_test_fake_renderer_cpp["test_fake_renderer.cpp"]:::c93
        n_tests_testkit_test_golden_cpp["test_golden.cpp"]:::c93
        n_tests_testkit_test_recording_ui_cpp["test_recording_ui.cpp"]:::c93
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_i18n_h["i18n.h"]:::c97
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_canvas_h["canvas.h"]:::c99
        n_include_ithaca_view_dialogs_h["dialogs.h"]:::c99
        n_include_ithaca_view_geometry_h["geometry.h"]:::c99
        n_include_ithaca_view_style_h["style.h"]:::c99
        n_include_ithaca_view_ui_h["ui.h"]:::c99
    end
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_example_view_cpp["example_view.cpp"]:::c100
        n_tests_view_test_canvas_cpp["test_canvas.cpp"]:::c100
        n_tests_view_test_music_widgets_cpp["test_music_widgets.cpp"]:::c100
        n_tests_view_test_qr_and_widgets_cpp["test_qr_and_widgets.cpp"]:::c100
        n_tests_view_test_sample_page_cpp["test_sample_page.cpp"]:::c100
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_registry_h["registry.h"]:::c105
        n_include_ithaca_workflow_state_h["state.h"]:::c105
        n_include_ithaca_workflow_step_h["step.h"]:::c105
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_test_conformance_cpp["test_conformance.cpp"]:::c106
    end
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_command_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_params_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_service_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_state_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_view_dialogs_h
    n_include_ithaca_testkit_fake_renderer_h --> n_include_ithaca_render_memory_renderer_h
    n_include_ithaca_testkit_probe_canvas_h --> n_include_ithaca_testkit_transcript_h
    n_include_ithaca_testkit_probe_canvas_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_testkit_probe_canvas_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_testkit_transcript_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_util_i18n_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_artifact_watcher_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_testkit_recording_ui_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_workflow_registry_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_workflow_state_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_workflow_step_h
    n_include_ithaca_testkit_transcript_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_testkit_transcript_h --> n_include_ithaca_view_style_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_testkit_fake_renderer_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_testkit_fake_renderer_h
    n_tests_gui_test_last_box_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_hooks_example_hooks_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_hooks_test_jobs_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_hooks_test_params_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_testkit_example_testkit_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_testkit_example_testkit_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_testkit_test_fake_dialogs_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_testkit_test_fake_renderer_cpp --> n_include_ithaca_testkit_fake_renderer_h
    n_tests_testkit_test_golden_cpp --> n_include_ithaca_testkit_golden_h
    n_tests_testkit_test_recording_ui_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_testkit_test_recording_ui_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_example_view_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_view_example_view_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_test_canvas_cpp --> n_include_ithaca_testkit_probe_canvas_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_testkit_probe_canvas_h
    n_tests_view_test_music_widgets_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_testkit_probe_canvas_h
    n_tests_view_test_qr_and_widgets_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_testkit_fake_hooks_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_testkit_golden_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_testkit_recording_ui_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_testkit_step_conformance_h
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
| `include/ithaca/testkit/fake_hooks.h` | Falesne zdroje hooku pro testy stranek: parametry, snimek stavu, proud stavu, fronta prikazu, sluzba, dialogy. | hooks, view, core | gui | `FakeParamSet`, `SetCall`, `add()`, `setDefault()`, `setHasEnable()`, `info()`, `indexOf()`, `get()`, `set()`, `defaultOf()`, `valueName()`, `setEnabled()`, `FakeSnapshotSource`, `snapshot()`, `FakeStateStream`, `publish()`, `FakeCommandQueue`, `post()`, `FakeServiceControl`, `start()`, `pause()`, `resume()`, `stop()`, `FakeDialogs`, `Request`, `openFile()`, `saveFile()`, `take()`, `openFileTyped()`, `takeFiles()`, `makeJob()` |
| `include/ithaca/testkit/fake_renderer.h` | Falesny renderer pro testy bez okna: zaznamenava volani a drzi pixely textur v pameti. | render_api | gui | `FakeRenderer`, `count()`, `updateTexture()`, `updateTextureRegion()`, `destroyTexture()`, `createMesh()`, `updateMeshPositions()`, `destroyMesh()`, `drawMesh()`, `drawPoints()`, `drawLines()`, `setViewport()`, `createTarget()`, `resizeTarget()`, `destroyTarget()`, `beginTarget()`, `endTarget()`, `readTarget()`, `beginFrame()`, `note()` |
| `include/ithaca/testkit/golden.h` | Golden testy: porovnani textoveho prepisu s ulozenym souborem a jeho pregenerovani. | – | any | `GoldenResult`, `goldenUpdateRequested()`, `splitLines()`, `compareGolden()`, `in()` |
| `include/ithaca/testkit/probe_canvas.h` | Platno pro testy (ProbeCanvas): nic nekresli, pocita volani, hlida konecna cisla a plochu, pise prepis. | view | gui | `ProbeCanvas`, `setSink()`, `reset()`, `tap()`, `line()`, `polyline()`, `fill()`, `rect()`, `frame()`, `disc()`, `circle()`, `triangle()`, `bezier()`, `bezierCubic()`, `arc()`, `gradient()`, `lines()`, `imageTiled()`, `pushClip()`, `popClip()`, `glow()`, `shadow()`, `grain()`, `paper()`, `label()`, `plotFrame()`, `pointer()`, `tapped()`, `dragged()`, `op()`, `note()`, `finite()`, `point()`, `box()`, `roundText()`, `alignText()` |
| `include/ithaca/testkit/recording_ui.h` | Zapisujici Ui (RecordingUi): prepis volani do textu a skriptovany vstup ("klik na widget s id X"). | view, hooks, util | gui | `RecordingUi`, `beginFrame()`, `endFrame()`, `transcript()`, `boxOf()`, `canvasOf()`, `tap()`, `pressKey()`, `setFrameTimes()`, `popupOpen()`, `place()`, `cursorPos()`, `setCursorPos()`, `sameLine()`, `sameLineAt()`, `spacing()`, `indent()`, `unindent()`, `available()`, `beginGroup()`, `endGroup()`, `popId()`, `endDisabled()`, `endLocked()`, `endPanel()`, `scrollY()`, `setScrollY()`, `scrollMaxY()`, `setContentHeight()`, `beginPopup()`, `endPopup()`, `closePopup()`, `endModal()`, `menuItem()`, `splitter()`, `textWrapped()`, `eyebrow()`, `hint()`, `tooltip()`, `brand()`, `smallButton()`, `arrowButton()`, `radio()`, `chipRow()`, `chipRowMask()`, `tabBar()`, `segmented()`, `stepTabs()`, `pager()`, `sliderFloat()`, `sliderInt()`, `inputInt()`, `combo()`, `progressBar()`, `lamp()`, `meter()`, `valueField()`, `tableHeader()`, `tableNextRow()`, `tableNextColumn()`, `endTable()`, `itemRow()`, `listClip()`, `logView()`, `canvas()`, `backgroundCanvas()`, `pointer()`, `image()`, `imageButton()`, `prefsSwitch()`, `statusBar()`, `Action`, `Group`, `Container`, `actionName()`, `directionName()`, `stepStateName()`, `itemsText()`, `matches()`, `queue()`, `take()`, `fullId()`, `blocked()`, `stateSuffix()`, `line()`, `findBox()`, `grow()`, `spanWidth()`, `takeBox()`, `widget()`, `takeValue()`, `boolWidget()`, `indexWidget()`, `textLine()`, `rule()`, `pushContainer()`, `popContainer()`, `scrollContainer()`, `resolveColumns()`, `commitCell()`, `prepareCanvas()` |
| `include/ithaca/testkit/step_conformance.h` | Test shody modulu kroku workflow: stav, beh bez okna, vystupy s puvodem, zastarani, stranka bez padu. | core, io, artifact, tasks, workflow | worker | `StepFixture`, `jobs()`, `watcher()`, `context()` |
| `include/ithaca/testkit/transcript.h` | Pomocnici textoveho prepisu: pevne metriky pisma a jednotny zapis cisel, obdelniku, barev a textu. | view | any | `inkName()`, `fontName()`, `num()`, `quote()`, `paintText()`, `fontText()`, `utf8Length()`, `fakeLineHeight()`, `fakeTextWidth()` |
| `tests/support/doctest_main.cpp` | Spolecny main() testu: implementace doctestu prelozena jednou pro vsechny testy. | – | – | – |
