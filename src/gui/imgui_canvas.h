// @component gui
// @purpose   Vnitrni cast implementace view::Canvas nad ImGui a stav sdileny mezi Ui a platny (vstup, obrazky, hlaseni neimplementovanych funkci).
// @depends   view, render_api
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui (smi vkladat imgui.h).
#pragma once

#include <ithaca/gui/images.h>
#include <ithaca/render/renderer.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/input.h>

#include <imgui.h>

#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace ithaca::gui {

// Stav jedne oblasti ukazatele mezi snimky (ktere tlacitko drzi, kde tah zacal).
struct PointerState {
    int       button = view::MouseLeft;
    view::Vec start;
    bool      dragging = false;
};

// Stav sdileny implementaci Ui a vsemi platny jednoho okna.
struct UiShared {
    ImageStore*         images = nullptr;          // smi byt nullptr (pak se obrazky nekresli)
    render::IRenderer*  renderer = nullptr;
    view::FrameInfo     frame;
    view::Input         input;
    std::unordered_map<ImGuiID, PointerState> pointers;
    std::set<std::string> reported;                // jmena neimplementovanych funkci, ktera uz jsou v logu

    // Ohlasi neimplementovanou funkci: JEDNOU za beh radek do logu a v kazdem snimku zastupny
    // text v miste `where` (prazdny obdelnik = v miste toku). Vlakno: GUI. Chybu nehlasi.
    void notImplemented(const char* function, view::Box where = {});
    // Jen radek do logu (jednou za beh) pro neimplementovanou VOLBU jinak hotove funkce.
    // Vlakno: GUI. Chybu nehlasi.
    void reportOnce(const char* what);
    // Cislo textury pro ImGui, 0 = obrazek neexistuje. Vlakno: GUI. Chybu nehlasi.
    ImTextureID textureOf(view::ImageId image) const;
};

// Plny stav ukazatele v obdelniku `box` (neviditelna oblast v aktualnim okne ImGui).
// Spolecne pro Ui::pointer a Canvas::pointer. Vlakno: GUI. Chybu nehlasi (prazdny obdelnik
// vraci prazdny stav).
view::Pointer pointerArea(UiShared& shared, const char* id, view::Box box, float drag_threshold);

class ImGuiCanvas final : public view::Canvas {
public:
    // Pripravi platno pro tento snimek. Vlakno: GUI. Chybu nehlasi.
    void begin(UiShared* shared, ImDrawList* draw_list, view::Box area, const char* id);
    // Uzavre rozdelene vrstvy (Back / Front) do kresliciho seznamu. Vola Ui pred dalsim platnem,
    // pri konci kontejneru a na konci snimku. Vlakno: GUI. Chybu nehlasi.
    void finish();

    view::Box area() const override { return area_; }
    double time() const override { return shared_->frame.time; }
    float scale() const override { return 1.f; }

    void line(view::Vec a, view::Vec b, view::Paint p, float width) override;
    void polyline(const view::Vec* pts, int n, view::Paint p, float width, bool closed) override;
    void fill(const view::Vec* pts, int n, view::Paint p) override;
    void rect(view::Box b, view::Paint p, float radius, uint8_t corners) override;
    void frame(view::Box b, view::Paint p, float radius, float width, uint8_t corners) override;
    void disc(view::Vec center, float radius, view::Paint p) override;
    void circle(view::Vec center, float radius, view::Paint p, float width) override;
    void triangle(view::Vec a, view::Vec b, view::Vec c, view::Paint p) override;
    void bezier(view::Vec a, view::Vec control, view::Vec b, view::Paint p, float width) override;
    void bezierCubic(view::Vec a, view::Vec c1, view::Vec c2, view::Vec b, view::Paint p, float width) override;
    void arc(view::Vec center, float radius, float a0, float a1, view::Paint p, float width) override;
    void gradient(view::Box b, view::Paint top_left, view::Paint top_right, view::Paint bottom_right, view::Paint bottom_left) override;
    void lines(const view::Vec* points, int segment_count, view::Paint p, float width) override;
    void mesh(const view::Vec* points, const view::Rgba* colors, int point_count, const uint32_t* triangles, int triangle_count) override;
    void image(view::ImageId image, view::Box dst, view::Box src_uv, float alpha, float radius) override;
    void imageTiled(view::ImageId image, view::Box dst, float tile_px, float alpha, float radius) override;
    void pushClip(view::Box b) override;
    void popClip() override;
    void setLayer(view::CanvasLayer layer) override;
    void glow(view::Box b, view::Paint p, float radius, float strength) override;
    void shadow(view::Box b, float radius) override;
    void grain(view::Box b, float radius, float strength) override;
    void paper(view::Box b, float alpha, float drift) override;
    void text(view::Vec at, const char* s, view::Paint p, view::FontSpec f, view::Align a) override;
    float textWidth(const char* s, view::FontSpec f) const override;
    float lineHeight(view::FontSpec f) const override;
    void textFit(view::Vec at, const char* s, float max_w, view::Paint p, view::FontSpec f, view::Align a) override;
    void label(view::Vec at, const char* s, view::Align a) override;
    view::Box plotFrame(view::Box b, int cols, int rows) override;
    float plotRadius() const override;
    void plotCurve(view::Box plot, const float* values, int count, view::Paint line_paint, view::Paint fill_paint, bool filled) override;
    view::Pointer pointer(view::Box b, const char* id, float drag_threshold) override;
    bool tapped(view::Box b, const char* id) override;
    bool dragged(view::Box b, const char* id, view::Vec& pos) override;

private:
    UiShared*          shared_ = nullptr;
    ImDrawList*        draw_list_ = nullptr;
    view::Box          area_;
    std::string        id_;
    ImDrawListSplitter splitter_;
    bool               split_ = false;
    int                clip_depth_ = 0;
    std::vector<ImVec2> scratch_;
};

}  // namespace ithaca::gui
