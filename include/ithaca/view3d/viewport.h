// @component view3d
// @purpose   3D pohled pro stranky: vrstvy siti s materialy, body s omezenim tahu, krivky, orbit/posun/zoom mysi, jedno oko nebo split-screen stereo, render do obrazku bez okna.
// @depends   core, io, view, render_api, view3d_core
// @thread    gui
//
// Viewport kresli scenu rendererem okna (render::IRenderer) do cile mimo obrazovku a ten ukaze
// jako obrazek pres view::Ui - aplikace nevidi OpenGL, ImGui ani SDL. Pouziti ze stranky:
//
//   // jednou (napr. v konstruktoru aplikace):
//   view3d::Viewport viewport(services);
//   view3d::LayerId head = viewport.addMesh(mesh_view, style).value();
//   // kazdy snimek:
//   viewport.updatePositions(head, positions, vertex_count);        // jen kdyz se sit zmenila
//   viewport.setPoints(anchors, anchor_count);                       // znacky = data aplikace
//   const view3d::ViewportEvents ev = viewport.draw(ui, "head-3d", box, camera_);
//   if (ev.dragging) anchors_[index_of(ev.drag_point)].position = ev.drag_position;
//
// Viewport NEMENI data aplikace: tah vrati novou polohu podle pravidla bodu (DragRule) a aplikace
// rozhodne (zamek, polomer vlivu, kontrola site). Body a krivky se predavaji kazdy snimek; site
// se nahraji jednou (addMesh) a meni se jen polohy (updatePositions).
//
// Mys (v tomto poradi prednosti): bod pod mysi (najeti, klik = vyber, tah levym = posun bodu
// podle jeho pravidla) -> povrch site (klik = zasah s trojuhelnikem a barycentrickymi
// souradnicemi) -> kamera: tah levym = orbit, tah pravym / prostrednim nebo Shift + levym = posun,
// kolecko = zoom. Ve split-screen rezimu se vybira v oku, nad jehoz polovinou mys je.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/style.h>
#include <ithaca/view/ui.h>
#include <ithaca/view3d/camera.h>
#include <ithaca/view3d/labels.h>
#include <ithaca/view3d/math.h>
#include <ithaca/view3d/picking.h>
#include <ithaca/view3d/stereo.h>

#include <cstddef>
#include <cstdint>
#include <memory>

namespace ithaca::gui {
class AppServices;
}

namespace ithaca::view3d {

// Cislo vrstvy site ve viewportu. 0 = zadna.
using LayerId = uint32_t;

// Pohled na sit aplikace pro addMesh (knihovna si data zkopiruje).
struct MeshView {
    const float*    positions = nullptr;      // 3 na vrchol [m]
    size_t          vertex_count = 0;
    const uint32_t* triangles = nullptr;      // 3 indexy na trojuhelnik
    size_t          triangle_count = 0;
    const float*    uv_per_corner = nullptr;  // volitelne 2 na roh trojuhelniku (svy textury)
    render::UvOrigin uv_origin = render::UvOrigin::TopLeft;   // v = 0 nahore (TopLeft) nebo dole (BottomLeft)
};

// Jak se povrch site kresli.
enum class Shading : uint8_t {
    Lit = 0,          // barva se stinovanim (tvar)
    Unlit = 1,        // plocha barva
    Textured = 2,     // textura podle UV po rozich (kontrola mapovani)
    TexturedLit = 3,  // textura se studiovym stinovanim, odleskem a volitelnym reliefem (bump)
    Cornea = 4,       // pruhledna rohovka oka (Fresnel a ostre odlesky Purkinje)
};

// Vzhled vrstvy site.
struct MeshStyle {
    Shading       shading = Shading::Lit;
    view::Rgba    color{0.80f, 0.72f, 0.66f, 1.f};    // barva povrchu (u Textured/TexturedLit nasobi texturu)
    view::ImageId texture;                            // obrazek z gui::Images (Textured, TexturedLit)
    view::ImageId bump_texture;                       // vyskova mapa [0..1] z gui::Images (TexturedLit)
    float         bump_strength = 0.f;                // sila reliefu (napr. 0.24 kuze, 0.36 duhovka)
    float         specular = 0.08f;                   // sila odlesku (TexturedLit)
    float         shininess = 36.f;                   // ostrost odlesku (TexturedLit)
    bool          alpha_blend = false;                // michani alfa (rasy, polopruhledne vrstvy)
    bool          surface = true;                     // false = jen dratovy model
    bool          wireframe = false;                  // hrany trojuhelniku pres povrch
    view::Rgba    wire_color{0.06f, 0.07f, 0.10f, 0.75f};
    float         wire_width_px = 1.f;                // v logickych bodech
};

// Znacka (kotva, vrchol) - data aplikace, predavaji se kazdy snimek.
struct PointMarker {
    uint32_t    id = 0;                               // cislo aplikace (0 se nepouziva)
    Vec3        position;
    view::Rgba  color{1.f, 0.78f, 0.25f, 1.f};
    float       size_px = 10.f;                       // prumer v logickych bodech
    bool        locked = false;                       // zamceny bod jde vybrat, ale ne tahnout
    bool        selected = false;                     // vybrany bod se kresli vetsi a se svetlym okrajem
    DragRule    drag;                                 // omezeni tahu (view3d/picking.h)
    const char* label = nullptr;                      // popisek vedle bodu (nullptr = zadny)
};

// Lomena cara ve 3D (krivka, obrys) - data aplikace, predavaji se kazdy snimek.
struct Polyline3 {
    uint32_t    id = 0;
    const Vec3* points = nullptr;
    size_t      count = 0;
    view::Rgba  color{0.35f, 0.85f, 0.95f, 1.f};
    float       width_px = 2.f;                       // v logickych bodech
    bool        closed = false;
    bool        on_top = false;                       // true = videt i za siti
};

// Jak se ukazuji popisky znacek (PointMarker::label).
enum class LabelMode : uint8_t {
    Arrange,     // vychozi: popisky se odsunou, aby se neprekryvaly (view3d/labels.h); co se nevejde,
                 // ukaze se jen pri najeti mysi na bod (najety a vybrany bod maji prednost)
    HoverOnly,   // popisek jen u bodu pod mysi
    Always,      // vzdy vpravo vedle bodu, bez odsouvani (popisky se smi prekryvat)
};

// Znacky za siti: skryt (a nevybirat) / kreslit slabe a nechat vybrat / kreslit plne.
enum class Occluded : uint8_t { Hide, Dim, Show };

// Co se ve viewportu v tomto snimku stalo.
struct ViewportEvents {
    bool     hovered = false;                         // mys je nad viewportem
    uint32_t hovered_point = 0;                       // id bodu pod mysi (0 = zadny)
    uint32_t clicked_point = 0;                       // klik (bez tahu) na bod
    bool     drag_started = false;                    // tah bodu zacal v tomto snimku
    bool     dragging = false;                        // tah bodu probiha; drag_position plati
    bool     drag_ended = false;                      // tah bodu skoncil v tomto snimku
    uint32_t drag_point = 0;                          // id tazeneho bodu
    Vec3     drag_position;                           // nova poloha podle DragRule bodu
    bool     surface_hit = false;                     // klik na povrch site (mimo body)
    LayerId  hit_layer = 0;
    uint32_t hit_triangle = 0;
    float    hit_bary[3] = {0.f, 0.f, 0.f};
    Vec3     hit_position;
    bool     camera_changed = false;                  // orbit, posun nebo zoom v tomto snimku
    int      eye_under_mouse = 0;                     // -1 leve, +1 prave, 0 jedno oko / mimo
};

class Viewport {
public:
    // Viewport kresli rendererem okna; `services` musi zit dele nez viewport. Vlakno: GUI.
    // Chybu nehlasi.
    explicit Viewport(gui::AppServices& services);
    // Uvolni site, cil kresleni a jeho obrazek. Vlakno: GUI. Chybu nehlasi.
    ~Viewport();
    Viewport(const Viewport&) = delete;
    Viewport& operator=(const Viewport&) = delete;

