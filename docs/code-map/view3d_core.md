# Mapa kódu – ithaca-lib: `view3d_core`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_view3d_core["view3d_core"]
        n_include_ithaca_view3d_camera_h["<b>camera.h</b><br/>OrbitCamera<br/>eye()<br/>orbit()<br/>pan()<br/>zoom()<br/>fitBox()<br/>fit()<br/>CameraMatrices<br/>… +4"]:::c103
        n_include_ithaca_view3d_labels_h["<b>labels.h</b><br/>LabelRequest<br/>LabelPlacement<br/>LabelLayoutOptions<br/>overlaps()<br/>inside()<br/>coversDisc()<br/>order()"]:::c103
        n_include_ithaca_view3d_math_h["<b>math.h</b><br/>Vec3<br/>normalize()<br/>Ray<br/>Mat4<br/>Vec4<br/>transform()<br/>transformPoint()<br/>transformDirection()<br/>… +7"]:::c103
        n_include_ithaca_view3d_picking_h["<b>picking.h</b><br/>PointPick<br/>rayTriangle()<br/>MeshRef<br/>MeshHit<br/>raycastMesh()<br/>DragKind<br/>DragQuery<br/>DragRule<br/>… +4"]:::c103
        n_include_ithaca_view3d_stereo_h["<b>stereo.h</b><br/>HalfAspect<br/>StereoParams<br/>EyeView<br/>eyeAspect()<br/>eyeCamera()<br/>stereoEyes()"]:::c103
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_3d_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_geometry_h["geometry.h"]:::c99
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c101
    end
    subgraph n_sg_view3d_tests["view3d-tests"]
        n_tests_view3d_test_input_cpp["test_input.cpp"]:::c102
        n_tests_view3d_test_render_cpp["test_render.cpp"]:::c102
        n_tests_view3d_view3d_test_app_h["view3d_test_app.h"]:::c102
    end
    subgraph n_sg_view3d_core_tests["view3d_core-tests"]
        n_tests_view3d_core_example_view3d_cpp["example_view3d.cpp"]:::c104
        n_tests_view3d_core_test_camera_cpp["test_camera.cpp"]:::c104
        n_tests_view3d_core_test_labels_cpp["test_labels.cpp"]:::c104
        n_tests_view3d_core_test_picking_cpp["test_picking.cpp"]:::c104
        n_tests_view3d_core_test_stereo_cpp["test_stereo.cpp"]:::c104
    end
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_camera_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_picking_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_stereo_h
    n_include_ithaca_view3d_camera_h --> n_include_ithaca_view3d_math_h
    n_include_ithaca_view3d_labels_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view3d_picking_h --> n_include_ithaca_view3d_camera_h
    n_include_ithaca_view3d_picking_h --> n_include_ithaca_view3d_math_h
    n_include_ithaca_view3d_stereo_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_view3d_stereo_h --> n_include_ithaca_view3d_camera_h
    n_include_ithaca_view3d_stereo_h --> n_include_ithaca_view3d_math_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_camera_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_labels_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_math_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_picking_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_view3d_stereo_h
    n_tests_view3d_test_input_cpp --> n_include_ithaca_view3d_picking_h
    n_tests_view3d_test_input_cpp --> n_include_ithaca_view3d_stereo_h
    n_tests_view3d_test_render_cpp --> n_include_ithaca_view3d_stereo_h
    n_tests_view3d_view3d_test_app_h --> n_include_ithaca_view3d_camera_h
    n_tests_view3d_core_example_view3d_cpp --> n_include_ithaca_view3d_camera_h
    n_tests_view3d_core_example_view3d_cpp --> n_include_ithaca_view3d_picking_h
    n_tests_view3d_core_example_view3d_cpp --> n_include_ithaca_view3d_stereo_h
    n_tests_view3d_core_test_camera_cpp --> n_include_ithaca_view3d_camera_h
    n_tests_view3d_core_test_camera_cpp --> n_include_ithaca_view3d_math_h
    n_tests_view3d_core_test_labels_cpp --> n_include_ithaca_view3d_labels_h
    n_tests_view3d_core_test_picking_cpp --> n_include_ithaca_view3d_camera_h
    n_tests_view3d_core_test_picking_cpp --> n_include_ithaca_view3d_picking_h
    n_tests_view3d_core_test_stereo_cpp --> n_include_ithaca_view3d_camera_h
    n_tests_view3d_core_test_stereo_cpp --> n_include_ithaca_view3d_stereo_h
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
| `include/ithaca/view3d/camera.h` | Kamera obihajici kolem cile (orbit, posun, zoom, perspektiva i ortografie), jeji matice, promitnuti bodu a paprsek z pixelu. | – | any | `OrbitCamera`, `eye()`, `orbit()`, `pan()`, `zoom()`, `fitBox()`, `fit()`, `CameraMatrices`, `matrices()`, `project()`, `rayAt()`, `viewDirection()` |
| `include/ithaca/view3d/labels.h` | Rozmisteni popisku bodu v obraze: odsunuti od bodu tak, aby se popisky neprekryvaly a nezakryvaly body; co se nevejde, zustane skryte (ukaze se pri najeti). | view | any | `LabelRequest`, `LabelPlacement`, `LabelLayoutOptions`, `overlaps()`, `inside()`, `coversDisc()`, `order()` |
| `include/ithaca/view3d/math.h` | Zakladni 3D matematika bez grafiky: vektor Vec3, matice Mat4 (sloupcove), paprsek Ray, pohledova a projekcni matice. | – | any | `Vec3`, `normalize()`, `Ray`, `Mat4`, `Vec4`, `transform()`, `transformPoint()`, `transformDirection()`, `translation()`, `rotationY()`, `invert()`, `lookAt()`, `frustum()`, `perspective()`, `orthographic()` |
| `include/ithaca/view3d/picking.h` | Vyber ve 3D bez grafiky: nejblizsi bod nebo vrchol k mysi, paprsek proti trojuhelniku a siti, omezeni tahu bodu (rovina obrazu, osa, rovina, vlastni krivka nebo plocha). | – | any | `PointPick`, `rayTriangle()`, `MeshRef`, `MeshHit`, `raycastMesh()`, `DragKind`, `DragQuery`, `DragRule`, `rayPlane()`, `closestOnLine()`, `solveDrag()`, `slideOnMesh()` |
| `include/ithaca/view3d/stereo.h` | Stereoskopicky mockup: z jedne kamery dvojice kamer pro leve a prave oko (roztec oci, konvergence rovnobezna s posunem obrazu nebo sbihava) a jejich polohy ve split-screen obrazu. | view | any | `HalfAspect`, `StereoParams`, `EyeView`, `eyeAspect()`, `eyeCamera()`, `stereoEyes()` |
