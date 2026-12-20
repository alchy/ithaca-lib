# `ithaca::view3d_core` a `ithaca::view3d` – 3D pohled a stereoskopický mockup

Dva cíle CMake (stejně jako `render_api` / `render` sdílejí jednu stránku):

- **`ithaca::view3d_core`** (INTERFACE, jen hlavičky, staví se **vždy** – i s `ITHACA_LIB_WITH_GUI=OFF`) –
  čistá matematika bez grafiky: vektor a matice, kamera obíhající kolem cíle, paprsek z pixelu, výběr bodu
  a průsečík se sítí, omezení tahu bodu, dvojice kamer pro stereo.
- **`ithaca::view3d`** (STATIC, jen s `ITHACA_LIB_WITH_VIEW3D`, která vyžaduje GUI) – `Viewport`: prvek
  stránky, který kreslí scénu rendererem okna do cíle mimo obrazovku a ukazuje ji přes `view::Ui`.

Stav: **milník M8**. Návrh: [`architecture.md`](../architecture.md), kap. 6 (odchylky viz kap. 6.5).
Ukázka: `examples/hello-3d` (procedurální „hlava“ s UV šachovnicí, kotvy, split-screen).

## Účel

Editor avatara potřebuje 3D náhled sítě hlavy s kotvami, které jde táhnout myší, a stereoskopický
**mockup** podle zadání projektu (levé a pravé oko vedle sebe). Knihovna dává:

- **kameru** `OrbitCamera` (orbit kolem cíle, posun, zoom, perspektiva i ortografie) a její matice;
- **výběr** nejbližšího bodu k myši, průsečík paprsku se sítí (trojúhelník + barycentrické souřadnice);
- **omezení tahu** jako vlastnost bodu (`DragRule`): v rovině rovnoběžné s obrazem, po ose, v rovině
  zadané normálou, nebo po křivce či ploše aplikace přes zpětné volání (hotové `slideOnMesh` = po povrchu);
- **stereo**: z jedné kamery dvojice kamer (`StereoParams`: rozteč očí, vzdálenost konvergence,
  rovnoběžné osy s posunem obrazu nebo sbíhavé osy, prohození očí, poměr stran poloviny);
- **`Viewport`**: vrstvy sítí s materiálem (stínování, plná barva, textura podle UV po rozích, drátěný
  překryv), body s velikostí v pixelech, křivky, myš (výběr, tah, orbit, posun, zoom), jedno oko nebo
  split-screen, **render do obrázku bez okna** (náhledy, testy).

Konvence (platí pro editor i kotvy): **metry**; osy scény **+X vlevo z pohledu osoby** (při pohledu
na obličej zepředu vpravo v obraze), **+Y nahoru**, **+Z dopředu** (od osoby ke kameře) – pravotočivá
soustava jako v OpenGL. Matice `Mat4` jsou sloupcové (`m[sloupec * 4 + řádek]`) a předávají se do
`render::DrawMesh` beze změny. Souřadnice v obraze jsou 0..1 (`y` shora dolů).

**Viewport nemění data aplikace.** Tah vrátí novou polohu podle pravidla bodu; editor rozhodne (zámek,
poloměr vlivu, kontrola převrácených trojúhelníků). Deformace, spliny a `AnchorPoint` patří do editoru.

## Závislosti

- `view3d_core`: jen `view` (`view::Box` v `EyeView`). Žádná grafika, žádná alokace kromě
  `std::function` ve vlastním omezení tahu.
- `view3d`: `core`, `io` (`io::Image` z `renderToImage`), `view`, `render_api` (`IRenderer`), `gui`
  (`AppServices::renderer()`, `Images::wrapTexture` a `textureOf`), `view3d_core`, `log`. Žádné OpenGL,
  ImGui ani SDL – kreslí se výhradně přes `render::IRenderer`.
- Připojení: `target_link_libraries(app PRIVATE ithaca::view3d)` (přináší i `gui` a `view3d_core`);
  kód bez okna (testy matematiky, nástroje) linkuje jen `ithaca::view3d_core`.

## Vlákna a real-time

| Co | Vlákno |
|---|---|
| vše z `view3d_core` (`matrices`, `project`, `rayAt`, `pickNearestPoint`, `raycastMesh`, `solveDrag`, `stereoEyes`) | libovolné, bez zámků a alokací (`RT-SAFE`; vlastní `DragSolver` podle zpětného volání) |
| `Viewport` (všechny metody) | **GUI** – volá renderer okna |
| `Viewport::renderToImage` | GUI; blokuje do dokončení kreslení (náhled, test – ne každý snímek) |

