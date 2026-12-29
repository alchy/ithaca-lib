# Mapa kódu – ithaca-lib: `render_api`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_memory_renderer_h["<b>memory_renderer.h</b><br/>MemoryRenderer<br/>updateTexture()<br/>updateTextureRegion()<br/>destroyTexture()<br/>textureSize()<br/>createMesh()<br/>updateMeshPositions()<br/>drawMesh()<br/>… +17"]:::c89
        n_include_ithaca_render_renderer_h["<b>renderer.h</b><br/>TextureId<br/>TargetId<br/>MeshId<br/>UvOrigin<br/>MeshDesc<br/>Material<br/>DrawMesh<br/>DrawPoints<br/>… +28"]:::c89
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c58
        n_include_ithaca_gui_embedded_view_h["embedded_view.h"]:::c58
        n_include_ithaca_gui_images_h["images.h"]:::c58
        n_src_gui_app_host_cpp["app_host.cpp"]:::c58
        n_src_gui_d3d11_renderer_cpp["d3d11_renderer.cpp"]:::c58
        n_src_gui_d3d11_renderer_h["d3d11_renderer.h"]:::c58
        n_src_gui_embedded_view_macos_mm["embedded_view_macos.mm"]:::c58
        n_src_gui_embedded_view_stub_cpp["embedded_view_stub.cpp"]:::c58
        n_src_gui_embedded_view_windows_cpp["embedded_view_windows.cpp"]:::c58
        n_src_gui_imgui_canvas_cpp["imgui_canvas.cpp"]:::c58
        n_src_gui_imgui_canvas_h["imgui_canvas.h"]:::c58
        n_src_gui_metal_renderer_h["metal_renderer.h"]:::c58
        n_src_gui_metal_renderer_mm["metal_renderer.mm"]:::c58
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_test_embedded_view_cpp["test_embedded_view.cpp"]:::c61
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_image_h["image.h"]:::c69
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c87
        n_src_render_gl_scene_h["gl_scene.h"]:::c87
        n_src_render_mesh_expand_h["mesh_expand.h"]:::c87
    end
    subgraph n_sg_render_tests["render-tests"]
        n_tests_render_example_render_cpp["example_render.cpp"]:::c88
        n_tests_render_test_gl_renderer_cpp["test_gl_renderer.cpp"]:::c88
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_renderer_h["fake_renderer.h"]:::c92
    end
    subgraph n_sg_testkit_tests["testkit-tests"]
        n_tests_testkit_test_fake_renderer_cpp["test_fake_renderer.cpp"]:::c93
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c101
        n_src_view3d_viewport_cpp["viewport.cpp"]:::c101
    end
    n_include_ithaca_gui_app_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_render_memory_renderer_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_render_opengl_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_render_renderer_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_renderer_h --> n_include_ithaca_io_image_h
    n_include_ithaca_testkit_fake_renderer_h --> n_include_ithaca_render_memory_renderer_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_render_renderer_h
    n_src_gui_app_host_cpp --> n_include_ithaca_render_memory_renderer_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_d3d11_renderer_h --> n_include_ithaca_render_renderer_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_render_renderer_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_render_memory_renderer_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_render_renderer_h
    n_src_gui_imgui_canvas_h --> n_include_ithaca_render_renderer_h
    n_src_gui_metal_renderer_h --> n_include_ithaca_render_renderer_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_render_renderer_h
    n_src_render_gl_scene_h --> n_include_ithaca_render_renderer_h
    n_src_render_mesh_expand_h --> n_include_ithaca_render_renderer_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_render_renderer_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_render_renderer_h
    n_tests_render_example_render_cpp --> n_include_ithaca_render_memory_renderer_h
    n_tests_render_example_render_cpp --> n_include_ithaca_render_renderer_h
    n_tests_render_test_gl_renderer_cpp --> n_include_ithaca_render_renderer_h
    n_tests_testkit_test_fake_renderer_cpp --> n_include_ithaca_render_renderer_h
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
| `include/ithaca/render/memory_renderer.h` | Renderer bez grafiky (MemoryRenderer): textury, site a cile drzi v pameti, hlida argumenty a pocita zdroje. | – | gui | `MemoryRenderer`, `updateTexture()`, `updateTextureRegion()`, `destroyTexture()`, `textureSize()`, `createMesh()`, `updateMeshPositions()`, `drawMesh()`, `drawPoints()`, `drawLines()`, `createTarget()`, `resizeTarget()`, `destroyTarget()`, `beginTarget()`, `targetTexture()`, `readTarget()`, `beginFrame()`, `setViewport()`, `stats()`, `pixelsOf()`, `meshPositions()`, `tight()`, `isTargetTexture()`, `countUpload()`, `StoredMesh` |
| `include/ithaca/render/renderer.h` | Rozhrani rendereru (IRenderer) bez typu grafickeho API: textury, site, body a usecky ve 3D, cile kresleni mimo obrazovku, zakladni stavy. | core, io | gui | `TextureId`, `TargetId`, `MeshId`, `UvOrigin`, `MeshDesc`, `Material`, `DrawMesh`, `DrawPoints`, `DrawLines`, `TextureOptions`, `PixelSize`, `RendererStats`, `IRenderer`, `updateTexture()`, `updateTextureRegion()`, `destroyTexture()`, `textureSize()`, `createMesh()`, `updateMeshPositions()`, `destroyMesh()`, `drawMesh()`, `drawPoints()`, `drawLines()`, `createTarget()`, `resizeTarget()`, `destroyTarget()`, `beginTarget()`, `endTarget()`, `targetTexture()`, `readTarget()`, `beginFrame()`, `setViewport()`, `setBlend()`, `setDepthTest()`, `stats()`, `nativeTextureHandle()` |
