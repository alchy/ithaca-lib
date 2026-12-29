# Mapa kódu – ithaca-lib: `audio`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_audio["audio"]
        n_include_ithaca_audio_audio_factory_h["<b>audio_factory.h</b><br/>makeOutput()<br/>makeCapture()"]:::c30
        n_include_ithaca_audio_hw_audio_h["<b>hw_audio.h</b><br/>void()<br/>ithaca_audio_set_log_hook()<br/>ithaca_audio_list_outputs()<br/>ithaca_audio_list_inputs()<br/>ithaca_audio_start()<br/>ithaca_audio_stop()<br/>ithaca_audio_close()<br/>ithaca_audio_info()<br/>… +1"]:::c30
        n_src_audio_hw_audio_capture_cpp["<b>hw_audio_capture.cpp</b><br/>HwAudioCapture<br/>listDevices()<br/>start()<br/>stop()<br/>captureTrampoline()<br/>makeCapture()"]:::c30
        n_src_audio_hw_audio_miniaudio_c["<b>hw_audio_miniaudio.c</b><br/>ithaca_audio_set_log_hook()<br/>ithaca_audio_report()<br/>ithaca_audio_stream<br/>on_output_data()<br/>on_input_data()<br/>copy_text()<br/>list_devices()<br/>ithaca_audio_list_outputs()<br/>… +7"]:::c30
        n_src_audio_hw_audio_output_cpp["<b>hw_audio_output.cpp</b><br/>toDeviceInfo()<br/>HwAudioOutput<br/>listDevices()<br/>start()<br/>stop()<br/>info()<br/>renderTrampoline()<br/>makeOutput()"]:::c30
        n_src_audio_hw_audio_report_h["<b>hw_audio_report.h</b><br/>ithaca_audio_report()"]:::c30
    end
    subgraph n_sg_audio_tests["audio-tests"]
        n_tests_audio_test_adapter_cpp["test_adapter.cpp"]:::c31
        n_tests_audio_test_device_cpp["test_device.cpp"]:::c31
        n_tests_audio_test_hw_audio_c_c["test_hw_audio_c.c"]:::c31
    end
    subgraph n_sg_audio_port["audio_port"]
        n_include_ithaca_audio_audio_backend_h["audio_backend.h"]:::c32
        n_include_ithaca_audio_audio_capture_h["audio_capture.h"]:::c32
    end
    n_include_ithaca_audio_audio_factory_h --> n_include_ithaca_audio_audio_backend_h
    n_include_ithaca_audio_audio_factory_h --> n_include_ithaca_audio_audio_capture_h
    n_src_audio_hw_audio_capture_cpp --> n_include_ithaca_audio_audio_capture_h
    n_src_audio_hw_audio_capture_cpp --> n_include_ithaca_audio_audio_factory_h
    n_src_audio_hw_audio_capture_cpp --> n_include_ithaca_audio_hw_audio_h
    n_src_audio_hw_audio_miniaudio_c --> n_include_ithaca_audio_hw_audio_h
    n_src_audio_hw_audio_miniaudio_c --> n_src_audio_hw_audio_report_h
    n_src_audio_hw_audio_output_cpp --> n_include_ithaca_audio_audio_backend_h
    n_src_audio_hw_audio_output_cpp --> n_include_ithaca_audio_audio_factory_h
    n_src_audio_hw_audio_output_cpp --> n_include_ithaca_audio_hw_audio_h
    n_src_audio_hw_audio_output_cpp --> n_src_audio_hw_audio_report_h
    n_tests_audio_test_adapter_cpp --> n_include_ithaca_audio_audio_factory_h
    n_tests_audio_test_adapter_cpp --> n_include_ithaca_audio_hw_audio_h
    n_tests_audio_test_device_cpp --> n_include_ithaca_audio_audio_factory_h
    n_tests_audio_test_device_cpp --> n_include_ithaca_audio_hw_audio_h
    n_tests_audio_test_hw_audio_c_c --> n_include_ithaca_audio_hw_audio_h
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
| `include/ithaca/audio/audio_factory.h` | Tovarny skutecnych zvukovych adapteru (miniaudio) za porty IAudioBackend a IAudioCapture. | audio_port | any | `makeOutput()`, `makeCapture()` |
| `include/ithaca/audio/hw_audio.h` | Ploche C rozhrani zvukoveho hardwaru (vystup, vstup, vycet zarizeni) nad miniaudio. | – | any | `void()`, `ithaca_audio_set_log_hook()`, `ithaca_audio_list_outputs()`, `ithaca_audio_list_inputs()`, `ithaca_audio_start()`, `ithaca_audio_stop()`, `ithaca_audio_close()`, `ithaca_audio_info()`, `ithaca_audio_error_text()` |
| `src/audio/hw_audio_capture.cpp` | C++ obal zvukoveho vstupu: port IAudioCapture nad C vrstvou hw_audio.h, tovarna makeCapture(). | audio_port | any | `HwAudioCapture`, `listDevices()`, `start()`, `stop()`, `captureTrampoline()`, `makeCapture()` |
| `src/audio/hw_audio_miniaudio.c` | Implementace C rozhrani hw_audio.h nad miniaudio (jediny soubor, ktery miniaudio vklada). | – | any | `ithaca_audio_set_log_hook()`, `ithaca_audio_report()`, `ithaca_audio_stream`, `on_output_data()`, `on_input_data()`, `copy_text()`, `list_devices()`, `ithaca_audio_list_outputs()`, `ithaca_audio_list_inputs()`, `open_stream()`, `ithaca_audio_start()`, `ithaca_audio_stop()`, `ithaca_audio_close()`, `ithaca_audio_info()`, `ithaca_audio_error_text()` |
| `src/audio/hw_audio_output.cpp` | C++ obal zvukoveho vystupu: port IAudioBackend nad C vrstvou hw_audio.h, tovarna makeOutput(). | audio_port | any | `toDeviceInfo()`, `HwAudioOutput`, `listDevices()`, `start()`, `stop()`, `info()`, `renderTrampoline()`, `makeOutput()` |
| `src/audio/hw_audio_report.h` | Vnitrni hlaseni zvukoveho adapteru: jedine misto, kudy jdou zpravy ven (budouci logger). | – | any | `ithaca_audio_report()` |