`raycastMesh` prochází všechny trojúhelníky (síť hlavy 28 tisíc trojúhelníků ≈ desetiny ms) – BVH zatím
není potřeba. Deformace sítě každý snímek: `updatePositions` přepočítá normály a nahraje jen polohy.

## Hlavičky

| Hlavička | Komponenta | K čemu je |
|---|---|---|
| `ithaca/view3d/math.h` | `view3d_core` | `Vec3`, `Vec4`, `Mat4` (sloupcová), `Ray`, `invert`, `lookAt`, `frustum`, `perspective`, `orthographic`, `translation`, `rotationY` |
| `ithaca/view3d/camera.h` | `view3d_core` | `OrbitCamera` (`orbit`, `pan`, `zoom`, `fit`, `fitBox`, `fitVertices`), `Projection`, `CameraMatrices`, `matrices`, `project`, `rayAt`, `viewDirection` |
| `ithaca/view3d/stereo.h` | `view3d_core` | `StereoParams`, `StereoMode`, `Convergence`, `HalfAspect`, `EyeView`, `eyeAspect`, `eyeCamera`, `stereoEyes` |
| `ithaca/view3d/picking.h` | `view3d_core` | `pickNearestPoint`, `rayTriangle`, `MeshRef`, `MeshHit`, `raycastMesh`, `DragKind`, `DragRule`, `DragQuery`, `DragSolver`, `solveDrag`, `rayPlane`, `closestOnLine`, `slideOnMesh` |
| `ithaca/view3d/labels.h` | `view3d_core` | `LabelRequest`, `LabelPlacement`, `LabelLayoutOptions`, `layoutLabels` (rozmístění popisků bez překryvu) |
| `ithaca/view3d/viewport.h` | `view3d` | `Viewport`, `MeshView`, `MeshStyle`, `Shading`, `PointMarker`, `Polyline3`, `Occluded`, `LabelMode`, `ViewportEvents`, `LayerId` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### Kamera

`OrbitCamera` drží cíl, `yaw` (0 = kamera na +Z, kladný směrem k +X), `pitch` (±89°), vzdálenost
v metrech, zorné pole a druh projekce; hodnoty smí aplikace měnit přímo a ukládat. `matrices(camera,
aspect)` dá `CameraMatrices` (pohled, projekce, poloha oka). Ortografie má v rovině cíle stejné měřítko
jako perspektiva, takže přepnutí nezmění velikost modelu. Blízká a daleká rovina se volí automaticky
(2 % a 50× vzdálenosti), nebo je nastaví aplikace.

Zaměření: `fitBox(lo, hi, padding, aspect)` dá cíl do středu kvádru a vzdálenost tak, aby se do obrazu
s poměrem stran `aspect` vešla koule opsaná kvádru zvětšená o výplň `padding` (0,1 = 10 %; rozhoduje
užší ze zorných polí – u jednoho oka split-screen `eyeAspect`). `fit(points, n, …)` totéž pro obal
bodů a `fitVertices(positions, vertex_count, indices, index_count, padding, aspect)` pro **podmnožinu
vrcholů** sítě (např. obličej bez krku; `indices = nullptr` = celá síť). Směr pohledu (`yaw`,
`pitch`) se nemění. Ukázka: tlačítka „Focus face“ a „Fit all“ v `examples/hello-3d`.

### Výběr a tah

- `pickNearestPoint` – nejbližší bod k myši v poloměru (pixely), při shodě vyhraje bod blíže kameře.
- `raycastMesh(ray, MeshRef)` – nejbližší zásah: číslo trojúhelníku, barycentrické souřadnice, bod.
  Hrany mají toleranci 1e-5 – paprsek přesně na společné hraně dvou trojúhelníků nepropadne.
- `DragRule` + `solveDrag(rule, camera, ray, start, out)`:

| `DragKind` | Co dělá |
|---|---|
| `ScreenPlane` | rovina rovnoběžná s obrazem procházející výchozí polohou bodu (výchozí) |
| `Axis` | přímka `start + s · axis` (bod nejblíže paprsku) |
| `Plane` | rovina výchozí polohou s **normálou** `axis` (rovina Y/Z → normála X) |
| `Custom` | zpětné volání `DragSolver(DragQuery, out)` – křivka, plocha, cokoli; `slideOnMesh` = po povrchu sítě |

### Stereo mockup

