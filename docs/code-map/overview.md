# Mapa kódu – ithaca-lib: přehled komponent

Šipka vede od komponenty, která používá, ke komponentě, kterou používá; číslo je počet vazeb mezi soubory.

```mermaid
flowchart LR
    n_ap_python["<b>ap-python</b><br/>8 souboru"]:::c0
    n_ap_python_tests["<b>ap-python-tests</b><br/>12 souboru"]:::c1
    n_ap_tests["<b>ap-tests</b><br/>2 souboru"]:::c2
    n_ap_c["<b>ap_c</b><br/>11 souboru"]:::c3
    n_ap_c_tests["<b>ap_c-tests</b><br/>5 souboru"]:::c4
    n_ap_codec["<b>ap_codec</b><br/>4 souboru"]:::c5
    n_ap_codec_tests["<b>ap_codec-tests</b><br/>3 souboru"]:::c6
    n_ap_connection["<b>ap_connection</b><br/>10 souboru"]:::c7
    n_ap_connection_tests["<b>ap_connection-tests</b><br/>7 souboru"]:::c8
    n_ap_control["<b>ap_control</b><br/>11 souboru"]:::c9
    n_ap_control_tests["<b>ap_control-tests</b><br/>14 souboru"]:::c10
    n_ap_device["<b>ap_device</b><br/>12 souboru"]:::c11
    n_ap_device_tests["<b>ap_device-tests</b><br/>6 souboru"]:::c12
    n_ap_events["<b>ap_events</b><br/>3 souboru"]:::c13
    n_ap_events_tests["<b>ap_events-tests</b><br/>3 souboru"]:::c14
    n_ap_identity["<b>ap_identity</b><br/>4 souboru"]:::c15
    n_ap_identity_tests["<b>ap_identity-tests</b><br/>3 souboru"]:::c16
    n_ap_local_ui_tests["<b>ap_local_ui-tests</b><br/>2 souboru"]:::c17
    n_ap_local_web["<b>ap_local_web</b><br/>5 souboru"]:::c18
    n_ap_profile["<b>ap_profile</b><br/>3 souboru"]:::c19
    n_ap_profile_tests["<b>ap_profile-tests</b><br/>1 souboru"]:::c20
    n_ap_secure["<b>ap_secure</b><br/>26 souboru"]:::c21
    n_ap_secure_tests["<b>ap_secure-tests</b><br/>12 souboru"]:::c22
    n_ap_testkit["<b>ap_testkit</b><br/>2 souboru"]:::c23
    n_ap_transport["<b>ap_transport</b><br/>24 souboru"]:::c24
    n_ap_transport_tests["<b>ap_transport-tests</b><br/>10 souboru"]:::c25
    n_artifact["<b>artifact</b><br/>8 souboru"]:::c26
    n_artifact_python["<b>artifact-python</b><br/>11 souboru"]:::c27
    n_artifact_python_tests["<b>artifact-python-tests</b><br/>12 souboru"]:::c28
    n_artifact_tests["<b>artifact-tests</b><br/>14 souboru"]:::c29
    n_audio["<b>audio</b><br/>6 souboru"]:::c30
    n_audio_tests["<b>audio-tests</b><br/>3 souboru"]:::c31
    n_audio_port["<b>audio_port</b><br/>3 souboru"]:::c32
    n_audio_port_tests["<b>audio_port-tests</b><br/>1 souboru"]:::c33
    n_cb11_python["<b>cb11-python</b><br/>2 souboru"]:::c34
    n_cb11_blas["<b>cb11_blas</b><br/>2 souboru"]:::c35
    n_cb11_blas_tests["<b>cb11_blas-tests</b><br/>1 souboru"]:::c36
    n_cb11_c["<b>cb11_c</b><br/>2 souboru"]:::c37
    n_cb11_c_tests["<b>cb11_c-tests</b><br/>2 souboru"]:::c38
    n_cb11_conllu["<b>cb11_conllu</b><br/>2 souboru"]:::c39
    n_cb11_conllu_tests["<b>cb11_conllu-tests</b><br/>1 souboru"]:::c40
    n_cb11_graph["<b>cb11_graph</b><br/>2 souboru"]:::c41
    n_cb11_graph_tests["<b>cb11_graph-tests</b><br/>1 souboru"]:::c42
    n_cb11_net_kg2["<b>cb11_net_kg2</b><br/>2 souboru"]:::c43
    n_cb11_net_sv["<b>cb11_net_sv</b><br/>2 souboru"]:::c44
    n_cb11_ports["<b>cb11_ports</b><br/>4 souboru"]:::c45
    n_cb11_runtime["<b>cb11_runtime</b><br/>2 souboru"]:::c46
    n_cb11_weights["<b>cb11_weights</b><br/>2 souboru"]:::c47
    n_cb11_weights_tests["<b>cb11_weights-tests</b><br/>1 souboru"]:::c48
    n_cmake_tests["<b>cmake-tests</b><br/>11 souboru"]:::c49
    n_core["<b>core</b><br/>10 souboru"]:::c50
    n_core_tests["<b>core-tests</b><br/>9 souboru"]:::c51
    n_crypto["<b>crypto</b><br/>38 souboru"]:::c52
    n_crypto_python["<b>crypto-python</b><br/>1 souboru"]:::c53
    n_crypto_tests["<b>crypto-tests</b><br/>17 souboru"]:::c54
    n_crypto_platform["<b>crypto_platform</b><br/>18 souboru"]:::c55
    n_crypto_platform_tests["<b>crypto_platform-tests</b><br/>11 souboru"]:::c56
    n_examples["<b>examples</b><br/>8 souboru"]:::c57
    n_gui["<b>gui</b><br/>35 souboru"]:::c58
    n_gui_python["<b>gui-python</b><br/>2 souboru"]:::c59
    n_gui_python_tests["<b>gui-python-tests</b><br/>1 souboru"]:::c60
    n_gui_tests["<b>gui-tests</b><br/>13 souboru"]:::c61
    n_gui_c["<b>gui_c</b><br/>2 souboru"]:::c62
    n_gui_c_tests["<b>gui_c-tests</b><br/>2 souboru"]:::c63
    n_hooks["<b>hooks</b><br/>6 souboru"]:::c64
    n_hooks_tests["<b>hooks-tests</b><br/>4 souboru"]:::c65
    n_hud3d_holo_chat["<b>hud3d/holo-chat</b><br/>1 souboru"]:::c66
    n_hud3d_holo_primitives["<b>hud3d/holo-primitives</b><br/>1 souboru"]:::c67
    n_hud3d_sbs_stereo_stage["<b>hud3d/sbs-stereo-stage</b><br/>1 souboru"]:::c68
    n_io["<b>io</b><br/>28 souboru"]:::c69
    n_io_tests["<b>io-tests</b><br/>16 souboru"]:::c70
    n_log["<b>log</b><br/>8 souboru"]:::c71
    n_log_tests["<b>log-tests</b><br/>12 souboru"]:::c72
    n_midi["<b>midi</b><br/>5 souboru"]:::c73
    n_midi_tests["<b>midi-tests</b><br/>3 souboru"]:::c74
    n_midi_port["<b>midi_port</b><br/>6 souboru"]:::c75
    n_midi_port_tests["<b>midi_port-tests</b><br/>3 souboru"]:::c76
    n_net["<b>net</b><br/>8 souboru"]:::c77
    n_net_tests["<b>net-tests</b><br/>6 souboru"]:::c78
    n_orchestrator["<b>orchestrator</b><br/>37 souboru"]:::c79
    n_orchestrator_gui["<b>orchestrator/gui</b><br/>2 souboru"]:::c80
    n_orchestrator_gui3d["<b>orchestrator/gui3d</b><br/>1 souboru"]:::c81
    n_orchestrator_tests["<b>orchestrator/tests</b><br/>13 souboru"]:::c82
    n_process["<b>process</b><br/>16 souboru"]:::c83
    n_process_tests["<b>process-tests</b><br/>10 souboru"]:::c84
    n_python_core["<b>python-core</b><br/>2 souboru"]:::c85
    n_python_core_tests["<b>python-core-tests</b><br/>1 souboru"]:::c86
    n_render["<b>render</b><br/>7 souboru"]:::c87
    n_render_tests["<b>render-tests</b><br/>2 souboru"]:::c88
    n_render_api["<b>render_api</b><br/>2 souboru"]:::c89
    n_tasks["<b>tasks</b><br/>8 souboru"]:::c90
    n_tasks_tests["<b>tasks-tests</b><br/>5 souboru"]:::c91
    n_testkit["<b>testkit</b><br/>8 souboru"]:::c92
    n_testkit_tests["<b>testkit-tests</b><br/>5 souboru"]:::c93
    n_third_party_tests["<b>third_party-tests</b><br/>8 souboru"]:::c94
    n_tools["<b>tools</b><br/>12 souboru"]:::c95
    n_tools_tests["<b>tools/tests</b><br/>3 souboru"]:::c96
    n_util["<b>util</b><br/>31 souboru"]:::c97
    n_util_tests["<b>util-tests</b><br/>15 souboru"]:::c98
    n_view["<b>view</b><br/>15 souboru"]:::c99
    n_view_tests["<b>view-tests</b><br/>12 souboru"]:::c100
    n_view3d["<b>view3d</b><br/>2 souboru"]:::c101
    n_view3d_tests["<b>view3d-tests</b><br/>3 souboru"]:::c102
    n_view3d_core["<b>view3d_core</b><br/>5 souboru"]:::c103
    n_view3d_core_tests["<b>view3d_core-tests</b><br/>5 souboru"]:::c104
    n_workflow["<b>workflow</b><br/>10 souboru"]:::c105
    n_workflow_tests["<b>workflow-tests</b><br/>8 souboru"]:::c106
    n_wrappers["<b>wrappers</b><br/>2 souboru"]:::c107
    n_ap_python -->|1| n_python_core
    n_ap_python_tests -->|32| n_ap_python
    n_ap_python_tests -->|2| n_ap_transport_tests
    n_ap_python_tests -->|1| n_crypto_python
    n_ap_python_tests -->|8| n_python_core
    n_ap_tests -->|1| n_ap_codec
    n_ap_tests -->|2| n_crypto
    n_ap_tests -->|2| n_io
    n_ap_tests -->|1| n_log
    n_ap_c -->|2| n_ap_codec
    n_ap_c -->|6| n_ap_connection
    n_ap_c -->|5| n_ap_control
    n_ap_c -->|3| n_ap_device
    n_ap_c -->|1| n_ap_events
    n_ap_c -->|2| n_ap_identity
    n_ap_c -->|6| n_ap_secure
    n_ap_c -->|1| n_ap_transport
    n_ap_c -->|6| n_core
    n_ap_c -->|13| n_crypto
    n_ap_c -->|3| n_crypto_platform
    n_ap_c -->|2| n_io
    n_ap_c -->|2| n_log
    n_ap_c -->|2| n_util
    n_ap_c_tests -->|4| n_ap_c
    n_ap_c_tests -->|3| n_core
    n_ap_c_tests -->|3| n_crypto
    n_ap_codec -->|2| n_core
    n_ap_codec -->|1| n_util
    n_ap_codec_tests -->|4| n_ap_codec
    n_ap_connection -->|1| n_ap_codec
    n_ap_connection -->|3| n_ap_control
    n_ap_connection -->|2| n_ap_events
    n_ap_connection -->|2| n_ap_secure
    n_ap_connection -->|18| n_ap_transport
    n_ap_connection -->|4| n_core
    n_ap_connection -->|4| n_crypto
    n_ap_connection_tests -->|1| n_ap_codec
    n_ap_connection_tests -->|9| n_ap_connection
    n_ap_connection_tests -->|3| n_ap_control
    n_ap_connection_tests -->|1| n_ap_secure
    n_ap_connection_tests -->|13| n_ap_transport
    n_ap_connection_tests -->|2| n_crypto
    n_ap_connection_tests -->|2| n_net
    n_ap_control -->|3| n_ap_codec
    n_ap_control -->|4| n_ap_events
    n_ap_control -->|4| n_ap_identity
    n_ap_control -->|21| n_ap_secure
    n_ap_control -->|4| n_core
    n_ap_control -->|7| n_crypto
    n_ap_control -->|3| n_log
    n_ap_control_tests -->|1| n_ap_codec
    n_ap_control_tests -->|10| n_ap_control
    n_ap_control_tests -->|3| n_ap_identity
    n_ap_control_tests -->|17| n_ap_secure
    n_ap_control_tests -->|4| n_crypto
    n_ap_device -->|4| n_ap_codec
    n_ap_device -->|6| n_ap_connection
    n_ap_device -->|2| n_ap_control
    n_ap_device -->|1| n_ap_identity
    n_ap_device -->|1| n_ap_profile
    n_ap_device -->|4| n_ap_secure
    n_ap_device -->|8| n_ap_transport
    n_ap_device -->|8| n_core
    n_ap_device -->|4| n_crypto
    n_ap_device -->|2| n_log
    n_ap_device -->|7| n_net
    n_ap_device_tests -->|1| n_ap_codec
    n_ap_device_tests -->|2| n_ap_connection_tests
    n_ap_device_tests -->|5| n_ap_device
    n_ap_device_tests -->|1| n_ap_identity
    n_ap_device_tests -->|1| n_ap_profile
    n_ap_device_tests -->|5| n_ap_secure
    n_ap_device_tests -->|1| n_ap_testkit
    n_ap_device_tests -->|2| n_crypto
    n_ap_device_tests -->|1| n_io
    n_ap_device_tests -->|1| n_util
    n_ap_events -->|1| n_ap_codec
    n_ap_events -->|1| n_core
    n_ap_events -->|1| n_log
    n_ap_events_tests -->|3| n_ap_events
    n_ap_events_tests -->|1| n_log
    n_ap_identity -->|2| n_ap_codec
    n_ap_identity -->|2| n_ap_events
    n_ap_identity -->|4| n_ap_secure
    n_ap_identity -->|2| n_core
    n_ap_identity -->|2| n_crypto
    n_ap_identity -->|2| n_log
    n_ap_identity_tests -->|1| n_ap_codec
    n_ap_identity_tests -->|4| n_ap_identity
    n_ap_identity_tests -->|5| n_ap_secure
    n_ap_identity_tests -->|3| n_crypto
    n_ap_local_ui_tests -->|2| n_ap_local_web
    n_ap_local_ui_tests -->|1| n_net
    n_ap_local_web -->|2| n_core
    n_ap_local_web -->|3| n_crypto
    n_ap_local_web -->|1| n_io
    n_ap_local_web -->|1| n_net
    n_ap_local_web -->|1| n_util
    n_ap_profile -->|1| n_ap_codec
    n_ap_profile -->|2| n_ap_control
    n_ap_profile -->|1| n_ap_identity
    n_ap_profile -->|2| n_ap_secure
    n_ap_profile -->|1| n_ap_transport
    n_ap_profile -->|2| n_core
    n_ap_profile -->|3| n_crypto
    n_ap_profile -->|4| n_io
    n_ap_profile -->|3| n_util
    n_ap_profile_tests -->|1| n_ap_identity
    n_ap_profile_tests -->|1| n_ap_profile
    n_ap_profile_tests -->|3| n_ap_secure
    n_ap_profile_tests -->|2| n_crypto
    n_ap_profile_tests -->|4| n_io
    n_ap_secure -->|3| n_ap_codec
    n_ap_secure -->|2| n_ap_events
    n_ap_secure -->|12| n_core
    n_ap_secure -->|32| n_crypto
    n_ap_secure -->|2| n_log
    n_ap_secure_tests -->|1| n_ap_codec
    n_ap_secure_tests -->|1| n_ap_identity
    n_ap_secure_tests -->|27| n_ap_secure
    n_ap_secure_tests -->|2| n_core
    n_ap_secure_tests -->|10| n_crypto
    n_ap_testkit -->|1| n_ap_connection
    n_ap_testkit -->|1| n_ap_control
    n_ap_testkit -->|1| n_ap_device
    n_ap_testkit -->|1| n_ap_identity
    n_ap_testkit -->|2| n_ap_secure
    n_ap_testkit -->|3| n_ap_transport
    n_ap_testkit -->|1| n_core
    n_ap_testkit -->|4| n_crypto
    n_ap_transport -->|13| n_core
    n_ap_transport -->|14| n_crypto
    n_ap_transport -->|12| n_net
    n_ap_transport_tests -->|9| n_ap_transport
    n_ap_transport_tests -->|4| n_core
    n_ap_transport_tests -->|1| n_crypto
    n_ap_transport_tests -->|5| n_net
    n_artifact -->|3| n_core
    n_artifact -->|7| n_io
    n_artifact -->|1| n_log
    n_artifact -->|2| n_util
    n_artifact_python_tests -->|12| n_artifact_python
    n_artifact_tests -->|18| n_artifact
    n_artifact_tests -->|2| n_core
    n_artifact_tests -->|27| n_io
    n_audio -->|4| n_audio_port
    n_audio_tests -->|5| n_audio
    n_audio_tests -->|3| n_audio_port
    n_audio_port_tests -->|3| n_audio_port
    n_cb11_blas -->|1| n_cb11_ports
    n_cb11_blas_tests -->|1| n_cb11_blas
    n_cb11_c -->|1| n_cb11_blas
    n_cb11_c -->|1| n_cb11_graph
    n_cb11_c -->|1| n_cb11_net_kg2
    n_cb11_c -->|1| n_cb11_net_sv
    n_cb11_c -->|1| n_cb11_runtime
    n_cb11_c -->|1| n_log
    n_cb11_c_tests -->|2| n_cb11_c
    n_cb11_c_tests -->|1| n_cb11_runtime
    n_cb11_conllu -->|1| n_core
    n_cb11_conllu_tests -->|1| n_cb11_conllu
    n_cb11_graph -->|1| n_core
    n_cb11_graph_tests -->|1| n_cb11_graph
    n_cb11_net_kg2 -->|1| n_cb11_blas
    n_cb11_net_kg2 -->|3| n_cb11_ports
    n_cb11_net_kg2 -->|1| n_core
    n_cb11_net_sv -->|1| n_cb11_blas
    n_cb11_net_sv -->|3| n_cb11_ports
    n_cb11_net_sv -->|1| n_core
    n_cb11_ports -->|2| n_core
    n_cb11_runtime -->|3| n_cb11_ports
    n_cb11_runtime -->|1| n_cb11_weights
    n_cb11_runtime -->|1| n_core
    n_cb11_weights -->|1| n_cb11_ports
    n_cb11_weights -->|1| n_core
    n_cb11_weights_tests -->|1| n_cb11_weights
    n_cmake_tests -->|3| n_core
    n_core_tests -->|14| n_core
    n_crypto -->|16| n_core
    n_crypto_python -->|2| n_ap_python
    n_crypto_tests -->|14| n_core
    n_crypto_tests -->|31| n_crypto
    n_crypto_platform -->|6| n_core
    n_crypto_platform -->|19| n_crypto
    n_crypto_platform -->|4| n_io
    n_crypto_platform -->|2| n_util
    n_crypto_platform_tests -->|1| n_crypto
    n_crypto_platform_tests -->|15| n_crypto_platform
    n_crypto_platform_tests -->|4| n_io
    n_examples -->|2| n_ap_connection
    n_examples -->|1| n_ap_secure
    n_examples -->|1| n_ap_transport
    n_examples -->|4| n_artifact
    n_examples -->|1| n_crypto
    n_examples -->|3| n_gui
    n_examples -->|4| n_hooks
    n_examples -->|4| n_io
    n_examples -->|1| n_log
    n_examples -->|3| n_tasks
    n_examples -->|6| n_view
    n_examples -->|1| n_view_tests
    n_examples -->|1| n_view3d
    n_examples -->|3| n_view3d_core
    n_examples -->|8| n_workflow
    n_gui -->|12| n_core
    n_gui -->|17| n_io
    n_gui -->|10| n_log
    n_gui -->|1| n_render
    n_gui -->|14| n_render_api
    n_gui -->|12| n_util
    n_gui -->|32| n_view
    n_gui_python -->|1| n_python_core
    n_gui_python_tests -->|2| n_gui_python
    n_gui_tests -->|1| n_core
    n_gui_tests -->|24| n_gui
    n_gui_tests -->|2| n_hooks
    n_gui_tests -->|5| n_io
    n_gui_tests -->|1| n_log
    n_gui_tests -->|1| n_render_api
    n_gui_tests -->|5| n_testkit
    n_gui_tests -->|2| n_util
    n_gui_tests -->|24| n_view
    n_gui_tests -->|1| n_view_tests
    n_gui_c -->|1| n_core
    n_gui_c -->|2| n_gui
    n_gui_c -->|2| n_io
    n_gui_c -->|1| n_log
    n_gui_c -->|3| n_view
    n_gui_c_tests -->|2| n_gui_c
    n_hooks -->|1| n_core
    n_hooks_tests -->|1| n_core
    n_hooks_tests -->|9| n_hooks
    n_hooks_tests -->|4| n_testkit
    n_io -->|10| n_core
    n_io -->|1| n_log
    n_io -->|6| n_util
    n_io_tests -->|2| n_core
    n_io_tests -->|43| n_io
    n_io_tests -->|2| n_util
    n_log -->|2| n_core
    n_log -->|6| n_util
    n_log_tests -->|2| n_core
    n_log_tests -->|15| n_log
    n_log_tests -->|3| n_util
    n_midi -->|3| n_midi_port
    n_midi_tests -->|4| n_midi
    n_midi_tests -->|6| n_midi_port
    n_midi_port_tests -->|10| n_midi_port
    n_net -->|7| n_core
    n_net_tests -->|3| n_core
    n_net_tests -->|6| n_net
    n_orchestrator_tests -->|36| n_orchestrator
    n_process -->|5| n_core
    n_process -->|4| n_log
    n_process -->|2| n_tasks
    n_process -->|2| n_util
    n_process_tests -->|5| n_core
    n_process_tests -->|2| n_hooks
    n_process_tests -->|15| n_process
    n_process_tests -->|3| n_tasks
    n_python_core_tests -->|1| n_python_core
    n_render -->|2| n_core
    n_render -->|2| n_log
    n_render -->|3| n_render_api
    n_render_tests -->|2| n_io
    n_render_tests -->|1| n_render
    n_render_tests -->|3| n_render_api
    n_render_api -->|1| n_core
    n_render_api -->|1| n_io
    n_tasks -->|2| n_core
    n_tasks -->|6| n_hooks
    n_tasks -->|1| n_log
    n_tasks -->|1| n_util
    n_tasks_tests -->|3| n_core
    n_tasks_tests -->|4| n_hooks
    n_tasks_tests -->|10| n_tasks
    n_testkit -->|2| n_artifact
    n_testkit -->|2| n_core
    n_testkit -->|6| n_hooks
    n_testkit -->|1| n_io
    n_testkit -->|1| n_render_api
    n_testkit -->|1| n_tasks
    n_testkit -->|1| n_util
    n_testkit -->|5| n_view
    n_testkit -->|3| n_workflow
    n_testkit_tests -->|2| n_hooks
    n_testkit_tests -->|1| n_io
    n_testkit_tests -->|1| n_render_api
    n_testkit_tests -->|7| n_testkit
    n_testkit_tests -->|3| n_view
    n_tools_tests -->|2| n_tools
    n_util -->|3| n_core
    n_util_tests -->|1| n_core
    n_util_tests -->|23| n_util
    n_view -->|2| n_core
    n_view -->|3| n_hooks
    n_view_tests -->|1| n_core
    n_view_tests -->|6| n_hooks
    n_view_tests -->|10| n_testkit
    n_view_tests -->|24| n_view
    n_view3d -->|1| n_core
    n_view3d -->|2| n_gui
    n_view3d -->|1| n_io
    n_view3d -->|1| n_log
    n_view3d -->|2| n_render_api
    n_view3d -->|4| n_view
    n_view3d -->|5| n_view3d_core
    n_view3d_tests -->|3| n_gui
    n_view3d_tests -->|1| n_io
    n_view3d_tests -->|2| n_view
    n_view3d_tests -->|1| n_view3d
    n_view3d_tests -->|4| n_view3d_core
    n_view3d_core -->|2| n_view
    n_view3d_core_tests -->|10| n_view3d_core
    n_workflow -->|7| n_artifact
    n_workflow -->|5| n_core
    n_workflow -->|6| n_io
    n_workflow -->|5| n_tasks
    n_workflow -->|2| n_view
    n_workflow_tests -->|8| n_artifact
    n_workflow_tests -->|2| n_core
    n_workflow_tests -->|9| n_io
    n_workflow_tests -->|5| n_tasks
    n_workflow_tests -->|1| n_testkit
    n_workflow_tests -->|16| n_workflow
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

| Komponenta | Souborů | Mapa |
|---|---|---|
| `ap-python` | 8 | [ap-python.md](ap-python.md) |
| `ap-python-tests` | 12 | [ap-python-tests.md](ap-python-tests.md) |
| `ap-tests` | 2 | [ap-tests.md](ap-tests.md) |
| `ap_c` | 11 | [ap_c.md](ap_c.md) |
| `ap_c-tests` | 5 | [ap_c-tests.md](ap_c-tests.md) |
| `ap_codec` | 4 | [ap_codec.md](ap_codec.md) |
| `ap_codec-tests` | 3 | [ap_codec-tests.md](ap_codec-tests.md) |
| `ap_connection` | 10 | [ap_connection.md](ap_connection.md) |
| `ap_connection-tests` | 7 | [ap_connection-tests.md](ap_connection-tests.md) |
| `ap_control` | 11 | [ap_control.md](ap_control.md) |
| `ap_control-tests` | 14 | [ap_control-tests.md](ap_control-tests.md) |
| `ap_device` | 12 | [ap_device.md](ap_device.md) |
| `ap_device-tests` | 6 | [ap_device-tests.md](ap_device-tests.md) |
| `ap_events` | 3 | [ap_events.md](ap_events.md) |
| `ap_events-tests` | 3 | [ap_events-tests.md](ap_events-tests.md) |
| `ap_identity` | 4 | [ap_identity.md](ap_identity.md) |
| `ap_identity-tests` | 3 | [ap_identity-tests.md](ap_identity-tests.md) |
| `ap_local_ui-tests` | 2 | [ap_local_ui-tests.md](ap_local_ui-tests.md) |
| `ap_local_web` | 5 | [ap_local_web.md](ap_local_web.md) |
| `ap_profile` | 3 | [ap_profile.md](ap_profile.md) |
| `ap_profile-tests` | 1 | [ap_profile-tests.md](ap_profile-tests.md) |
| `ap_secure` | 26 | [ap_secure.md](ap_secure.md) |
| `ap_secure-tests` | 12 | [ap_secure-tests.md](ap_secure-tests.md) |
| `ap_testkit` | 2 | [ap_testkit.md](ap_testkit.md) |
| `ap_transport` | 24 | [ap_transport.md](ap_transport.md) |
| `ap_transport-tests` | 10 | [ap_transport-tests.md](ap_transport-tests.md) |
| `artifact` | 8 | [artifact.md](artifact.md) |
| `artifact-python` | 11 | [artifact-python.md](artifact-python.md) |
| `artifact-python-tests` | 12 | [artifact-python-tests.md](artifact-python-tests.md) |
| `artifact-tests` | 14 | [artifact-tests.md](artifact-tests.md) |
| `audio` | 6 | [audio.md](audio.md) |
| `audio-tests` | 3 | [audio-tests.md](audio-tests.md) |
| `audio_port` | 3 | [audio_port.md](audio_port.md) |
| `audio_port-tests` | 1 | [audio_port-tests.md](audio_port-tests.md) |
| `cb11-python` | 2 | [cb11-python.md](cb11-python.md) |
| `cb11_blas` | 2 | [cb11_blas.md](cb11_blas.md) |
| `cb11_blas-tests` | 1 | [cb11_blas-tests.md](cb11_blas-tests.md) |
| `cb11_c` | 2 | [cb11_c.md](cb11_c.md) |
| `cb11_c-tests` | 2 | [cb11_c-tests.md](cb11_c-tests.md) |
| `cb11_conllu` | 2 | [cb11_conllu.md](cb11_conllu.md) |
| `cb11_conllu-tests` | 1 | [cb11_conllu-tests.md](cb11_conllu-tests.md) |
| `cb11_graph` | 2 | [cb11_graph.md](cb11_graph.md) |
| `cb11_graph-tests` | 1 | [cb11_graph-tests.md](cb11_graph-tests.md) |
| `cb11_net_kg2` | 2 | [cb11_net_kg2.md](cb11_net_kg2.md) |
| `cb11_net_sv` | 2 | [cb11_net_sv.md](cb11_net_sv.md) |
| `cb11_ports` | 4 | [cb11_ports.md](cb11_ports.md) |
| `cb11_runtime` | 2 | [cb11_runtime.md](cb11_runtime.md) |
| `cb11_weights` | 2 | [cb11_weights.md](cb11_weights.md) |
| `cb11_weights-tests` | 1 | [cb11_weights-tests.md](cb11_weights-tests.md) |
| `cmake-tests` | 11 | [cmake-tests.md](cmake-tests.md) |
| `core` | 10 | [core.md](core.md) |
| `core-tests` | 9 | [core-tests.md](core-tests.md) |
| `crypto` | 38 | [crypto.md](crypto.md) |
| `crypto-python` | 1 | [crypto-python.md](crypto-python.md) |
| `crypto-tests` | 17 | [crypto-tests.md](crypto-tests.md) |
| `crypto_platform` | 18 | [crypto_platform.md](crypto_platform.md) |
| `crypto_platform-tests` | 11 | [crypto_platform-tests.md](crypto_platform-tests.md) |
| `examples` | 8 | [examples.md](examples.md) |
| `gui` | 35 | [gui.md](gui.md) |
| `gui-python` | 2 | [gui-python.md](gui-python.md) |
| `gui-python-tests` | 1 | [gui-python-tests.md](gui-python-tests.md) |
| `gui-tests` | 13 | [gui-tests.md](gui-tests.md) |
| `gui_c` | 2 | [gui_c.md](gui_c.md) |
| `gui_c-tests` | 2 | [gui_c-tests.md](gui_c-tests.md) |
| `hooks` | 6 | [hooks.md](hooks.md) |
| `hooks-tests` | 4 | [hooks-tests.md](hooks-tests.md) |
| `hud3d/holo-chat` | 1 | [hud3d-holo-chat.md](hud3d-holo-chat.md) |
| `hud3d/holo-primitives` | 1 | [hud3d-holo-primitives.md](hud3d-holo-primitives.md) |
| `hud3d/sbs-stereo-stage` | 1 | [hud3d-sbs-stereo-stage.md](hud3d-sbs-stereo-stage.md) |
| `io` | 28 | [io.md](io.md) |
| `io-tests` | 16 | [io-tests.md](io-tests.md) |
| `log` | 8 | [log.md](log.md) |
| `log-tests` | 12 | [log-tests.md](log-tests.md) |
| `midi` | 5 | [midi.md](midi.md) |
| `midi-tests` | 3 | [midi-tests.md](midi-tests.md) |
| `midi_port` | 6 | [midi_port.md](midi_port.md) |
| `midi_port-tests` | 3 | [midi_port-tests.md](midi_port-tests.md) |
| `net` | 8 | [net.md](net.md) |
| `net-tests` | 6 | [net-tests.md](net-tests.md) |
| `orchestrator` | 37 | [orchestrator.md](orchestrator.md) |
| `orchestrator/gui` | 2 | [orchestrator-gui.md](orchestrator-gui.md) |
| `orchestrator/gui3d` | 1 | [orchestrator-gui3d.md](orchestrator-gui3d.md) |
| `orchestrator/tests` | 13 | [orchestrator-tests.md](orchestrator-tests.md) |
| `process` | 16 | [process.md](process.md) |
| `process-tests` | 10 | [process-tests.md](process-tests.md) |
| `python-core` | 2 | [python-core.md](python-core.md) |
| `python-core-tests` | 1 | [python-core-tests.md](python-core-tests.md) |
| `render` | 7 | [render.md](render.md) |
| `render-tests` | 2 | [render-tests.md](render-tests.md) |
| `render_api` | 2 | [render_api.md](render_api.md) |
| `tasks` | 8 | [tasks.md](tasks.md) |
| `tasks-tests` | 5 | [tasks-tests.md](tasks-tests.md) |
| `testkit` | 8 | [testkit.md](testkit.md) |
| `testkit-tests` | 5 | [testkit-tests.md](testkit-tests.md) |
| `third_party-tests` | 8 | [third_party-tests.md](third_party-tests.md) |
| `tools` | 12 | [tools.md](tools.md) |
| `tools/tests` | 3 | [tools-tests.md](tools-tests.md) |
| `util` | 31 | [util.md](util.md) |
| `util-tests` | 15 | [util-tests.md](util-tests.md) |
| `view` | 15 | [view.md](view.md) |
| `view-tests` | 12 | [view-tests.md](view-tests.md) |
| `view3d` | 2 | [view3d.md](view3d.md) |
| `view3d-tests` | 3 | [view3d-tests.md](view3d-tests.md) |
| `view3d_core` | 5 | [view3d_core.md](view3d_core.md) |
| `view3d_core-tests` | 5 | [view3d_core-tests.md](view3d_core-tests.md) |
| `workflow` | 10 | [workflow.md](workflow.md) |
| `workflow-tests` | 8 | [workflow-tests.md](workflow-tests.md) |
| `wrappers` | 2 | [wrappers.md](wrappers.md) |
