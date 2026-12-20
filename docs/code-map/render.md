# Mapa kódu – ithaca-lib: `render`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["<b>opengl.h</b><br/>createOpenGlRenderer()<br/>nativeTextureHandle()"]:::c84
        n_src_render_gl_headers_h["<b>gl_headers.h</b>"]:::c84
        n_src_render_gl_renderer_cpp["<b>gl_renderer.cpp</b><br/>GlFormat<br/>glFormatOf()<br/>Texture<br/>Target<br/>imageBytes()<br/>GlRenderer<br/>createTexture()<br/>updateTexture()<br/>… +29"]:::c84
        n_src_render_gl_scene_cpp["<b>gl_scene.cpp</b><br/>main()<br/>compileShader()<br/>linkProgram()<br/>uploadMatrices()<br/>GlScene::release()<br/>GlScene::createMesh()<br/>okStatus()<br/>GlScene::updatePositions()<br/>… +6"]:::c84
        n_src_render_gl_scene_h["<b>gl_scene.h</b><br/>GlScene<br/>createMesh()<br/>updatePositions()<br/>destroyMesh()<br/>drawMesh()<br/>drawPoints()<br/>drawLines()<br/>release()<br/>… +4"]:::c84
        n_src_render_mesh_expand_cpp["<b>mesh_expand.cpp</b><br/>buildCorners()"]:::c84
        n_src_render_mesh_expand_h["<b>mesh_expand.h</b><br/>buildCorners()"]:::c84
        n_src_render_native_handle_h["<b>native_handle.h</b><br/>INativeTextures<br/>nativeHandle()"]:::c84
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_gui["gui"]
        n_src_gui_app_host_cpp["app_host.cpp"]:::c57
        n_src_gui_imgui_canvas_cpp["imgui_canvas.cpp"]:::c57
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c70
    end
    subgraph n_sg_render_tests["render-tests"]
        n_tests_render_test_gl_renderer_cpp["test_gl_renderer.cpp"]:::c85
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c86
    end
    n_include_ithaca_render_opengl_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_opengl_h --> n_include_ithaca_render_renderer_h
    n_src_gui_app_host_cpp --> n_include_ithaca_render_opengl_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_render_opengl_h
    n_src_render_gl_renderer_cpp --> n_include_ithaca_log_log_h
    n_src_render_gl_renderer_cpp --> n_include_ithaca_render_opengl_h
    n_src_render_gl_renderer_cpp --> n_src_render_gl_headers_h
    n_src_render_gl_renderer_cpp --> n_src_render_gl_scene_h
    n_src_render_gl_renderer_cpp --> n_src_render_native_handle_h
    n_src_render_gl_scene_cpp --> n_include_ithaca_log_log_h
    n_src_render_gl_scene_cpp --> n_src_render_gl_scene_h
    n_src_render_gl_scene_cpp --> n_src_render_mesh_expand_h
    n_src_render_gl_scene_h --> n_include_ithaca_core_result_h
    n_src_render_gl_scene_h --> n_include_ithaca_render_renderer_h
    n_src_render_gl_scene_h --> n_src_render_gl_headers_h
    n_src_render_mesh_expand_cpp --> n_src_render_mesh_expand_h
    n_src_render_mesh_expand_h --> n_include_ithaca_render_renderer_h
    n_src_render_native_handle_h --> n_include_ithaca_render_renderer_h
    n_tests_render_test_gl_renderer_cpp --> n_include_ithaca_render_opengl_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/render/opengl.h` | Tovarna rendereru nad OpenGL 3.3 core a cislo textury pro kreslici backend rozhrani. | core, render_api | gui | `createOpenGlRenderer()`, `nativeTextureHandle()` |
| `src/render/gl_headers.h` | Jedine misto, kde se vkladaji hlavicky OpenGL 3.3 core (macOS systemove, jinde glad). | – | gui | – |
| `src/render/gl_renderer.cpp` | Implementace IRenderer nad OpenGL 3.3 core: textury, site a 3D kresleni (GlScene), cile mimo obrazovku, zakladni stavy. | log | gui | `GlFormat`, `glFormatOf()`, `Texture`, `Target`, `imageBytes()`, `GlRenderer`, `createTexture()`, `updateTexture()`, `updateTextureRegion()`, `destroyTexture()`, `textureSize()`, `createMesh()`, `updateMeshPositions()`, `drawMesh()`, `drawPoints()`, `drawLines()`, `createTarget()`, `resizeTarget()`, `destroyTarget()`, `beginTarget()`, `endTarget()`, `targetTexture()`, `readTarget()`, `beginFrame()`, `setViewport()`, `setBlend()`, `setDepthTest()`, `stats()`, `nativeHandle()`, `eraseTexture()`, `allocate()`, `upload()`, `setUnpack()`, `countUpload()`, `buildTarget()`, `createOpenGlRenderer()`, `nativeTextureHandle()` |
| `src/render/gl_scene.cpp` | Shadery a buffery 3D sceny nad OpenGL 3.3 core: site po rozich se stinovanim, texturou a dratovym prekryvem, body a usecky. | log | gui | `main()`, `compileShader()`, `linkProgram()`, `uploadMatrices()`, `GlScene::release()`, `GlScene::createMesh()`, `okStatus()`, `GlScene::updatePositions()`, `GlScene::destroyMesh()`, `GlScene::setupInstanced()`, `GlScene::ensurePrograms()`, `GlScene::drawMesh()`, `GlScene::drawPoints()`, `GlScene::drawLines()` |
| `src/render/gl_scene.h` | Kresleni 3D sceny nad OpenGL 3.3 core: site po rozich, dratovy prekryv, body a usecky jako ctverce s velikosti v pixelech. | core, render_api | gui | `GlScene`, `createMesh()`, `updatePositions()`, `destroyMesh()`, `drawMesh()`, `drawPoints()`, `drawLines()`, `release()`, `Mesh`, `Program`, `ensurePrograms()`, `setupInstanced()` |
| `src/render/mesh_expand.cpp` | Normaly z ploch a rozbaleni site na rohy trojuhelniku pro kresleni. | – | gui | `buildCorners()` |
| `src/render/mesh_expand.h` | Priprava site pro kresleni na CPU: normaly z ploch a rozbaleni na rohy trojuhelniku (UV po rozich, barycentricke souradnice pro dratovy prekryv). | render_api | gui | `buildCorners()` |
| `src/render/native_handle.h` | Vnitrni rozhrani rendereru, ktere umi vydat cislo textury v grafickem API. | render_api | gui | `INativeTextures`, `nativeHandle()` |