`StereoParams`: `mode` (`Mono` / `SideBySide`), `eye_separation` (m, výchozí 0,064), `convergence_distance`
(m, rovina nulové paralaxy), `convergence` (`Parallel` = rovnoběžné osy s posunem obrazu, „off-axis“ –
nulovou paralaxu má celá rovina konvergence, bez svislé paralaxy; `ToeIn` = oči natočené na bod
konvergence – nulovou paralaxu má jen ten bod), `swap_eyes` (pravé oko vlevo, křížový pohled),
`half_aspect` (`Native` = oko má poměr své poloviny; `Squeezed` = poměr celého obrazu stlačený do poloviny,
formát „side-by-side half“). `stereoEyes(center, params, eyes)` vrátí 1 nebo 2 `EyeView` (matice a výřez
cílového obrazu); `center` se počítá s poměrem `eyeAspect(...)`. U ortografické kamery posun obrazu
paralaxu nevytvoří, proto se tam vždy použije natočení.

### `Viewport`

| Metoda | Co dělá |
|---|---|
| `addMesh(MeshView, MeshStyle)` | vrstva sítě (data se zkopírují, renderer je nahraje jednou); UV **po rozích** trojúhelníků; `MeshView::uv_origin` = `render::UvOrigin::TopLeft` (výchozí, `v = 0` horní řádek obrázku) nebo `BottomLeft` (`v` roste nahoru – knihovna převrátí sama; konvence viz [render.md](render.md)) |
| `updatePositions(layer, positions, n)` | nové polohy bez nové topologie (deformace každý snímek) |
| `setStyle`, `setVisible`, `removeMesh` | vzhled (`Shading::Lit/Unlit/Textured`, barva, textura `view::ImageId`, drátěný překryv), viditelnost |
| `setPoints(PointMarker*, n, Occluded)` | značky na tento snímek: barva, velikost v bodech, zámek, výběr, `DragRule`, popisek; za sítí `Hide` / `Dim` / `Show` |
| `setLabelMode(LabelMode)` | popisky značek: `Arrange` (výchozí – odsunou se, aby se nepřekrývaly a nezakrývaly body; co se nevejde, ukáže se jen při najetí; najetý a vybraný bod mají přednost; odsunutý popisek má spojnici), `HoverOnly` (jen u bodu pod myší), `Always` (vždy vpravo, bez odsouvání – dřívější chování) |
| `setPolylines(Polyline3*, n)` | křivky na tento snímek (šířka v bodech, uzavřená, `on_top`) |
| `setStereo`, `setBackground` | stereo režim a parametry, barva pozadí |
| `draw(ui, id, box, camera)` | jeden snímek: myš, kreslení, obrázek v `box`; vrací `ViewportEvents` |
| `overlay()` | plátno přes viewport z posledního `draw` (2D popisky) |
| `renderToImage(w, h, camera)` | tatáž scéna (i split-screen) do `io::Image` bez okna |

Myš (priorita): bod pod myší (najetí, klik = `clicked_point`, tah levým = `drag_*` s polohou podle
`DragRule`, zamčený bod se netáhne) → povrch sítě (klik = `surface_hit`, vrstva, trojúhelník,
barycentrické souřadnice) → kamera (tah levým = orbit, pravým / prostředním / Shift + levým = posun,
kolečko = zoom). Ve split-screen se vybírá v oku, nad jehož polovinou myš je (`eye_under_mouse`).

Pořadí kreslení: neprůhledné sítě → průhledné sítě → křivky → značky (u `Dim` nejdřív slabě bez testu
hloubky, pak plně s testem) → popisky na plátně. Velikosti v logických bodech se násobí `pixelScale`.

Rozšíření `render` pro 3D (podrobně v [render.md](render.md)): `createMesh` (UV po rozích),
`updateMeshPositions`, `drawMesh` (materiály `Lit`, `Unlit`, `Textured`, drátěný překryv z
barycentrických souřadnic), `drawPoints`, `drawLines` (velikost v pixelech), `RendererStats::meshes`.

## Chyby

| Situace | Kód |
|---|---|
| `addMesh` bez poloh či trojúhelníků, index mimo rozsah | `InvalidArgument` |
| `updatePositions` neznámé vrstvy / jiný počet vrcholů | `NotFound` / `InvalidArgument` |
| `renderToImage` s nekladným rozměrem | `InvalidArgument` |
| renderer nevytvořil cíl nebo síť | `Device` (z rendereru) |

`draw` chybu nevrací: neúspěch rendereru zapíše do logu (kanál `view3d`) a box zůstane prázdný.
Funkce `view3d_core` chyby nehlásí – vracejí `false` / `index = -1` / `hit = false` (bod za kamerou,
paprsek rovnoběžný s osou nebo rovinou, mimo síť). Při běhu bez okna (`MemoryRenderer`) se nic nekreslí,
ale výběr a tah fungují (počítají se na CPU) a `renderToImage` vrátí černý obrázek.

