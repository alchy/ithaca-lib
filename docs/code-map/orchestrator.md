# Mapa kódu – ithaca-lib: `orchestrator`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_orchestrator["orchestrator"]
        n_orchestrator_architecture_py["<b>architecture.py</b><br/>ArchitectureError<br/>_text()<br/>_require()<br/>_method()<br/>_type()<br/>_field()<br/>_interface()<br/>_file()<br/>… +10"]:::c79
        n_orchestrator_checkmeta_py["<b>checkmeta.py</b><br/>utc_now()<br/>iso()<br/>parse_iso()<br/>is_stale()<br/>find_git()<br/>_git_dir()<br/>_read_ref()<br/>git_info()<br/>… +6"]:::c79
        n_orchestrator_client_py["<b>client.py</b><br/>http()<br/>project_config()<br/>base_url()<br/>parse_pairs()<br/>writer_name()<br/>warn_without_actor()<br/>verify_project()<br/>finish()<br/>… +3"]:::c79
        n_orchestrator_codemap_py["<b>codemap.py</b><br/>parse_header()<br/>is_excluded()<br/>git_visible_files()<br/>is_blank()<br/>scan_files()<br/>component_of()<br/>first_comment()<br/>parse_file()<br/>… +24"]:::c79
        n_orchestrator_db_py["<b>db.py</b><br/>configure()<br/>ValidationError<br/>now_iso()<br/>connect()<br/>_quoted()<br/>init_db()<br/>_coerce()<br/>_add_event()<br/>… +13"]:::c79
        n_orchestrator_declarations_py["<b>declarations.py</b><br/>clean_comment()<br/>_file_type()<br/>_new_type()<br/>_finish()<br/>interfaces()<br/>_split_code_and_comments()<br/>_comment_above()<br/>_comment_after()<br/>… +19"]:::c79
        n_orchestrator_designtokens_py["<b>designtokens.py</b><br/>TokensError<br/>unique()<br/>read_css()<br/>parse()<br/>safe_inline()<br/>build_page()"]:::c79
        n_orchestrator_features_py["<b>features.py</b><br/>FeaturesError<br/>split_list()<br/>parse()<br/>close()<br/>load()<br/>latest()<br/>derive()"]:::c79
        n_orchestrator_glossary_py["<b>glossary.py</b><br/>GlossaryError<br/>parse()<br/>close()<br/>load()"]:::c79
        n_orchestrator_launcher_py["<b>launcher.py</b><br/>LauncherError<br/>data_dir()<br/>target()<br/>stamp()<br/>log_line()<br/>port_in_use()<br/>read_pid()<br/>process_alive()<br/>… +17"]:::c79
        n_orchestrator_library_usage_py["<b>library_usage.py</b><br/>read_head()<br/>tags()<br/>depends_list()<br/>library_component()<br/>library_layers()<br/>closure()<br/>index_library()<br/>module_of()<br/>… +2"]:::c79
        n_orchestrator_mockups_py["<b>mockups.py</b><br/>mockup_csp()<br/>server_origin()<br/>MockupError<br/>log()<br/>inject_shim()<br/>copy_mockups()<br/>read_index()<br/>feedback_rows()<br/>… +3"]:::c79
        n_orchestrator_orchestrator_py["<b>orchestrator.py</b><br/>UsageError<br/>say()<br/>fail()<br/>parser_for()<br/>resolve_project()<br/>instance()<br/>project_data_dir()<br/>command_serve()<br/>… +21"]:::c79
        n_orchestrator_project_py["<b>project.py</b><br/>ProjectError<br/>_check_name()<br/>_actors()<br/>coordinator_name()<br/>actor_role()<br/>owned_sections()<br/>known_actors()<br/>_named_paths()<br/>… +6"]:::c79
        n_orchestrator_provision_py["<b>provision.py</b><br/>code_exclude()<br/>ProvisionError<br/>log()<br/>render()<br/>replace()<br/>project_config()<br/>init()<br/>repository_root()<br/>… +28"]:::c79
        n_orchestrator_repository_py["<b>repository.py</b><br/>is_ignored()<br/>language_of()<br/>scan()<br/>on_error()"]:::c79
        n_orchestrator_rules_py["<b>rules.py</b><br/>RulesError<br/>cells()<br/>lessons()<br/>load()"]:::c79
        n_orchestrator_sails_py["<b>sails.py</b><br/>SailsError<br/>log()<br/>quote()<br/>module_section()<br/>reachable()<br/>transitive_reduction()<br/>cycles()<br/>legend()<br/>… +7"]:::c79
        n_orchestrator_screens_py["<b>screens.py</b><br/>ScreensError<br/>parse()<br/>close()<br/>load()<br/>screenshot()<br/>derive()<br/>feature_blockers()<br/>store_screenshot()<br/>… +1"]:::c79
        n_orchestrator_server_py["<b>server.py</b><br/>authorship_fields()<br/>_resource_refusal()<br/>authorize()<br/>apply_authorship()<br/>OrchestratorHandler<br/>log_message()<br/>send_json()<br/>send_error_json()<br/>… +49"]:::c79
        n_orchestrator_static_color_chips_js["<b>color-chips.js</b>"]:::c79
        n_orchestrator_static_design_showcase_js["<b>design-showcase.js</b>"]:::c79
        n_orchestrator_static_mockup_size_js["<b>mockup-size.js</b>"]:::c79
        n_orchestrator_static_refresh_js["<b>refresh.js</b>"]:::c79
        n_orchestrator_static_trees_js["<b>trees.js</b>"]:::c79
        n_orchestrator_tests_test_design_js["<b>test_design.js</b>"]:::c79
        n_orchestrator_tests_test_design_js_py["<b>test_design_js.py</b><br/>DesignLogicTest<br/>test_design_logic()"]:::c79
        n_orchestrator_tests_test_mockup_shim_js["<b>test_mockup_shim.js</b><br/>load()"]:::c79
        n_orchestrator_tests_test_mockup_shim_js_py["<b>test_mockup_shim_js.py</b><br/>MockupShimTest<br/>test_shim()"]:::c79
        n_orchestrator_tests_test_mockup_size_js["<b>test_mockup_size.js</b>"]:::c79
        n_orchestrator_tests_test_mockup_size_js_py["<b>test_mockup_size_js.py</b><br/>MockupSizeTest<br/>test_mockup_size()"]:::c79
        n_orchestrator_tests_test_refresh_js["<b>test_refresh.js</b><br/>fakeDetails()<br/>labels()"]:::c79
        n_orchestrator_tests_test_refresh_js_py["<b>test_refresh_js.py</b><br/>RefreshLogicTest<br/>test_refresh_logic()"]:::c79
        n_orchestrator_tests_test_trees_js["<b>test_trees.js</b><br/>node()"]:::c79
        n_orchestrator_tests_test_trees_js_py["<b>test_trees_js.py</b><br/>TreeLogicTest<br/>test_tree_logic()"]:::c79
        n_orchestrator_trees_py["<b>trees.py</b><br/>method_name()<br/>read_catalog()<br/>_node()<br/>_pick()<br/>_Members<br/>add()<br/>_module_members()<br/>file_node()<br/>… +13"]:::c79
        n_orchestrator_workplace_py["<b>workplace.py</b><br/>_common_dir()<br/>_origin_url()<br/>repository_name()<br/>git_identity()<br/>_port_of()<br/>is_listening()<br/>applications()<br/>describe()"]:::c79
    end
    subgraph n_sg_orchestrator_tests["orchestrator/tests"]
        n_orchestrator_tests_support_py["support.py"]:::c82
        n_orchestrator_tests_test_api_py["test_api.py"]:::c82
        n_orchestrator_tests_test_authorize_py["test_authorize.py"]:::c82
        n_orchestrator_tests_test_checkmeta_py["test_checkmeta.py"]:::c82
        n_orchestrator_tests_test_codemap_py["test_codemap.py"]:::c82
        n_orchestrator_tests_test_declarations_py["test_declarations.py"]:::c82
        n_orchestrator_tests_test_launcher_py["test_launcher.py"]:::c82
        n_orchestrator_tests_test_orchestrator_py["test_orchestrator.py"]:::c82
        n_orchestrator_tests_test_project_py["test_project.py"]:::c82
        n_orchestrator_tests_test_provision_py["test_provision.py"]:::c82
        n_orchestrator_tests_test_sails_tooling_py["test_sails_tooling.py"]:::c82
        n_orchestrator_tests_test_trees_py["test_trees.py"]:::c82
        n_orchestrator_tests_test_workplace_py["test_workplace.py"]:::c82
    end
    n_orchestrator_client_py --> n_orchestrator_trees_py
    n_orchestrator_codemap_py --> n_orchestrator_declarations_py
    n_orchestrator_codemap_py --> n_orchestrator_trees_py
    n_orchestrator_launcher_py --> n_orchestrator_project_py
    n_orchestrator_launcher_py --> n_orchestrator_server_py
    n_orchestrator_library_usage_py --> n_orchestrator_architecture_py
    n_orchestrator_library_usage_py --> n_orchestrator_repository_py
    n_orchestrator_mockups_py --> n_orchestrator_project_py
    n_orchestrator_orchestrator_py --> n_orchestrator_client_py
    n_orchestrator_orchestrator_py --> n_orchestrator_codemap_py
    n_orchestrator_orchestrator_py --> n_orchestrator_launcher_py
    n_orchestrator_orchestrator_py --> n_orchestrator_project_py
    n_orchestrator_orchestrator_py --> n_orchestrator_provision_py
    n_orchestrator_provision_py --> n_orchestrator_architecture_py
    n_orchestrator_provision_py --> n_orchestrator_checkmeta_py
    n_orchestrator_provision_py --> n_orchestrator_client_py
    n_orchestrator_provision_py --> n_orchestrator_features_py
    n_orchestrator_provision_py --> n_orchestrator_glossary_py
    n_orchestrator_provision_py --> n_orchestrator_project_py
    n_orchestrator_provision_py --> n_orchestrator_rules_py
    n_orchestrator_sails_py --> n_orchestrator_architecture_py
    n_orchestrator_sails_py --> n_orchestrator_project_py
    n_orchestrator_server_py --> n_orchestrator_architecture_py
    n_orchestrator_server_py --> n_orchestrator_checkmeta_py
    n_orchestrator_server_py --> n_orchestrator_db_py
    n_orchestrator_server_py --> n_orchestrator_designtokens_py
    n_orchestrator_server_py --> n_orchestrator_features_py
    n_orchestrator_server_py --> n_orchestrator_glossary_py
    n_orchestrator_server_py --> n_orchestrator_mockups_py
    n_orchestrator_server_py --> n_orchestrator_project_py
    n_orchestrator_server_py --> n_orchestrator_repository_py
    n_orchestrator_server_py --> n_orchestrator_rules_py
    n_orchestrator_server_py --> n_orchestrator_sails_py
    n_orchestrator_server_py --> n_orchestrator_screens_py
    n_orchestrator_server_py --> n_orchestrator_trees_py
    n_orchestrator_server_py --> n_orchestrator_workplace_py
    n_orchestrator_tests_support_py --> n_orchestrator_project_py
    n_orchestrator_tests_support_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_api_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_authorize_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_authorize_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_architecture_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_checkmeta_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_codemap_py --> n_orchestrator_codemap_py
    n_orchestrator_tests_test_declarations_py --> n_orchestrator_declarations_py
    n_orchestrator_tests_test_launcher_py --> n_orchestrator_launcher_py
    n_orchestrator_tests_test_mockup_shim_js_py --> n_orchestrator_mockups_py
    n_orchestrator_tests_test_orchestrator_py --> n_orchestrator_orchestrator_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_architecture_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_db_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_designtokens_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_features_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_glossary_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_library_usage_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_mockups_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_rules_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_sails_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_screens_py
    n_orchestrator_tests_test_project_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_provision_py --> n_orchestrator_architecture_py
    n_orchestrator_tests_test_provision_py --> n_orchestrator_orchestrator_py
    n_orchestrator_tests_test_provision_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_provision_py --> n_orchestrator_provision_py
    n_orchestrator_tests_test_provision_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_sails_tooling_py --> n_orchestrator_library_usage_py
    n_orchestrator_tests_test_sails_tooling_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_sails_tooling_py --> n_orchestrator_sails_py
    n_orchestrator_tests_test_trees_py --> n_orchestrator_architecture_py
    n_orchestrator_tests_test_trees_py --> n_orchestrator_trees_py
    n_orchestrator_tests_test_workplace_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_workplace_py --> n_orchestrator_workplace_py
    n_orchestrator_workplace_py --> n_orchestrator_checkmeta_py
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
| `orchestrator/architecture.py` | Nacteni a kontrola souboru architektury (moduly, typy, metody). | – | – | `ArchitectureError`, `_text()`, `_require()`, `_method()`, `_type()`, `_field()`, `_interface()`, `_file()`, `_test()`, `_directory()`, `is_external()`, `parse()`, `read_raw()`, `load()`, `assign_section()`, `merge_files()`, `source_files()`, `load_all()` |
| `orchestrator/checkmeta.py` | Metadata kontrol (cas, zdroje, git) a zapis historie behu kontrol jen pri zmene. | – | – | `utc_now()`, `iso()`, `parse_iso()`, `is_stale()`, `find_git()`, `_git_dir()`, `_read_ref()`, `git_info()`, `sources()`, `build()`, `fingerprint()`, `init_table()`, `record()`, `history()` |
| `orchestrator/client.py` | Klient REST API pro prikazovou radku (agenti a koordinator). | – | – | `http()`, `project_config()`, `base_url()`, `parse_pairs()`, `writer_name()`, `warn_without_actor()`, `verify_project()`, `finish()`, `command_wait()`, `command_tree()`, `main()` |
| `orchestrator/codemap.py` | Generator mapy kodu (Mermaid) a lint hlavicek souboru a zavislosti. | – | – | `parse_header()`, `is_excluded()`, `git_visible_files()`, `is_blank()`, `scan_files()`, `component_of()`, `first_comment()`, `parse_file()`, `shortest()`, `resolve_python()`, `resolve_references()`, `node_id()`, `clean()`, `class_defs()`, `render_overview()`, `slug()`, `render_component()`, `analyze()`, `lint()`, `is_test()`, `undocumented()`, `generate()`, `strip_line_comment()`, `scripted_types()`, `layer_depths()`, `depth()`, `is_external()`, `emit_architecture()`, `read_normalized()`, `stored_title()`, `stale_outputs()`, `main()` |
| `orchestrator/db.py` | Datova vrstva: schema SQLite a obecne operace nad zdroji. | – | – | `configure()`, `ValidationError`, `now_iso()`, `connect()`, `_quoted()`, `init_db()`, `_coerce()`, `_add_event()`, `_decorate()`, `get_row()`, `_exists()`, `_check_rules()`, `new_values()`, `create_row()`, `update_row()`, `list_changes()`, `list_rows()`, `list_events()`, `get_state()`, `set_state()`, `summary()` |
| `orchestrator/declarations.py` | Cteni verejnych deklaraci a jejich popisu z C, C++ a Pythonu. | – | – | `clean_comment()`, `_file_type()`, `_new_type()`, `_finish()`, `interfaces()`, `_split_code_and_comments()`, `_comment_above()`, `_comment_after()`, `_strip_angles()`, `_normalize()`, `_access_of()`, `_class_head()`, `_function_name()`, `_field_name()`, `_signature()`, `c_types()`, `visible()`, `current()`, `purpose()`, `add_function()`, `add_field()`, `closing_brace()`, `_python_note()`, `clean_comment_text()`, `_python_signature()`, `_top_level()`, `python_types()` |
| `orchestrator/designtokens.py` | Rozbor design-tokens.css zavazneho mockupu a stranka zive ukazky design systemu. | – | – | `TokensError`, `unique()`, `read_css()`, `parse()`, `safe_inline()`, `build_page()` |
| `orchestrator/features.py` | Katalog funkci aplikaci a odvozeni jejich stavu z vysledku testu a bran. | – | – | `FeaturesError`, `split_list()`, `parse()`, `close()`, `load()`, `latest()`, `derive()` |
| `orchestrator/glossary.py` | Nacteni slovnicku pojmu projektu z Markdownu. | – | – | `GlossaryError`, `parse()`, `close()`, `load()` |
| `orchestrator/launcher.py` | Beh portalu na pozadi: start, stop, restart, status, pid soubor a log v datove slozce, kontrola portu. | – | – | `LauncherError`, `data_dir()`, `target()`, `stamp()`, `log_line()`, `port_in_use()`, `read_pid()`, `process_alive()`, `port_reply()`, `reported_pid()`, `candidate_ports()`, `probe()`, `running()`, `unresponsive_text()`, `unresponsive_hint()`, `unresponsive_error()`, `running_pid()`, `remove_pid_file()`, `check_port_free()`, `start()`, `stop()`, `restart()`, `status()`, `serve()`, `open_browser()` |
| `orchestrator/library_usage.py` | Generator pouziti knihovny moduly projektu (includy, symboly, rozdil proti @depends). | – | – | `read_head()`, `tags()`, `depends_list()`, `library_component()`, `library_layers()`, `closure()`, `index_library()`, `module_of()`, `scan()`, `main()` |
| `orchestrator/mockups.py` | Kopie mockupu GUI do datove slozky a import pripominek k mockupum do zpetne vazby. | – | – | `mockup_csp()`, `server_origin()`, `MockupError`, `log()`, `inject_shim()`, `copy_mockups()`, `read_index()`, `feedback_rows()`, `request()`, `import_feedback()`, `main()` |
| `orchestrator/orchestrator.py` | Jediny vstupni bod nastroje: rozbor prikazove radky a volani modulu (sluzba, klient, kostra, lint, testy). | – | – | `UsageError`, `say()`, `fail()`, `parser_for()`, `resolve_project()`, `instance()`, `project_data_dir()`, `command_serve()`, `command_start()`, `command_stop()`, `command_restart()`, `command_status()`, `command_open()`, `command_client()`, `split_list()`, `command_init()`, `command_check()`, `command_import()`, `command_layers()`, `command_lint()`, `command_junit()`, `command_backup()`, `command_localize()`, `command_doctor()`, `command_test()`, `command_help()`, `help_text()`, `split_arguments()`, `main()` |
| `orchestrator/project.py` | Nacteni a kontrola projektove konfigurace project.json. | – | – | `ProjectError`, `_check_name()`, `_actors()`, `coordinator_name()`, `actor_role()`, `owned_sections()`, `known_actors()`, `_named_paths()`, `_single_path()`, `_pages()`, `_mockups()`, `_gui_documents()`, `_gui()`, `load_project()` |
| `orchestrator/provision.py` | Zalozeni portalu a kostry projektu ze sablon, kontrola kostry, import navrhu a zaloha dat. | – | – | `code_exclude()`, `ProvisionError`, `log()`, `render()`, `replace()`, `project_config()`, `init()`, `repository_root()`, `library_prefixes()`, `design_problems()`, `lint_extra()`, `layers_map()`, `layers_text()`, `layers_problems()`, `write_layers()`, `roadmap_phases()`, `unfilled()`, `check()`, `run_tool()`, `import_design()`, `has_layers()`, `lint_arguments()`, `import_code()`, `uses_library()`, `import_library()`, `import_sails()`, `import_roadmap()`, `import_all()`, `junit_suites()`, `suite_status()`, `head_commit_time()`, `stale_files()`, `import_junit()`, `localize()`, `backup()`, `doctor()` |
| `orchestrator/repository.py` | Sken adresaru repozitare a porovnani se zamyslenou strukturou. | – | – | `is_ignored()`, `language_of()`, `scan()`, `on_error()` |
| `orchestrator/rules.py` | Nacteni pravidel projektu a tabulky poznatku z Markdownu. | – | – | `RulesError`, `cells()`, `lessons()`, `load()` |
| `orchestrator/sails.py` | Generator segmentovanych plachet zavislosti s legendou a seznamem porušeni. | – | – | `SailsError`, `log()`, `quote()`, `module_section()`, `reachable()`, `transitive_reduction()`, `cycles()`, `legend()`, `overview_dot()`, `segment_dot()`, `render()`, `library_usage()`, `library_usage_full()`, `build()`, `main()` |
| `orchestrator/screens.py` | Katalog obrazovek GUI, snimky implementace a stav shody s mockupem. | – | – | `ScreensError`, `parse()`, `close()`, `load()`, `screenshot()`, `derive()`, `feature_blockers()`, `store_screenshot()`, `main()` |
| `orchestrator/server.py` | HTTP server: REST API, staticke webGUI, nahledy. | – | – | `authorship_fields()`, `_resource_refusal()`, `authorize()`, `apply_authorship()`, `OrchestratorHandler`, `log_message()`, `send_json()`, `send_error_json()`, `read_json_body()`, `is_local_request()`, `actor()`, `authorize()`, `do_GET()`, `do_POST()`, `do_PATCH()`, `do_PUT()`, `route()`, `route_api()`, `workplace()`, `route_codemaps()`, `document_index()`, `route_documents()`, `diagram_index()`, `route_diagrams()`, `check_starts()`, `record_check()`, `route_modules()`, `route_trees()`, `route_repository()`, `route_library()`, `route_glossary()`, `route_features()`, `route_sails()`, `gui_tokens_path()`, `gui_design()`, `route_gui_tokens()`, `route_gui()`, `route_pages()`, `route_rules()`, `load_screens()`, `route_screens()`, `send_file_nocache()`, `route_mockups()`, `mockup_csp()`, `create_screen_review()`, `reference_check()`, `module_section()`, `preview_file()`, `create_preview()`, `send_preview_image()`, `route_resource()`, `send_file()`, `serve_static()`, `markdown_title()`, `html_title()`, `make_server()`, `main()` |
| `orchestrator/static/color-chips.js` | Barvy v textu: rozpoznani #RRGGBB a rgb(a)(...), kontrast WCAG a vzorky barev v dokumentech. | – | – | – |
| `orchestrator/static/design-showcase.js` | Ziva ukazka design systemu mockupu: barvy s kontrastem WCAG, typografie, rohy, mezery, stiny a komponenty. | – | – | – |
| `orchestrator/static/mockup-size.js` | Vyska ramce mockupu podle obsahu: minimum podle rezimu, strop a ochrana proti cyklu rustu. | – | – | – |
| `orchestrator/static/refresh.js` | Bezpecne automaticke obnoveni webGUI (neprekreslit pri psani, zachovat scroll, rozbaleni a rozepsany text) a ciste funkce stavu zaznamu. | – | – | – |
| `orchestrator/static/trees.js` | Zalozka Stromy: skladba (vrstva, modul, soubor, typ, funkce) a zavislosti modulu jako node-link strom. | – | – | – |
| `orchestrator/tests/test_design.js` | Jednotkove testy barev v textu, kontrastu WCAG a vyberu vzorku ukazky design systemu. | – | – | – |
| `orchestrator/tests/test_design_js.py` | Napojeni JS testu static/color-chips.js a design-showcase.js na unittest orchestratoru. | – | – | `DesignLogicTest`, `test_design_logic()` |
| `orchestrator/tests/test_mockup_shim.js` | Jednotkove testy skriptu vlozeneho do kopii mockupu: fetch bez site, ack ulozeni a seznam pripominek. | – | – | `load()` |
| `orchestrator/tests/test_mockup_shim_js.py` | Napojeni JS testu mockups.SHIM (fetch bez site, ack, seznam pripominek) na unittest orchestratoru. | – | – | `MockupShimTest`, `test_shim()` |
| `orchestrator/tests/test_mockup_size.js` | Jednotkove testy vysky ramce mockupu (static/mockup-size.js): minimum, strop, ochrana proti cyklu. | – | – | – |
| `orchestrator/tests/test_mockup_size_js.py` | Napojeni JS testu static/mockup-size.js na unittest orchestratoru. | – | – | `MockupSizeTest`, `test_mockup_size()` |
| `orchestrator/tests/test_refresh.js` | Jednotkove testy logiky automatickeho obnoveni webGUI (static/refresh.js). | – | – | `fakeDetails()`, `labels()` |
| `orchestrator/tests/test_refresh_js.py` | Napojeni JS testu static/refresh.js na unittest orchestratoru. | – | – | `RefreshLogicTest`, `test_refresh_logic()` |
| `orchestrator/tests/test_trees.js` | Jednotkove testy rozlozeni a sbalovani stromu webGUI (static/trees.js). | – | – | `node()` |
| `orchestrator/tests/test_trees_js.py` | Napojeni JS testu static/trees.js na unittest orchestratoru. | – | – | `TreeLogicTest`, `test_tree_logic()` |
| `orchestrator/trees.py` | Spojeni navrhu a architektury z kodu do stromu skladby a zavislosti. | – | – | `method_name()`, `read_catalog()`, `_node()`, `_pick()`, `_Members`, `add()`, `_module_members()`, `file_node()`, `state_of()`, `_module_state()`, `_line()`, `_differs()`, `_walk()`, `_data_tree()`, `keep()`, `types_of()`, `_key_tree()`, `_interface_nodes()`, `text()`, `edges()`, `build()` |
| `orchestrator/workplace.py` | Jmeno repozitare, pracovni slozka a porty aplikaci projektu pro zahlavi webGUI. | – | – | `_common_dir()`, `_origin_url()`, `repository_name()`, `git_identity()`, `_port_of()`, `is_listening()`, `applications()`, `describe()` |
