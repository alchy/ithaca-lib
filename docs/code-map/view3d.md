# Mapa kódu – ithaca-lib: `view3d`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["<b>viewport.h</b><br/>MeshView<br/>Shading<br/>MeshStyle<br/>PointMarker<br/>Polyline3<br/>LabelMode<br/>ViewportEvents<br/>Viewport<br/>… +14"]:::c101
        n_src_view3d_viewport_cpp["<b>viewport.cpp</b><br/>Layer<br/>Line<br/>PixelRect<br/>copyColor()<br/>eyePixels()<br/>eyeBox()<br/>Viewport<br/>findLayer()<br/>… +17"]:::c101
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_3d_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c58
        n_include_ithaca_gui_images_h["images.h"]:::c58
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_image_h["image.h"]:::c69
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c89
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_canvas_h["canvas.h"]:::c99
        n_include_ithaca_view_geometry_h["geometry.h"]:::c99
        n_include_ithaca_view_style_h["style.h"]:::c99
        n_include_ithaca_view_ui_h["ui.h"]:::c99
    end
    subgraph n_sg_view3d_tests["view3d-tests"]
        n_tests_view3d_view3d_test_app_h["view3d_test_app.h"]:::c102
    end
    subgraph n_sg_view3d_core["view3d_core"]
        n_include_ithaca_view3d_camera_h["camera.h"]:::c103
        n_include_ithaca_view3d_labels_h["labels.h"]:::c103
        n_include_ithaca_view3d_math_h["math.h"]:::c103
        n_include_ithaca_view3d_picking_h["picking.h"]:::c103
        n_include_ithaca_view3d_stereo_h["stereo.h"]:::c103
    end
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_viewport_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_io_image_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_render_renderer_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_canvas_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_style_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view_ui_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_camera_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_labels_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_math_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_picking_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_stereo_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_gui_app_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_gui_images_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_log_log_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_render_renderer_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_view3d_viewport_h
    n_tests_view3d_view3d_test_app_h --> n_include_ithaca_view3d_viewport_h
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
| `include/ithaca/view3d/viewport.h` | 3D pohled pro stranky: vrstvy siti s materialy, body s omezenim tahu, krivky, orbit/posun/zoom mysi, jedno oko nebo split-screen stereo, render do obrazku bez okna. | core, io, view, render_api, view3d_core | gui | `MeshView`, `Shading`, `MeshStyle`, `PointMarker`, `Polyline3`, `LabelMode`, `ViewportEvents`, `Viewport`, `Viewport()`, `updatePositions()`, `setStyle()`, `setVisible()`, `removeMesh()`, `setPoints()`, `setLabelMode()`, `setPolylines()`, `setStereo()`, `stereo()`, `setBackground()`, `draw()`, `overlay()`, `renderToImage()` |
| `src/view3d/viewport.cpp` | Viewport: vrstvy siti nad rendererem, kresleni scene do cile mimo obrazovku po ocich, mys (vyber, tah bodu, orbit, posun, zoom), render do obrazku. | log, render_api, gui | gui | `Layer`, `Line`, `PixelRect`, `copyColor()`, `eyePixels()`, `eyeBox()`, `Viewport`, `findLayer()`, `findPoint()`, `eyes()`, `hiddenBehindMesh()`, `toMaterial()`, `renderScene()`, `drawLabels()`, `ensureTarget()`, `Viewport::addMesh()`, `Viewport::updatePositions()`, `okStatus()`, `Viewport::setStyle()`, `Viewport::setVisible()`, `Viewport::removeMesh()`, `Viewport::setPoints()`, `Viewport::setPolylines()`, `Viewport::draw()`, `Viewport::renderToImage()` |
