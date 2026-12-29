// @component render_api
// @purpose   Rozhrani rendereru (IRenderer) bez typu grafickeho API: textury, site, body a usecky ve 3D, cile kresleni mimo obrazovku, zakladni stavy.
// @depends   core, io
// @thread    gui
//
// Aplikace toto rozhrani bezne nepotrebuji - pouziva ho vrstva gui (obrazky, snimek okna) a
// view3d (3D pohled kresleny do textury). Rozhrani je zamerne bez typu OpenGL: zdroje jsou nepruhledna cisla
// (TextureId, TargetId), kresleni do cile je ohranicene beginTarget / endTarget a zadny stav se
// neprenasi "bokem". Dnes existuje implementace nad OpenGL 3.3 core (render/opengl.h); druha
// implementace (napr. SDL3 GPU) se da doplnit bez zmeny volajicich.
//
// VSECHNA volani patri vlaknu, ktere vlastni graficky kontext (vlakno GUI). Data z jinych vlaken
// se nahravaji pres gui::Images::postUpdate / postRegion, nikdy primo.
//
// Matice (view, proj, model) jsou 4 x 4 cisel float ve sloupcovem poradi (jako OpenGL a
// view3d::Mat4): prvek radku r a sloupce c lezi na indexu c * 4 + r.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>

#include <cstddef>
#include <cstdint>