    // ---- vrstvy siti ----------------------------------------------------------------------------
    // Prida sit jako vrstvu (data se zkopiruji; renderer je nahraje jednou). Vlakno: GUI.
    // Chyba: InvalidArgument (chybi data, index mimo rozsah), Device.
    Result<LayerId> addMesh(const MeshView& mesh, const MeshStyle& style = {});
    // Nove polohy vrcholu bez zmeny topologie (deformace kazdy snimek). Vlakno: GUI.
    // Chyba: NotFound (neznama vrstva), InvalidArgument (jiny pocet vrcholu).
    Status updatePositions(LayerId layer, const float* positions, size_t vertex_count);
    // Zmeni vzhled vrstvy. Vlakno: GUI. Chybu nehlasi (neznama vrstva se ignoruje).
    void setStyle(LayerId layer, const MeshStyle& style);
    // Skryje nebo ukaze vrstvu (skryta se ani nevybira). Vlakno: GUI. Chybu nehlasi.
    void setVisible(LayerId layer, bool visible);
    // Odebere vrstvu. Vlakno: GUI. Chybu nehlasi.
    void removeMesh(LayerId layer);

    // ---- znacky, krivky, vzhled ------------------------------------------------------------------
    // Znacky pro dalsi draw / renderToImage (zkopiruji se, vcetne pravidel tahu). Vlakno: GUI.
    // Chybu nehlasi.
    void setPoints(const PointMarker* points, size_t count, Occluded occluded = Occluded::Dim);
    // Jak se ukazuji popisky znacek (vychozi LabelMode::Arrange). Vlakno: GUI. Chybu nehlasi.
    void setLabelMode(LabelMode mode);
    // Krivky pro dalsi draw / renderToImage (zkopiruji se). Vlakno: GUI. Chybu nehlasi.
    void setPolylines(const Polyline3* lines, size_t count);
    // Stereo rezim a jeho parametry. Vlakno: GUI. Chybu nehlasi.
    void setStereo(const StereoParams& params);
    // Aktualni stereo parametry. Vlakno: GUI. Chybu nehlasi.
    const StereoParams& stereo() const;
    // Barva pozadi. Vlakno: GUI. Chybu nehlasi.
    void setBackground(view::Rgba color);

    // ---- jeden snimek ------------------------------------------------------------------------------
    // Vykresli scenu do `box`, obslouzi mys (orbit / posun / zoom meni `camera`) a vrati udalosti.
    // Vlakno: GUI. Chybu nehlasi (neuspech rendereru se zapise do logu, box zustane prazdny).
    ViewportEvents draw(view::Ui& ui, const char* id, view::Box box, OrbitCamera& camera);
    // Platno pres viewport z posledniho draw (popisky, 2D prekryvy); plati jen v tomtez snimku.
    // Vlakno: GUI. Chybu nehlasi (pred prvnim draw nullptr).
    view::Canvas* overlay();

    // ---- render mimo okno: nahledy, testy -----------------------------------------------------------
    // Vykresli tutez scenu (vcetne stereo rezimu) do obrazku `width` x `height` pixelu (RGBA,
    // radky shora dolu). Pri behu bez okna je obrazek cerny. Vlakno: GUI.
    // Chyba: InvalidArgument (nekladny rozmer), Device.
    Result<io::Image> renderToImage(int width, int height, const OrbitCamera& camera);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::view3d
