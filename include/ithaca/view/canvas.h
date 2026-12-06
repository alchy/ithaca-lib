// @component view
// @purpose   Kreslici platno (Canvas): tvary, davkove kresleni, text, obrazky, efekty motivu a vstup v oblasti.
// @depends   -
// @thread    gui
//
// Platno je JEDINA cesta, kterou aplikace a moduly kresli vlastni obsah (grafy, casova osa, prekryvy
// pres fotku, pas klaves). Nahrazuje ImDrawList. Barvy a pisma jsou role z motivu (Ink, Font) nebo
// barvy z dat (Paint::data) - viz view/style.h.
//
// Kdo platno dava: Ui::canvas(id, box), Ui::backgroundCanvas(), view3d::Viewport::overlay() a ramec
// modulu (vlastni pohled stranky parametru).
//
// Pravidla pro kresleni:
//   * kresli jen do area(); souradnice jsou logicke body okna (y dolu);
//   * vola se z vlakna GUI kazdy snimek - zadne blokovani, zadne cekani na jine vlakno;
//   * text() a label() PREKLADAJI (anglicky klic -> jazyk rozhrani, oblast textu Ui::pushTextScope);
//     cisla, jmena souboru a not predavej uz hotova - text bez prekladu se vypise beze zmeny;
//   * text v ramecku nesazej na hranu: pis do inner() ramecku (view/spacing.h) a delsi text zkrat
//     pres textFit();
//   * tisice usecek nebo trojuhelniku kresli JEDNIM volanim lines() / mesh(), ne smyckou.
//
// Implementace: ithaca::gui (nad ImGui, milnik M6), testkit::ProbeCanvas (testy bez okna).
#pragma once

#include <ithaca/view/format.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/input.h>
#include <ithaca/view/spacing.h>
#include <ithaca/view/style.h>

#include <cstdint>
#include <string>

namespace ithaca::view {

// Vrstva kresleni uvnitr jednoho platna: co je v Back, je vzdy POD tim, co je ve Front, bez ohledu
// na poradi volani (drive ImDrawList::ChannelsSplit).
enum class CanvasLayer : uint8_t { Back, Front };

class Canvas {
public:
    virtual ~Canvas() = default;

    // -- plocha a prostredi ---------------------------------------------------------------------
    // Kam smi pohled kreslit. Vlakno: GUI. Chybu nehlasi.
    virtual Box area() const = 0;
    // Cas GUI [s] pro animace. Vlakno: GUI. Chybu nehlasi.
    virtual double time() const = 0;
    // Meritko rozhrani (1 = 100 %). Vlakno: GUI. Chybu nehlasi.
    virtual float scale() const { return 1.f; }

    // -- tvary ------------------------------------------------------------------------------------
    // Usecka. Vlakno: GUI. Chybu nehlasi.
    virtual void line(Vec a, Vec b, Paint p, float width = 1.f) = 0;
    // Lomena cara pres `n` bodu; `closed` spoji posledni s prvnim. Vlakno: GUI. Chybu nehlasi.
    virtual void polyline(const Vec* pts, int n, Paint p, float width = 1.f, bool closed = false) = 0;
    // Vyplneny KONVEXNI mnohouhelnik. Vlakno: GUI. Chybu nehlasi.
    virtual void fill(const Vec* pts, int n, Paint p) = 0;
    // Plny obdelnik; `corners` rika, ktere rohy se zaobli polomerem `radius`. Vlakno: GUI. Chybu nehlasi.
    virtual void rect(Box b, Paint p, float radius = 0.f, uint8_t corners = CornersAll) = 0;
    // Obrys obdelniku. Vlakno: GUI. Chybu nehlasi.
    virtual void frame(Box b, Paint p, float radius = 0.f, float width = 1.f, uint8_t corners = CornersAll) = 0;
    // Plny kruh. Vlakno: GUI. Chybu nehlasi.
    virtual void disc(Vec center, float radius, Paint p) = 0;
    // Obrys kruhu. Vlakno: GUI. Chybu nehlasi.
    virtual void circle(Vec center, float radius, Paint p, float width = 1.f) = 0;
    // Plny trojuhelnik. Vlakno: GUI. Chybu nehlasi.
    virtual void triangle(Vec a, Vec b, Vec c, Paint p) = 0;
    // Kvadraticka Bezierova krivka. Vlakno: GUI. Chybu nehlasi.
    virtual void bezier(Vec a, Vec control, Vec b, Paint p, float width = 1.f) = 0;
    // Kubicka Bezierova krivka. Vlakno: GUI. Chybu nehlasi.
    virtual void bezierCubic(Vec a, Vec c1, Vec c2, Vec b, Paint p, float width = 1.f) = 0;
    // Oblouk kruznice od uhlu a0 do a1 [rad, 0 = vpravo, po smeru hodin]. Vlakno: GUI. Chybu nehlasi.
    virtual void arc(Vec center, float radius, float a0, float a1, Paint p, float width = 1.f) = 0;
    // Obdelnik s barevnym prechodem mezi ctyrmi rohy. Vlakno: GUI. Chybu nehlasi.
    virtual void gradient(Box b, Paint top_left, Paint top_right, Paint bottom_right, Paint bottom_left) = 0;