namespace ithaca::render {

// Cislo textury vydane rendererem. 0 = zadna.
struct TextureId {
    uint32_t value = 0;
    // true = cislo ukazuje na texturu. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool valid() const { return value != 0; }
};

// Cislo cile kresleni mimo obrazovku. 0 = zadny.
struct TargetId {
    uint32_t value = 0;
    // true = cislo ukazuje na cil. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool valid() const { return value != 0; }
};

// Cislo site vydane rendererem. 0 = zadna.
struct MeshId {
    uint32_t value = 0;
    // true = cislo ukazuje na sit. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool valid() const { return value != 0; }
};

// Kde lezi pocatek souradnic UV (u, v) vuci obrazku textury. Konvence knihovny: obrazky
// (io::Image) maji radky SHORA DOLU a textura se nahrava v tomtez poradi, takze s TopLeft je
// v = 0 horni radek obrazku a v roste dolu (jako glTF, DirectX). BottomLeft = v = 0 je SPODNI
// radek a v roste nahoru (OpenGL, OBJ, Blender, kontrakt editoru avatara); renderer pak v pri
// nahrani site prevrati sam (v' = 1 - v). u roste vzdy doleva -> doprava.
enum class UvOrigin : uint8_t {
    TopLeft,      // v = 0 nahore (vychozi, beze zmeny dat)
    BottomLeft,   // v = 0 dole (v roste nahoru)
};

// Popis trojuhelnikove site pro createMesh. Renderer si data zkopiruje; volajici je smi hned zahodit.
struct MeshDesc {
    const float*    positions = nullptr;      // 3 cisla (x, y, z) na vrchol, metry
    size_t          vertex_count = 0;
    const uint32_t* triangles = nullptr;      // 3 indexy vrcholu na trojuhelnik
    size_t          triangle_count = 0;
    const float*    normals = nullptr;        // volitelne 3 na vrchol; nullptr = renderer je spocita
                                              // z ploch trojuhelniku (hladke stinovani)
    const float*    uv_per_corner = nullptr;  // volitelne 2 na ROH trojuhelniku (triangle_count * 3 * 2):
                                              // tyz vrchol smi mit v ruznych trojuhelnicich jine UV (svy)
    UvOrigin        uv_origin = UvOrigin::TopLeft;   // orientace v v uv_per_corner (viz UvOrigin)
};

// Pevna sada materialu (zadny zdroj shaderu v rozhrani).
enum class Material : uint8_t {
    Lit = 0,          // plna barva se stinovanim (svetlo od kamery, obe strany povrchu)
    Unlit = 1,        // plna barva bez stinovani
    Textured = 2,     // textura podle UV po rozich krat barva, bez stinovani (kontrola mapovani)
    TexturedLit = 3,  // textura podle UV se studiovym stinovanim, odleskem a volitelnym reliefem (bump)
    Cornea = 4,       // pruhledna rohovka oka (Fresnel a ostre odlesky Purkinje)
};

// Jedno kresleni site.
struct DrawMesh {
    MeshId    mesh;
    Material  material = Material::Lit;
    float     model[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};   // poloha site ve scene
    float     view[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float     proj[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float     color[4] = {0.8f, 0.8f, 0.8f, 1.f};      // barva (u Textured/TexturedLit nasobi texturu); alfa = pruhlednost
    TextureId texture;                                  // Textured a TexturedLit; neplatna = jen barva
    TextureId bump_texture;                             // TexturedLit: vyskova mapa [0..1] (0.5 = rovina)
    float     bump_strength = 0.f;                      // TexturedLit: sila reliefu (napr. 0.24 kuze, 0.36 duhovka)
    float     specular = 0.08f;                         // TexturedLit: sila odlesku Blinn-Phong
    float     shininess = 36.f;                         // TexturedLit: ostrost odlesku
    bool      alpha_blend = false;                      // michani alfa (rasy s pruhlednou spickou, polopruhledne vrstvy)
    bool      surface = true;                           // false = kresli se jen dratovy prekryv
    bool      wireframe = false;                        // hrany trojuhelniku pres povrch
    float     wire_color[4] = {0.f, 0.f, 0.f, 0.85f};
    float     wire_width_px = 1.f;                      // sirka hrany v pixelech cile
};

// Body (vrcholy, kotvy) jako ctverecky nebo kolecka s velikosti v pixelech cile.
struct DrawPoints {
    const float* positions = nullptr;         // 3 cisla na bod
    size_t       count = 0;
    const float* colors = nullptr;            // volitelne 4 cisla (rgba 0..1) na bod; nullptr = `color`
    const float* sizes_px = nullptr;          // volitelne 1 cislo na bod; nullptr = `size_px`
    float        color[4] = {1.f, 1.f, 1.f, 1.f};
    float        size_px = 8.f;               // prumer bodu v pixelech cile
    float        view[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float        proj[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    bool         round = true;                // true = kolecko s tmavym okrajem, false = ctverec
    bool         depth_test = true;           // false = bod je videt i za siti
    float        depth_bias = 0.002f;         // posun hloubky ke kamere (bod lezici na povrchu nezmizi)
};

// Usecky ve 3D (krivky, osy, obrysy) se sirkou v pixelech cile.
struct DrawLines {
    const float* positions = nullptr;         // 6 cisel na usecku: zacatek (x, y, z) a konec (x, y, z)
    size_t       segment_count = 0;
    float        color[4] = {1.f, 1.f, 1.f, 1.f};
    float        width_px = 1.5f;
    float        view[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float        proj[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    bool         depth_test = true;
    float        depth_bias = 0.001f;         // posun hloubky ke kamere (krivka na povrchu nezmizi)
};

// Filtrovani textury pri zvetseni a zmenseni.
enum class TextureFilter : uint8_t { Linear, Nearest };

// Chovani mimo rozsah souradnic 0..1.
enum class TextureWrap : uint8_t { Clamp, Repeat };

// Volby nove textury.
struct TextureOptions {
    TextureFilter filter = TextureFilter::Linear;
    TextureWrap   wrap = TextureWrap::Clamp;
};

// Rozmer v pixelech.
struct PixelSize {
    int width = 0;
    int height = 0;
};

// Michani barev pri kresleni.
enum class BlendMode : uint8_t { None, Alpha, Additive };

// Pocitadla zdroju a prace rendereru (testy uniku, mereni rozpoctu nahravani).
struct RendererStats {
    int      textures = 0;            // prave existujici textury (bez textur cilu)
    int      targets = 0;             // prave existujici cile
    int      meshes = 0;              // prave existujici site
    uint64_t texture_bytes = 0;       // pamet zivych textur (odhad: sirka * vyska * bajty na pixel)
    uint64_t uploads = 0;             // kolikrat se nahravala data (create, update, region)
    uint64_t uploaded_bytes = 0;      // kolik bajtu se celkem nahralo
    uint64_t draw_calls = 0;          // kolikrat se kreslila sit, body nebo usecky
};

class IRenderer {
public:
    virtual ~IRenderer() = default;

    // ====== textury ==============================================================================
    // Vytvori texturu z obrazku (Gray8, Rgb8 nebo Rgba8). Vlakno: GUI.
    // Chyba: InvalidArgument (neplatny obrazek), Device (graficke API texturu nevytvorilo).
    virtual Result<TextureId> createTexture(const io::Image& image, const TextureOptions& options = {}) = 0;
    // Nahradi cely obsah textury; kdyz ma obrazek jiny rozmer nebo format, textura se pod stejnym
    // cislem vytvori znovu. Vlakno: GUI. Chyba: NotFound (nezname cislo), InvalidArgument.
    virtual Status updateTexture(TextureId id, const io::Image& image) = 0;
    // Nahraje cast textury: `part` se zapise s levym hornim rohem v (x, y). Format musi byt stejny
    // jako u textury. Vlakno: GUI.
    // Chyba: NotFound, InvalidArgument (jiny format, oblast presahuje texturu, neplatny obrazek).
    virtual Status updateTextureRegion(TextureId id, int x, int y, const io::Image& part) = 0;
    // Zrusi texturu. Vlakno: GUI. Chybu nehlasi (nezname cislo se ignoruje).
    virtual void destroyTexture(TextureId id) = 0;
    // Rozmer textury v pixelech. Vlakno: GUI. Chybu nehlasi (nezname cislo = 0 x 0).
    virtual PixelSize textureSize(TextureId id) const = 0;

    // ====== site ======================================================================================
    // Nahraje trojuhelnikovou sit (polohy, volitelne normaly a UV po rozich, indexy). Vlakno: GUI.
    // Chyba: InvalidArgument (chybi polohy nebo trojuhelniky, index mimo rozsah), Device.
    virtual Result<MeshId> createMesh(const MeshDesc& mesh) = 0;
    // Nahradi polohy vrcholu BEZ noveho nahrani topologie a UV (deformace kazdy snimek); normaly
    // se prepocitaji z ploch. `vertex_count` musi byt stejny jako pri createMesh. Vlakno: GUI.
    // Chyba: NotFound (nezname cislo), InvalidArgument (jiny pocet vrcholu, nullptr).
    virtual Status updateMeshPositions(MeshId id, const float* positions, size_t vertex_count) = 0;
    // Zrusi sit. Vlakno: GUI. Chybu nehlasi (nezname cislo se ignoruje).
    virtual void destroyMesh(MeshId id) = 0;
    // Nakresli sit do prave otevreneho cile (nebo obrazovky) s testem hloubky podle setDepthTest
    // a michanim podle setBlend. Vlakno: GUI. Chybu nehlasi (nezname cislo nekresli nic).
    virtual void drawMesh(const DrawMesh& draw) = 0;
    // Nakresli body. Velikost je v pixelech prave nastavene vykreslovaci oblasti. Vlakno: GUI.
    // Chybu nehlasi (prazdna data nekresli nic).
    virtual void drawPoints(const DrawPoints& draw) = 0;
    // Nakresli usecky. Sirka je v pixelech prave nastavene vykreslovaci oblasti. Vlakno: GUI.
    // Chybu nehlasi (prazdna data nekresli nic).
    virtual void drawLines(const DrawLines& draw) = 0;

    // ====== cil kresleni mimo obrazovku =============================================================
    // Vytvori cil s barevnou texturou RGBA (a volitelne hloubkou). Vlakno: GUI.
    // Chyba: InvalidArgument (nekladny rozmer), Device.
    virtual Result<TargetId> createTarget(int width, int height, bool depth) = 0;
    // Zmeni rozmer cile (obsah se zahodi). Vlakno: GUI. Chyba: NotFound, InvalidArgument, Device.
    virtual Status resizeTarget(TargetId id, int width, int height) = 0;
    // Zrusi cil i jeho texturu. Vlakno: GUI. Chybu nehlasi (nezname cislo se ignoruje).
    virtual void destroyTarget(TargetId id) = 0;
    // Zacne kreslit do cile: nastavi vykreslovaci oblast na cely cil a vymaze ho barvou
    // `clear_rgba` (4 slozky 0..1). Cile se nevnoruji. Vlakno: GUI.
    // Chyba: NotFound, Busy (jiny cil je prave otevreny).
    virtual Status beginTarget(TargetId id, const float clear_rgba[4]) = 0;
    // Ukonci kresleni do cile a vrati kresleni na obrazovku. Vlakno: GUI. Chybu nehlasi.
    virtual void endTarget() = 0;
    // Textura, do ktere cil kresli (lze ji ukazat jako obrazek). POZOR: radky textury cile jsou
    // ulozene ZDOLA NAHORU (jako v OpenGL) - pri zobrazeni se svisla souradnice textury prevraci
    // (vyrez {0, 1, 1, -1}). readTarget orientaci opravuje sam. Vlakno: GUI.
    // Chybu nehlasi (nezname cislo = neplatne TextureId).
    virtual TextureId targetTexture(TargetId id) const = 0;
    // Precte obsah cile jako obrazek RGBA, radky shora dolu. Vlakno: GUI (blokuje do dokonceni
    // kresleni - jen pro snimky okna, nahledy a testy). Chyba: NotFound, Device.
    virtual Result<io::Image> readTarget(TargetId id) = 0;

    // ====== snimek na obrazovku a zakladni stavy =======================================================
    // Zacatek snimku na obrazovce: vykreslovaci oblast na cely ramec `width` x `height` pixelu a
    // vymazani barvou. Vlakno: GUI. Chybu nehlasi.
    virtual void beginFrame(int width, int height, const float clear_rgba[4]) = 0;
    // Vykreslovaci oblast v pixelech prave otevreneho cile nebo obrazovky (polovina cile = jedno
    // oko stereo nahledu). Vlakno: GUI. Chybu nehlasi.
    virtual void setViewport(int x, int y, int width, int height) = 0;
    // Michani barev pro dalsi kresleni. Vlakno: GUI. Chybu nehlasi.
    virtual void setBlend(BlendMode mode) = 0;
    // Zapne nebo vypne test hloubky. Vlakno: GUI. Chybu nehlasi.
    virtual void setDepthTest(bool enabled) = 0;

    // ====== mereni ========================================================================================
    // Pocitadla zdroju a nahravani. Vlakno: GUI. Chybu nehlasi.
    virtual RendererStats stats() const = 0;

    // Nepruhledne cislo textury v grafickem API pro kreslici backend rozhrani (OpenGL GLuint,
    // Metal id<MTLTexture>, Direct3D 11 ID3D11ShaderResourceView*). U rendereru bez grafiky
    // (MemoryRenderer, FakeRenderer) vraci hodnotu TextureId. Vlakno: GUI. Nezname cislo = 0.
    virtual uint64_t nativeHandle(TextureId id) const { return id.value; }
};

// Nepruhledne cislo textury v grafickem API pro kreslici backend uzivatelskeho rozhrani (vrstva
// gui ho preda ImGui). U rendereru bez grafiky (render::MemoryRenderer) vraci hodnotu TextureId.
// Aplikace ho nepotrebuji. Vlakno: GUI. Chybu nehlasi (nezname cislo = 0).
inline uint64_t nativeTextureHandle(const IRenderer& renderer, TextureId id) {
    return renderer.nativeHandle(id);
}

}  // namespace ithaca::render
