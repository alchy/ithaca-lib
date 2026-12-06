# Mapa kódu – ithaca-lib: `core`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["<b>result.h</b><br/>ErrorCode<br/>errorCodeName()<br/>Error<br/>makeError()<br/>errorText()<br/>value()<br/>take()"]:::c9
        n_include_ithaca_core_version_h["<b>version.h</b><br/>versionString()<br/>versionMajor()<br/>versionMinor()<br/>versionPatch()"]:::c9
        n_src_core_version_cpp["<b>version.cpp</b><br/>versionString()"]:::c9
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c0
        n_include_ithaca_artifact_inspect_h["inspect.h"]:::c0
        n_src_artifact_artifact_cpp["artifact.cpp"]:::c0
    end
    subgraph n_sg_artifact_tests["artifact-tests"]
        n_tests_artifact_example_artifact_cpp["example_artifact.cpp"]:::c3
        n_tests_artifact_fixture_set_h["fixture_set.h"]:::c3
    end
    subgraph n_sg_cmake_tests["cmake-tests"]
        n_tests_cmake_consumer_main_cpp["main.cpp"]:::c8
        n_tests_cmake_test_cmake_gui_app_cpp["test_cmake_gui_app.cpp"]:::c8
        n_tests_cmake_test_cmake_helpers_cpp["test_cmake_helpers.cpp"]:::c8
    end
    subgraph n_sg_core_tests["core-tests"]
        n_tests_core_example_core_cpp["example_core.cpp"]:::c10
        n_tests_core_test_result_cpp["test_result.cpp"]:::c10
        n_tests_core_test_version_cpp["test_version.cpp"]:::c10
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c12
        n_include_ithaca_gui_images_h["images.h"]:::c12
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_service_h["service.h"]:::c14
    end
    subgraph n_sg_hooks_tests["hooks-tests"]
        n_tests_hooks_test_service_state_cpp["test_service_state.cpp"]:::c15
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c16
        n_include_ithaca_io_hash_h["hash.h"]:::c16
        n_include_ithaca_io_image_h["image.h"]:::c16
        n_include_ithaca_io_json_file_h["json_file.h"]:::c16
        n_include_ithaca_io_layered_config_h["layered_config.h"]:::c16
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c16
        n_include_ithaca_io_prefs_h["prefs.h"]:::c16
        n_include_ithaca_io_vfs_h["vfs.h"]:::c16
        n_include_ithaca_io_work_dir_h["work_dir.h"]:::c16
    end
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_io_cpp["example_io.cpp"]:::c17
        n_tests_io_example_settings_cpp["example_settings.cpp"]:::c17
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c18
        n_include_ithaca_log_log_h["log.h"]:::c18
    end
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["crash_child.cpp"]:::c19
        n_tests_log_example_log_cpp["example_log.cpp"]:::c19
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_process_h["process.h"]:::c27
        n_include_ithaca_process_worker_process_h["worker_process.h"]:::c27
    end
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_test_process_cpp["test_process.cpp"]:::c28
        n_tests_process_test_process_job_cpp["test_process_job.cpp"]:::c28
        n_tests_process_test_worker_cpp["test_worker.cpp"]:::c28
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c29
        n_src_render_gl_scene_h["gl_scene.h"]:::c29
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c31
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c32
        n_include_ithaca_tasks_service_h["service.h"]:::c32
    end
    subgraph n_sg_tasks_tests["tasks-tests"]
        n_tests_tasks_test_job_manager_cpp["test_job_manager.cpp"]:::c33
        n_tests_tasks_test_locks_cpp["test_locks.cpp"]:::c33
        n_tests_tasks_test_service_cpp["test_service.cpp"]:::c33
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c34
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c34
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c39
        n_include_ithaca_util_crash_handler_h["crash_handler.h"]:::c39
    end
    subgraph n_sg_util_tests["util-tests"]
        n_tests_util_example_util_cpp["example_util.cpp"]:::c40
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c43
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c47
        n_include_ithaca_workflow_registry_h["registry.h"]:::c47
        n_include_ithaca_workflow_session_h["session.h"]:::c47
        n_include_ithaca_workflow_state_h["state.h"]:::c47
        n_include_ithaca_workflow_step_h["step.h"]:::c47
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_test_registry_cpp["test_registry.cpp"]:::c48
        n_tests_workflow_workflow_test_steps_h["workflow_test_steps.h"]:::c48
    end
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_core_result_h
    n_include_ithaca_hooks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_flat_json_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_image_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_json_file_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_layered_config_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_ndarray_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_prefs_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_vfs_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_work_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_app_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_worker_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_opengl_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_renderer_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_config_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_crash_handler_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_registry_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_core_result_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_core_version_h
    n_src_core_version_cpp --> n_include_ithaca_core_version_h
    n_src_render_gl_scene_h --> n_include_ithaca_core_result_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_core_result_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_core_result_h
    n_tests_cmake_consumer_main_cpp --> n_include_ithaca_core_version_h
    n_tests_cmake_test_cmake_gui_app_cpp --> n_include_ithaca_core_version_h
    n_tests_cmake_test_cmake_helpers_cpp --> n_include_ithaca_core_version_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_result_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_version_h
    n_tests_core_test_result_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_version_cpp --> n_include_ithaca_core_version_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_io_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_core_result_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_core_result_h
    n_tests_log_example_log_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_job_manager_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_locks_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_core_result_h
    n_tests_util_example_util_cpp --> n_include_ithaca_core_result_h
    n_tests_workflow_test_registry_cpp --> n_include_ithaca_core_result_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_core_result_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/core/result.h` | Jednotne hlaseni chyb hodnotou: ErrorCode, Error (Status) a Result<T>. | – | any | `ErrorCode`, `errorCodeName()`, `Error`, `makeError()`, `errorText()`, `value()`, `take()` |
| `include/ithaca/core/version.h` | Verze knihovny ithaca-lib: cisla verze a funkce vracejici retezec verze. | – | any | `versionString()`, `versionMajor()`, `versionMinor()`, `versionPatch()` |
| `src/core/version.cpp` | Implementace funkci vracejicich verzi knihovny. | – | any | `versionString()` |