    // -- davkove kresleni: jedno volani misto tisicu ------------------------------------------------
    // `segment_count` usecek; `points` ma 2 body na usecku. Vlakno: GUI. Chybu nehlasi.
    virtual void lines(const Vec* points, int segment_count, Paint p, float width = 1.f) = 0;
    // Trojuhelnikova sit s barvou ve vrcholu: `colors` ma `point_count` barev, `triangles` 3 indexy
    // na trojuhelnik. Vlakno: GUI. Chybu nehlasi (index mimo rozsah je chyba volajiciho).
    virtual void mesh(const Vec* points, const Rgba* colors, int point_count, const uint32_t* triangles,
                      int triangle_count) = 0;

    // -- obrazky ------------------------------------------------------------------------------------
    // Obrazek do `dst`; `src_uv` je vyrez v souradnicich 0..1, `radius` zaobli rohy.
    // Vlakno: GUI. Chybu nehlasi (neplatne ImageId nekresli nic).
    virtual void image(ImageId image, Box dst, Box src_uv = {0.f, 0.f, 1.f, 1.f}, float alpha = 1.f, float radius = 0.f) = 0;
    // Opakovana (dlazdena) textura s dlazdici o hrane `tile_px`. Vlakno: GUI. Chybu nehlasi.
    virtual void imageTiled(ImageId image, Box dst, float tile_px, float alpha = 1.f, float radius = 0.f) = 0;

    // -- orez a vrstvy --------------------------------------------------------------------------------
    // Omezi dalsi kresleni na obdelnik (prunik s predchozim orezem). Vlakno: GUI. Chybu nehlasi.
    virtual void pushClip(Box b) = 0;
    // Zrusi posledni pushClip. Vlakno: GUI. Chyba: volani bez pushClip je chyba volajiciho (ignoruje se).
    virtual void popClip() = 0;
    // Prepne vrstvu, do ktere jdou dalsi volani (vychozi Front). Vlakno: GUI. Chybu nehlasi.
    virtual void setLayer(CanvasLayer layer) = 0;

    // -- efekty motivu (drive wdg::Brush, aura, softShadow, canvas) --------------------------------------
    // Mekka zare kolem obdelniku. Vlakno: GUI. Chybu nehlasi.
    virtual void glow(Box b, Paint p, float radius, float strength = 1.f) = 0;
    // Mekky stin pod obdelnikem. Vlakno: GUI. Chybu nehlasi.
    virtual void shadow(Box b, float radius) = 0;
    // Zrno papiru pres obdelnik (textura stetce je vnitrni). Vlakno: GUI. Chybu nehlasi.
    virtual void grain(Box b, float radius, float strength) = 0;
    // Skvrny platna na pozadi; `drift` je pomaly posun v case. Vlakno: GUI. Chybu nehlasi.
    virtual void paper(Box b, float alpha, float drift) = 0;