## Příklad

Stejný kód se překládá a spouští jako test `test_view3d_core_example` (`tests/view3d_core/example_view3d.cpp`).

```cpp
#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/picking.h>
#include <ithaca/view3d/stereo.h>

using namespace ithaca::view3d;

// Kotva brady: mys nad ni v obraze 800 x 600 bodu, tah jen po svisle ose.
static bool dragChin(float& new_height) {
    OrbitCamera camera;                       // na ose +Z pred osobou, 0.6 m od cile
    camera.yaw = 0.3f;                        // trochu z boku (smerem k leve strane osoby, +X)
    const CameraMatrices m = matrices(camera, 800.f / 600.f);

    // 1. Ktery bod je pod mysi? (souradnice obrazu 0..1, polomer v bodech)
    const Vec3 anchors[2] = {{0.f, -0.09f, 0.03f}, {0.f, 0.05f, 0.08f}};
    float x01 = 0.f;
    float y01 = 0.f;
    float depth = 0.f;
    if (!project(m, anchors[0], x01, y01, depth)) return false;
    const PointPick pick = pickNearestPoint(m, 800.f, 600.f, x01 + 0.002f, y01, anchors, 2, 8.f);
    if (pick.index != 0) return false;

    // 2. Tah o 30 bodu nahoru, bod smi jen po ose Y.
    DragRule rule;
    rule.kind = DragKind::Axis;
    rule.axis = {0.f, 1.f, 0.f};
    Vec3 moved;
    if (!solveDrag(rule, m, rayAt(m, x01, y01 - 30.f / 600.f), anchors[0], moved)) return false;
    new_height = moved.y;

    // 3. Stereo mockup: dvojice oci pro split-screen (body v 0.6 m maji nulovou paralaxu).
    StereoParams stereo;
    stereo.mode = StereoMode::SideBySide;
    EyeView eyes[2];
    const int count = stereoEyes(matrices(camera, eyeAspect(800.f / 600.f, stereo)), stereo, eyes);
    return count == 2 && eyes[0].viewport01.x == 0.f && eyes[1].viewport01.x == 0.5f;
}
```

Viewport ve stránce (zkráceno z `examples/hello-3d/main.cpp`):

<!-- doc-check: skip: výňatek z metody stránky (examples/hello-3d/main.cpp), členy třídy vynechány -->
```cpp
// jednou: vrstva site s UV po rozich
view3d::LayerId head = viewport_.addMesh(mesh_view, style).value();
// kazdy snimek: znacky jsou data aplikace, viewport jen vrati novou polohu
viewport_.setPoints(markers.data(), markers.size());
const view3d::ViewportEvents ev = viewport_.draw(ui, "head", box, camera_);
if (ev.dragging) anchor(ev.drag_point).position = ev.drag_position;
```

## Hooky

`view3d` aplikaci nevolá jinak než přes vrácené `ViewportEvents` a přes vlastní omezení tahu
(`DragRule::custom`, zpětné volání na vlákně GUI během `draw`). Místa, kde se dosazuje chování:

| Místo | Kdo dosazuje | K čemu |
|---|---|---|
| `DragSolver` v `DragRule` | aplikace (editor) | tah po spline, po křivce brady, po povrchu s omezením poloměru vlivu |
| `render::IRenderer` za `AppServices::renderer()` | `gui` (OpenGL), běh bez okna (`MemoryRenderer`) | kreslení bez OpenGL ve `view3d` |
| `gui::Images::wrapTexture` / `textureOf` | `gui` | cíl kreslení jako `view::ImageId`, textura sítě z obrázku aplikace |

Testy: `test_view3d_core_camera`, `_stereo`, `_picking`, `_example` (bez okna, i s vypnutým GUI);
`test_view3d_input` (běh bez okna, vstřikovaná myš: najetí, klik, tah v rovině obrazu / po ose / po
povrchu, zamčený bod, orbit, zoom, klik na povrch, únik zdrojů); `test_view3d_render` (skryté okno:
pixely jednoho oka a split-screen, paralaxa, prohození očí, orientace obrazu v okně, únik zdrojů; bez
displeje kód 77); `test_view3d_hello_app` (ukázka se skrytým oknem); `test_render_gl_renderer` (sítě,
UV po rozích, deformace, drátěný překryv, body, úsečky).

Snímky ukázky: `ITHACA_SCREENSHOT=logs/hello-3d.png hello-3d --hidden` uloží `logs/hello-3d.png`
(jedno oko) a `logs/hello-3d-stereo.png` (split-screen).
