# Mapa kódu – ithaca-lib: `orchestrator/tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_orchestrator_tests["orchestrator/tests"]
        n_orchestrator_tests_support_py["<b>support.py</b><br/>PortalCase<br/>setUp()<br/>tearDown()<br/>prepare()<br/>start_server()<br/>stop_server()<br/>call()<br/>raw()<br/>… +1"]:::c82
        n_orchestrator_tests_test_api_py["<b>test_api.py</b><br/>ApiTest<br/>test_journal_create_and_filter()<br/>test_validation_errors()<br/>test_question_answer_sets_status_and_user_event()<br/>test_links()<br/>test_previews_copy_and_serve_image()<br/>test_previews_are_authorized_before_the_file_is_copied()<br/>test_streams_link_journal_and_backlog()<br/>… +24"]:::c82
        n_orchestrator_tests_test_authorize_py["<b>test_authorize.py</b><br/>RoleTest<br/>load()<br/>test_effective_roles()<br/>test_coordinator_without_owner_of_default_section()<br/>test_actors_key_is_optional_and_validated()<br/>test_known_actors_lists_how_to_fix_the_name()<br/>test_authorize_is_one_function_for_every_write()<br/>AuthorizeCase<br/>… +27"]:::c82
        n_orchestrator_tests_test_checkmeta_py["<b>test_checkmeta.py</b><br/>fake_git()<br/>memory_db()<br/>ExternalDependencyTest<br/>test_library_dependency_is_external_not_unknown()<br/>test_colon_without_parts_still_warns()<br/>GitInfoTest<br/>setUp()<br/>tearDown()<br/>… +18"]:::c82
        n_orchestrator_tests_test_codemap_py["<b>test_codemap.py</b><br/>write()<br/>CodemapTest<br/>setUp()<br/>tearDown()<br/>test_header_component_and_edge_in_diagram()<br/>test_emit_architecture()<br/>test_emit_architecture_keeps_external_dependencies()<br/>test_undocumented_public_names_skip_tests()<br/>… +14"]:::c82
        n_orchestrator_tests_test_declarations_py["<b>test_declarations.py</b><br/>Logger<br/>limit()<br/>Note<br/>add()<br/>_hidden()<br/>_Private<br/>run()<br/>later()<br/>… +10"]:::c82
        n_orchestrator_tests_test_launcher_py["<b>test_launcher.py</b><br/>free_port()<br/>LauncherCase<br/>setUp()<br/>write_config()<br/>cli()<br/>target()<br/>started_pid()<br/>resume_quietly()<br/>… +17"]:::c82
        n_orchestrator_tests_test_orchestrator_py["<b>test_orchestrator.py</b><br/>EntryCase<br/>setUp()<br/>run_entry()<br/>project()<br/>DispatchTest<br/>test_command_table_is_the_documented_set()<br/>test_service_commands_reach_the_launcher_with_the_project_target()<br/>test_service_output_says_what_happened()<br/>… +20"]:::c82
        n_orchestrator_tests_test_project_py["<b>test_project.py</b><br/>ServerCase<br/>setUp()<br/>tearDown()<br/>prepare()<br/>raw()<br/>call()<br/>generate()<br/>ProjectTest<br/>… +63"]:::c82
        n_orchestrator_tests_test_provision_py["<b>test_provision.py</b><br/>ProvisionCase<br/>setUp()<br/>tearDown()<br/>init()<br/>start()<br/>get()<br/>write_design()<br/>InitTest<br/>… +52"]:::c82
        n_orchestrator_tests_test_sails_tooling_py["<b>test_sails_tooling.py</b><br/>write()<br/>LibraryUsageOptionsTest<br/>setUp()<br/>scan()<br/>test_prefix_stripped()<br/>test_direct_default()<br/>test_exclude()<br/>test_transitive()<br/>… +4"]:::c82
        n_orchestrator_tests_test_trees_py["<b>test_trees.py</b><br/>method()<br/>flat()<br/>build()<br/>TreeTest<br/>test_states_and_descriptions_from_design_and_code()<br/>test_dependencies_in_both_directions()<br/>test_module_without_designed_types_has_nothing_extra()<br/>test_design_only_and_code_only()<br/>… +9"]:::c82
        n_orchestrator_tests_test_workplace_py["<b>test_workplace.py</b><br/>make_repo()<br/>RepositoryNameTest<br/>test_name_from_url_forms()<br/>GitIdentityTest<br/>setUp()<br/>tearDown()<br/>test_name_from_origin_and_folder_is_worktree_root()<br/>test_without_origin_name_is_checkout_folder()<br/>… +10"]:::c82
    end
    subgraph n_sg_orchestrator["orchestrator"]
        n_orchestrator_architecture_py["architecture.py"]:::c79
        n_orchestrator_checkmeta_py["checkmeta.py"]:::c79
        n_orchestrator_codemap_py["codemap.py"]:::c79
        n_orchestrator_db_py["db.py"]:::c79
        n_orchestrator_declarations_py["declarations.py"]:::c79
        n_orchestrator_designtokens_py["designtokens.py"]:::c79
        n_orchestrator_features_py["features.py"]:::c79
        n_orchestrator_glossary_py["glossary.py"]:::c79
        n_orchestrator_launcher_py["launcher.py"]:::c79
        n_orchestrator_library_usage_py["library_usage.py"]:::c79
        n_orchestrator_mockups_py["mockups.py"]:::c79
        n_orchestrator_orchestrator_py["orchestrator.py"]:::c79
        n_orchestrator_project_py["project.py"]:::c79
        n_orchestrator_provision_py["provision.py"]:::c79
        n_orchestrator_rules_py["rules.py"]:::c79
        n_orchestrator_sails_py["sails.py"]:::c79
        n_orchestrator_screens_py["screens.py"]:::c79
        n_orchestrator_server_py["server.py"]:::c79
        n_orchestrator_trees_py["trees.py"]:::c79
        n_orchestrator_workplace_py["workplace.py"]:::c79
    end
    n_orchestrator_tests_support_py --> n_orchestrator_project_py
    n_orchestrator_tests_support_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_api_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_api_py --> n_orchestrator_tests_support_py
    n_orchestrator_tests_test_authorize_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_authorize_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_authorize_py --> n_orchestrator_tests_support_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_architecture_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_checkmeta_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_project_py
    n_orchestrator_tests_test_checkmeta_py --> n_orchestrator_tests_test_project_py
    n_orchestrator_tests_test_codemap_py --> n_orchestrator_codemap_py
    n_orchestrator_tests_test_declarations_py --> n_orchestrator_declarations_py
    n_orchestrator_tests_test_launcher_py --> n_orchestrator_launcher_py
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
    n_orchestrator_tests_test_trees_py --> n_orchestrator_tests_support_py
    n_orchestrator_tests_test_trees_py --> n_orchestrator_trees_py
    n_orchestrator_tests_test_workplace_py --> n_orchestrator_server_py
    n_orchestrator_tests_test_workplace_py --> n_orchestrator_workplace_py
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
| `orchestrator/tests/support.py` | Spolecna priprava testu: minimalni projekt, server na volnem portu, volani API pod zvolenym jmenem. | orchestrator | – | `PortalCase`, `setUp()`, `tearDown()`, `prepare()`, `start_server()`, `stop_server()`, `call()`, `raw()`, `refused()` |
| `orchestrator/tests/test_api.py` | Testy REST API nad docasnou databazi (zdroje, filtry, stav, historie zmen, pravidla dat). | orchestrator | – | `ApiTest`, `test_journal_create_and_filter()`, `test_validation_errors()`, `test_question_answer_sets_status_and_user_event()`, `test_links()`, `test_previews_copy_and_serve_image()`, `test_previews_are_authorized_before_the_file_is_copied()`, `test_streams_link_journal_and_backlog()`, `test_migration_adds_new_columns()`, `test_since_id_and_order()`, `test_state_and_persistence_across_restart()`, `test_foreign_host_and_origin_are_rejected()`, `test_static_page_and_traversal()`, `test_concurrent_writes()`, `test_server_writes_nothing_into_journal_on_its_own()`, `MetaTest`, `test_meta_lists_all_resources_project_and_fixed_fields()`, `test_default_section_is_the_projects()`, `test_project_routes_answer_without_optional_files()`, `test_server_needs_a_project()`, `DataRulesTest`, `test_backlog_statuses_and_accept_needs_commit()`, `test_backlog_duplicate_needs_existing_other_row()`, `test_findings_code_is_unique_and_duplicate_status()`, `test_concurrent_posts_with_one_code_create_one_finding()`, `test_decisions_decided_by_and_supersedes()`, `test_journal_commit_and_branch_are_create_only()`, `test_history_records_only_real_changes_oldest_first()`, `test_contract_change_request_keeps_history()`, `test_summary_counts_open_tasks()`, `test_generated_resources_need_source()`, `test_required_field_cannot_be_emptied()` |
| `orchestrator/tests/test_authorize.py` | Testy pravidel zapisu: kazda povolena i odmitnuta cesta vcetne zprav, ktere rikaji, co udelat. | orchestrator | – | `RoleTest`, `load()`, `test_effective_roles()`, `test_coordinator_without_owner_of_default_section()`, `test_actors_key_is_optional_and_validated()`, `test_known_actors_lists_how_to_fix_the_name()`, `test_authorize_is_one_function_for_every_write()`, `AuthorizeCase`, `body()`, `prepare()`, `UnknownActorTest`, `test_write_without_role_is_refused_with_instructions()`, `test_write_without_any_name_says_that_no_name_was_given()`, `test_reading_needs_no_role()`, `ResourceByRoleTest`, `test_matrix_of_roles_and_resources()`, `test_patch_follows_the_same_resource_rule()`, `test_refusals_say_what_to_do_instead()`, `test_state_keys()`, `SectionRuleTest`, `test_agent_writes_only_into_own_section()`, `test_coordinators_and_user_write_anywhere()`, `test_reviewer_and_generator_write_into_any_section()`, `test_patch_checks_stored_and_new_section()`, `test_agent_without_section_writes_only_three_resources_into_default_section()`, `FieldRuleTest`, `test_contract_status()`, `test_feedback_decision()`, `test_backlog_accept_and_answer()`, `test_finding_statuses()`, `AuthorshipTest`, `test_server_fills_author_agent_and_reviewer()`, `test_explicit_own_name_passes_and_foreign_name_is_refused()`, `test_coordinator_and_user_may_record_for_someone_else()`, `test_check_reviewer_follows_who_changes_the_status()` |
| `orchestrator/tests/test_checkmeta.py` | Testy checkmeta.py a vysledku kontrol v API (/api/modules, /api/glossary, /api/check-runs). | orchestrator | – | `fake_git()`, `memory_db()`, `ExternalDependencyTest`, `test_library_dependency_is_external_not_unknown()`, `test_colon_without_parts_still_warns()`, `GitInfoTest`, `setUp()`, `tearDown()`, `test_branch_and_short_commit_from_parent_folder()`, `test_worktree_file_with_commondir_and_packed_refs()`, `test_detached_head()`, `test_missing_git_gives_null()`, `test_broken_git_does_not_raise()`, `CheckResultTest`, `build()`, `count_rows()`, `test_status_ok_warnings_error()`, `test_metadata()`, `test_written_only_on_change()`, `test_git_change_alone_is_not_recorded()`, `test_older_than_24_hours_is_stale()`, `CheckApiTest`, `prepare()`, `test_modules_check_ok_with_git_and_history()`, `test_glossary_warnings_carry_metadata()`, `test_invariant_checklist_unchanged()` |
| `orchestrator/tests/test_codemap.py` | Testy generatoru mapy kodu a lintu hlavicek a zavislosti. | orchestrator | – | `write()`, `CodemapTest`, `setUp()`, `tearDown()`, `test_header_component_and_edge_in_diagram()`, `test_emit_architecture()`, `test_emit_architecture_keeps_external_dependencies()`, `test_undocumented_public_names_skip_tests()`, `test_lint_clean()`, `test_lint_reports_missing_header_and_undeclared_dependency()`, `test_empty_files_are_skipped_by_lint_map_and_architecture()`, `test_import_from_a_package_with_an_empty_init_reaches_the_module()`, `test_relative_import_resolves_from_the_source_folder()`, `test_absolute_import_with_several_matches_takes_the_shortest_path()`, `test_relative_import_beyond_the_root_and_package_before_module()`, `test_lint_layer_rules()`, `test_angle_include_creates_edge_and_missing_layer_is_error()`, `test_system_include_is_not_matched_to_own_file()`, `test_indented_example_is_not_a_header()`, `test_script_reference_with_a_path_does_not_match_a_same_named_file()`, `test_order_does_not_depend_on_the_platform()`, `test_check_ignores_line_endings_and_folder_name()` |
| `orchestrator/tests/test_declarations.py` | Testy cteni typu, funkci, metod a polozek s popisem z C, C++ a Pythonu. | orchestrator | – | `Logger`, `limit()`, `Note`, `add()`, `_hidden()`, `_Private`, `run()`, `later()`, `by_name()`, `methods()`, `CTypesTest`, `test_cpp_types_fields_methods_and_free_functions()`, `test_c_api_with_typedef_struct_macros_and_extern_c()`, `PythonTypesTest`, `test_docstrings_comments_fields_and_private_names()`, `test_syntax_error_returns_none()`, `InterfaceTagTest`, `test_tags_in_any_comment_style()` |
| `orchestrator/tests/test_launcher.py` | Testy spoustece (launcher.py): beh na pozadi, pid soubor a log, kontrola portu, cizi proces se nezabiji. | orchestrator | – | `free_port()`, `LauncherCase`, `setUp()`, `write_config()`, `cli()`, `target()`, `started_pid()`, `resume_quietly()`, `sleeper()`, `BackgroundServiceTest`, `test_start_status_stop_and_restart()`, `test_refuses_a_busy_port_and_starts_nothing()`, `test_stale_pid_file_is_removed_and_does_not_block_start()`, `test_never_kills_a_process_that_is_not_its_own()`, `test_port_changed_in_config_while_running_does_not_orphan_the_server()`, `test_own_server_that_does_not_answer_is_reported_and_never_killed()`, `test_port_reply_tells_who_is_on_the_port()`, `test_start_fails_cleanly_when_the_server_dies()`, `test_serve_runs_in_foreground_and_is_visible_to_status_and_stop()`, `TargetTest`, `test_data_dir_order_environment_then_config_then_default()`, `test_missing_port_or_broken_config_is_an_error_with_a_hint()`, `test_status_reads_project_from_argument_or_environment()`, `test_service_commands_need_a_project()`, `test_open_starts_the_portal_and_opens_its_address()` |
| `orchestrator/tests/test_orchestrator.py` | Testy vstupniho bodu orchestrator.py (rozbor prikazove radky, predani modulum) a shody napovedy s navody. | orchestrator | – | `EntryCase`, `setUp()`, `run_entry()`, `project()`, `DispatchTest`, `test_command_table_is_the_documented_set()`, `test_service_commands_reach_the_launcher_with_the_project_target()`, `test_service_output_says_what_happened()`, `test_client_arguments_pass_through_unchanged()`, `test_init_and_doctor_need_no_project()`, `test_check_and_layers_reach_provision()`, `test_import_and_backup_use_the_shared_data_folder()`, `test_lint_builds_arguments_from_the_project()`, `test_junit_takes_run_section_and_path()`, `test_test_runs_the_suite_and_the_lint_of_the_tool()`, `test_own_layers_cover_every_component_of_the_tool()`, `UsageTest`, `test_help_lists_every_command()`, `test_unknown_command_and_bad_options_fail_with_a_hint()`, `test_project_commands_without_project_explain_what_to_pass()`, `GuideTest`, `test_readme_table_names_every_command()`, `test_guides_state_the_rules_a_tester_missed()`, `test_wrapper_template_passes_every_command_to_the_entry_point()`, `test_guides_say_how_a_project_adapts_the_tool()`, `test_removed_pieces_are_gone()`, `test_links_between_the_guides_resolve()`, `test_guides_do_not_mention_removed_paths()` |
| `orchestrator/tests/test_project.py` | Testy projektove konfigurace orchestratoru (project.json). | orchestrator | – | `ServerCase`, `setUp()`, `tearDown()`, `prepare()`, `raw()`, `call()`, `generate()`, `ProjectTest`, `test_meta_and_sections()`, `test_findings_crud()`, `test_test_results()`, `test_documents_listing()`, `test_document_read_returns_raw_markdown()`, `test_document_traversal_rejected()`, `test_diagrams_listing_and_headers()`, `test_diagrams_traversal_rejected()`, `test_modules_listing()`, `test_module_detail()`, `test_html_document_only_raw_with_sandbox()`, `test_orchestrator_manual_documents_listed()`, `test_mermaid_is_served_from_the_tool_folder()`, `test_architecture_per_section_files()`, `test_module_id_fields()`, `test_client_refuses_foreign_project()`, `test_glossary()`, `test_features_derived_state()`, `test_mockups_copied_and_served_sandboxed()`, `test_mockup_feedback_rows()`, `test_screens_review_and_feature_cap()`, `test_notes_links_and_posts()`, `test_reference_validation()`, `test_foreign_section_is_refused_without_journal_warning()`, `test_gui_design()`, `test_gui_design_tokens_showcase()`, `test_pages()`, `test_page_with_findings()`, `test_rules()`, `test_sails_generated()`, `test_broken_architecture_reported()`, `test_progress_field()`, `call_as()`, `test_coordinator_only_changes()`, `test_gates_and_checks()`, `test_repository_scan()`, `test_library_usage()`, `FeaturesParseTest`, `test_parse()`, `ScreensParseTest`, `test_inject_shim()`, `DesignTokensParseTest`, `GuiConfigTest`, `test_invalid_gui_rejected()`, `test_shim_opens_view()`, `test_mockup_previous_validated()`, `test_mockup_csp_origin()`, `ServerCommandLineTest`, `test_server_command_line_needs_project_data_dir_and_port()`, `SailsLogicTest`, `test_transitive_reduction()`, `test_cycles()`, `test_lessons_by_header()`, `test_feature_ends_at_other_heading()`, `test_rules_lessons()`, `GlossaryParseTest`, `ArchitectureParseTest`, `test_invalid()`, `test_layers_order_from_modules()`, `LoadProjectTest`, `write()`, `test_invalid_configs()`, `test_relative_paths()` |
| `orchestrator/tests/test_provision.py` | Testy zalozeni kostry (init, check, layers, lint, import, junit, backup, doctor), obalu run.sh a klienta. | orchestrator | – | `ProvisionCase`, `setUp()`, `tearDown()`, `init()`, `start()`, `get()`, `write_design()`, `InitTest`, `test_creates_skeleton_and_second_run_overwrites_nothing()`, `test_config_loads_and_owners_follow_sections()`, `test_nested_web_dir_keeps_paths_inside_repository()`, `test_rejects_bad_input()`, `CheckTest`, `test_fresh_skeleton_has_no_problems()`, `test_reports_each_kind_of_problem()`, `test_documented_design_example_passes_check()`, `test_documented_python_example_passes_check()`, `test_unfilled_places_are_listed_but_are_not_problems()`, `test_broken_config_is_one_problem()`, `LayersTest`, `test_map_is_generated_from_design_and_lint_extra()`, `test_code_architecture_is_skipped_until_there_is_code()`, `test_lint_extra_problems_and_broken_design()`, `ServerOverSkeletonTest`, `test_pages_load_without_warnings()`, `ImportTest`, `test_design_is_copied_stale_removed_and_invalid_blocks()`, `test_library_step_runs_only_when_the_design_depends_on_the_library()`, `test_roadmap_is_upserted_by_key()`, `test_roadmap_refuses_other_project_on_the_port()`, `GeneratorActorTest`, `test_import_and_junit_ignore_actor_from_environment()`, `test_agent_cannot_write_test_results_by_hand()`, `JunitTest`, `xml()`, `test_status_rules()`, `test_writes_results_and_gate_with_commit()`, `git()`, `test_file_older_than_head_commit_is_refused_and_allow_stale_marks_it()`, `test_repository_without_a_commit_does_not_block_but_says_so()`, `test_zero_tests_is_fail_and_command_line_returns_one()`, `test_refuses_bad_input_and_other_project_without_writing()`, `BackupDoctorTest`, `test_backup_copies_database_and_refuses_overwrite()`, `test_doctor_lists_required_and_optional_tools()`, `test_command_line_returns_error_code_on_problem()`, `ClientConfigTest`, `run_client()`, `test_reads_and_writes_through_config()`, `test_write_without_actor_prints_the_refusal_and_returns_one()`, `test_refuses_write_when_title_differs()`, `test_does_not_probe_other_ports_when_portal_is_down()`, `test_missing_text_file_is_a_clean_error()`, `test_lists_modules_and_features_for_checking_ids()`, `test_unreadable_config_is_an_error()`, `WrapperWorktreeTest`, `help_lines()`, `test_localize_makes_a_project_owned_instance_that_the_wrapper_prefers()`, `test_worktrees_share_one_data_folder()`, `test_check_and_doctor_run_through_wrapper()` |
| `orchestrator/tests/test_sails_tooling.py` | Testy library_usage.py (--exclude, --depends-mode, --extra-separate) a driftu v sails.py. | orchestrator | – | `write()`, `LibraryUsageOptionsTest`, `setUp()`, `scan()`, `test_prefix_stripped()`, `test_direct_default()`, `test_exclude()`, `test_transitive()`, `test_extra_separate()`, `test_unknown_mode()`, `SailsDriftTest`, `test_drift_only_project_edges()` |
| `orchestrator/tests/test_trees.py` | Testy spojeni navrhu a kodu do stromu a cesty /api/trees. | orchestrator | – | `method()`, `flat()`, `build()`, `TreeTest`, `test_states_and_descriptions_from_design_and_code()`, `test_dependencies_in_both_directions()`, `test_module_without_designed_types_has_nothing_extra()`, `test_design_only_and_code_only()`, `TreeTextTest`, `test_overview_module_and_differences()`, `TreeApiTest`, `prepare()`, `test_api_returns_tree()`, `DataAndInterfaceTest`, `test_data_tree_keeps_structures_and_catalogs()`, `test_interfaces_are_compared_with_design()`, `test_catalog_file_is_read_and_bad_one_reported()` |
| `orchestrator/tests/test_workplace.py` | Testy popisu pracoviste (git bez spousteni gitu, aplikace ze stavu, /api/summary). | orchestrator | – | `make_repo()`, `RepositoryNameTest`, `test_name_from_url_forms()`, `GitIdentityTest`, `setUp()`, `tearDown()`, `test_name_from_origin_and_folder_is_worktree_root()`, `test_without_origin_name_is_checkout_folder()`, `test_worktree_reads_name_from_main_checkout_and_shows_own_folder()`, `test_no_git_gives_nulls_and_first_git_wins()`, `test_damaged_git_does_not_raise()`, `ApplicationsTest`, `test_only_valid_app_keys_sorted_with_probe()`, `test_limit()`, `test_is_listening_on_real_socket()`, `SummaryWorkplaceTest`, `call()`, `test_summary_has_repository_folder_and_applications()` |