    // -- text -------------------------------------------------------------------------------------------
    // Text. `at` = levy horni roh (Left), stred horni hrany (Center), pravy horni roh (Right).
    // Vlakno: GUI. Chybu nehlasi (nullptr nekresli nic).
    virtual void text(Vec at, const char* s, Paint p, FontSpec f = Font::Label, Align a = Align::Left) = 0;
    // Sirka textu v danem pismu. Vlakno: GUI. Chybu nehlasi (nullptr = 0).
    virtual float textWidth(const char* s, FontSpec f = Font::Label) const = 0;
    // Vyska radku daneho pisma. Vlakno: GUI. Chybu nehlasi.
    virtual float lineHeight(FontSpec f = Font::Label) const = 0;
    // Text, ktery nepresahne `max_w`: delsi se zkrati tremi teckami (po celych znacich UTF-8).
    // Vlakno: GUI. Chybu nehlasi.
    virtual void textFit(Vec at, const char* s, float max_w, Paint p, FontSpec f = Font::Label, Align a = Align::Left) {
        if (!s) return;
        const std::string shown = fitText(s, max_w, [&](const char* candidate) { return textWidth(candidate, f); });
        text(at, shown.c_str(), p, f, a);
    }

    // -- hotove prvky grafu (stejny vzhled jako grafy ostatnich stranek) -----------------------------------
    // Maly popisek grafu. Vlakno: GUI. Chybu nehlasi.
    virtual void label(Vec at, const char* s, Align a = Align::Left) = 0;
    // Zahloubena plocha s mrizkou `cols` x `rows`; vraci jeji inner() - kam smi popisky uvnitr grafu.
    // Vlakno: GUI. Chybu nehlasi.
    virtual Box plotFrame(Box b, int cols, int rows) = 0;
    // Zaobleni plochy plotFrame. Vlakno: GUI. Chybu nehlasi.
    virtual float plotRadius() const { return 0.f; }
    // Krivka v plose grafu: `count` hodnot 0..1 rovnomerne pres sirku (0 = dole); `filled` prida
    // vypln pod krivkou barvou `fill`. Vlakno: GUI. Chybu nehlasi.
    virtual void plotCurve(Box plot, const float* values, int count, Paint line_paint, Paint fill_paint, bool filled) = 0;

    // -- typograficka rezerva (view/spacing.h) ---------------------------------------------------------------
    // Plocha pro text uvnitr ramecku s rohem `radius`. Vlakno: GUI. Chybu nehlasi.
    Box inner(Box frame_box, float radius = 0.f) const {
        const Inset pad = padFor(radius, scale());
        return frame_box.inset(pad.x, pad.y);
    }
    // Panel: obrys (a volitelne vypln) a vrati plochu pro jeho obsah. Vlakno: GUI. Chybu nehlasi.
    Box panel(Box b, Paint border, float radius = 0.f, const Paint* background = nullptr) {
        if (background) rect(b, *background, radius);
        frame(b, border, radius);
        return inner(b, radius);
    }

    // -- vstup ----------------------------------------------------------------------------------------------
    // Plny stav ukazatele v oblasti `b` (leve, prave i prostredni tlacitko, tah, kolecko). `id`
    // rozlisuje oblasti jednoho platna. `drag_threshold` = o kolik bodu se musi mys pohnout, nez
    // zacne tah (zaporne = vychozi prah). Vlakno: GUI. Chybu nehlasi.
    virtual Pointer pointer(Box b, const char* id, float drag_threshold = -1.f) = 0;
    // Klepnuti (leve tlacitko, bez tahu) do oblasti. Vlakno: GUI. Chybu nehlasi.
    virtual bool tapped(Box b, const char* id) = 0;
    // Leve tlacitko je dole a tah zacal v oblasti; `pos` = kde ukazatel prave je.
    // Vlakno: GUI. Chybu nehlasi.
    virtual bool dragged(Box b, const char* id, Vec& pos) = 0;
};

}  // namespace ithaca::view
