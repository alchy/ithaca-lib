// @component testkit
// @purpose   Platno pro testy (ProbeCanvas): nic nekresli, pocita volani, hlida konecna cisla a plochu, pise prepis.
// @depends   view
// @thread    gui
//
// ProbeCanvas implementuje cele view::Canvas bez okna. Pouziti:
//   * test shody pohledu modulu: `calls` > 0, `bad` == 0 (zadne NaN / nekonecno), `outside` == 0
//     (pohled se drzi sve plochy s rezervou na tloustku car a text);
//   * golden test: kazde volani se zapise jako radek textu (`ops`, pripadne do spolecneho prepisu
//     RecordingUi), davkova volani jen poctem prvku;
//   * skriptovany vstup: setPointer("id", pointer) - dalsi dotaz pointer/tapped/dragged s timto id
//     vrati zadany stav.
#pragma once

#include <ithaca/testkit/transcript.h>
#include <ithaca/view/canvas.h>

#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ithaca::testkit {

class ProbeCanvas : public view::Canvas {
public:
    // Platno s plochou `area`. Vlakno: GUI (test). Chybu nehlasi.
    explicit ProbeCanvas(view::Box area = {0.f, 0.f, 640.f, 360.f}) : area_(area) {}

    int calls = 0;                    // kolik prvku pohled nakreslil
    int bad = 0;                      // nekonecna cisla nebo chybejici text
    int outside = 0;                  // body daleko mimo plochu
    int clip_depth = 0;               // pushClip bez popClip (na konci ma byt 0)
    std::vector<std::string> ops;     // prepis volani (kdyz neni nastaven spolecny prepis)

    // Zmeni plochu platna. Vlakno: GUI (test). Chybu nehlasi.
    void setArea(view::Box area) { area_ = area; }
    // Nastavi cas, ktery platno hlasi (vychozi 1.25 s - pevny, aby byl prepis stabilni).
    // Vlakno: GUI (test). Chybu nehlasi.
    void setTime(double time) { time_ = time; }
    // Presmeruje prepis do spolecneho seznamu (RecordingUi) s odsazenim `prefix`.
    // Vlakno: GUI (test). Chybu nehlasi.
    void setSink(std::vector<std::string>* sink, std::string prefix) {
        sink_ = sink;
        prefix_ = std::move(prefix);
    }
    // Vynuluje pocitadla, prepis i skriptovany vstup (zacatek noveho snimku).
    // Vlakno: GUI (test). Chybu nehlasi.
    void reset() {
        calls = bad = outside = clip_depth = 0;
        ops.clear();
        pointers_.clear();
        tap_ids_.clear();
        queried_.clear();
    }
    // Skriptovany vstup: dalsi dotaz na oblast `id` vrati tento stav ukazatele.
    // Vlakno: GUI (test). Chybu nehlasi.
    void setPointer(const std::string& id, const view::Pointer& pointer) { pointers_[id] = pointer; }
    // Skriptovane klepnuti levym tlacitkem doprostred oblasti (pozice se doplni pri dotazu).
    // Vlakno: GUI (test). Chybu nehlasi.
    void tap(const std::string& id) {
        view::Pointer pointer;
        pointer.hovered = pointer.clicked = pointer.released = true;
        tap_ids_.insert(id);
        pointers_[id] = pointer;
    }
    // true = pohled se v tomto snimku zeptal na oblast `id` (overeni, ze skript trefil).
    // Vlakno: GUI (test). Chybu nehlasi.
    bool wasQueried(const std::string& id) const { return queried_.count(id) != 0; }

    // -- view::Canvas ---------------------------------------------------------------------------
    // Vychozi hodnoty parametru se opakuji podle view/canvas.h, aby sly metody volat i primo na
    // ProbeCanvas (vychozi hodnoty se v C++ berou ze statickeho typu, ne z rozhrani).
    view::Box area() const override { return area_; }
    double time() const override { return time_; }

    void line(view::Vec a, view::Vec b, view::Paint p, float width = 1.f) override {
        point(a); point(b); finite(width);
        op("line " + vecText(a) + " " + vecText(b) + " " + paintText(p) + " w=" + num(width));
    }
    void polyline(const view::Vec* pts, int n, view::Paint p, float width = 1.f, bool closed = false) override {
        for (int i = 0; i < n; ++i) point(pts[i]);
        op("polyline n=" + std::to_string(n) + " " + paintText(p) + " w=" + num(width) + (closed ? " closed" : ""));
    }
    void fill(const view::Vec* pts, int n, view::Paint p) override {
        for (int i = 0; i < n; ++i) point(pts[i]);
        op("fill n=" + std::to_string(n) + " " + paintText(p));
    }
    void rect(view::Box b, view::Paint p, float radius = 0.f, uint8_t corners = view::CornersAll) override {
        box(b); finite(radius);
        op("rect " + boxText(b) + " " + paintText(p) + roundText(radius, corners));
    }
    void frame(view::Box b, view::Paint p, float radius = 0.f, float width = 1.f, uint8_t corners = view::CornersAll) override {
        box(b); finite(radius); finite(width);
        op("frame " + boxText(b) + " " + paintText(p) + roundText(radius, corners) + " w=" + num(width));
    }
    void disc(view::Vec center, float radius, view::Paint p) override {
        point(center); finite(radius);
        op("disc " + vecText(center) + " r=" + num(radius) + " " + paintText(p));
    }
    void circle(view::Vec center, float radius, view::Paint p, float width = 1.f) override {
        point(center); finite(radius); finite(width);
        op("circle " + vecText(center) + " r=" + num(radius) + " " + paintText(p) + " w=" + num(width));
    }
    void triangle(view::Vec a, view::Vec b, view::Vec c, view::Paint p) override {
        point(a); point(b); point(c);
        op("triangle " + vecText(a) + " " + vecText(b) + " " + vecText(c) + " " + paintText(p));
    }
    void bezier(view::Vec a, view::Vec control, view::Vec b, view::Paint p, float width = 1.f) override {
        point(a); point(control); point(b); finite(width);
        op("bezier " + vecText(a) + " " + vecText(control) + " " + vecText(b) + " " + paintText(p) + " w=" + num(width));
    }
    void bezierCubic(view::Vec a, view::Vec c1, view::Vec c2, view::Vec b, view::Paint p, float width = 1.f) override {
        point(a); point(c1); point(c2); point(b); finite(width);
        op("bezierCubic " + vecText(a) + " " + vecText(c1) + " " + vecText(c2) + " " + vecText(b) + " " + paintText(p) +
           " w=" + num(width));
    }
    void arc(view::Vec center, float radius, float a0, float a1, view::Paint p, float width = 1.f) override {
        point(center); finite(radius); finite(a0); finite(a1); finite(width);
        op("arc " + vecText(center) + " r=" + num(radius) + " " + num(a0) + ".." + num(a1) + " " + paintText(p) + " w=" + num(width));
    }
    void gradient(view::Box b, view::Paint tl, view::Paint tr, view::Paint br, view::Paint bl) override {
        box(b);
        op("gradient " + boxText(b) + " " + paintText(tl) + " " + paintText(tr) + " " + paintText(br) + " " + paintText(bl));
    }
    void lines(const view::Vec* points, int segment_count, view::Paint p, float width = 1.f) override {
        for (int i = 0; i < segment_count * 2; ++i) point(points[i]);
        finite(width);
        op("lines segments=" + std::to_string(segment_count) + " " + paintText(p) + " w=" + num(width));
    }
    void mesh(const view::Vec* points, const view::Rgba* colors, int point_count, const uint32_t* triangles,
              int triangle_count) override {
        for (int i = 0; i < point_count; ++i) {
            point(points[i]);
            finite(colors[i].r); finite(colors[i].g); finite(colors[i].b); finite(colors[i].a);
        }
        // Index mimo rozsah je chyba volajiciho - test ji uvidi jako `bad`.
        for (int i = 0; i < triangle_count * 3; ++i) {
            if (triangles[i] >= static_cast<uint32_t>(point_count)) ++bad;
        }
        op("mesh points=" + std::to_string(point_count) + " triangles=" + std::to_string(triangle_count));
    }
    void image(view::ImageId image, view::Box dst, view::Box src_uv = {0.f, 0.f, 1.f, 1.f}, float alpha = 1.f,
               float radius = 0.f) override {
        box(dst); finite(alpha); finite(radius);
        std::string text = "image #" + std::to_string(image.value) + " " + boxText(dst);
        if (src_uv.x != 0.f || src_uv.y != 0.f || src_uv.w != 1.f || src_uv.h != 1.f) text += " uv=" + boxText(src_uv);
        if (alpha != 1.f) text += " alpha=" + num(alpha);
        if (radius != 0.f) text += " r=" + num(radius);
        op(text);
    }
    void imageTiled(view::ImageId image, view::Box dst, float tile_px, float alpha = 1.f, float radius = 0.f) override {
        box(dst); finite(tile_px); finite(alpha); finite(radius);
        op("imageTiled #" + std::to_string(image.value) + " " + boxText(dst) + " tile=" + num(tile_px) + " alpha=" + num(alpha));
    }
    void pushClip(view::Box b) override {
        ++clip_depth;
        note("pushClip " + boxText(b));
    }
    void popClip() override {
        if (clip_depth <= 0) ++bad;   // popClip bez pushClip
        else --clip_depth;
        note("popClip");
    }
    void setLayer(view::CanvasLayer layer) override { note(layer == view::CanvasLayer::Back ? "layer Back" : "layer Front"); }
    void glow(view::Box b, view::Paint p, float radius, float strength = 1.f) override {
        box(b); finite(radius); finite(strength);
        op("glow " + boxText(b) + " " + paintText(p) + " r=" + num(radius) + " strength=" + num(strength));
    }
    void shadow(view::Box b, float radius) override {
        box(b); finite(radius);
        op("shadow " + boxText(b) + " r=" + num(radius));
    }
    void grain(view::Box b, float radius, float strength) override {
        box(b); finite(radius); finite(strength);
        op("grain " + boxText(b) + " r=" + num(radius) + " strength=" + num(strength));
    }
    void paper(view::Box b, float alpha, float drift) override {
        box(b); finite(alpha); finite(drift);
        op("paper " + boxText(b) + " alpha=" + num(alpha));
    }
    void text(view::Vec at, const char* s, view::Paint p, view::FontSpec f = view::Font::Label,
              view::Align a = view::Align::Left) override {
        point(at);
        if (!s) ++bad;
        op("text " + vecText(at) + " " + quote(s) + " " + paintText(p) + " " + fontText(f) + alignText(a));
    }
    float textWidth(const char* s, view::FontSpec f = view::Font::Label) const override { return fakeTextWidth(s, f); }
    float lineHeight(view::FontSpec f = view::Font::Label) const override { return fakeLineHeight(f); }
    void label(view::Vec at, const char* s, view::Align a = view::Align::Left) override {
        point(at);
        if (!s) ++bad;
        op("label " + vecText(at) + " " + quote(s) + alignText(a));
    }
    view::Box plotFrame(view::Box b, int cols, int rows) override {
        box(b);
        op("plotFrame " + boxText(b) + " grid=" + std::to_string(cols) + "x" + std::to_string(rows));
        return inner(b, plotRadius());
    }
    void plotCurve(view::Box plot, const float* values, int count, view::Paint line_paint, view::Paint fill_paint,
                   bool filled) override {
        box(plot);
        for (int i = 0; i < count; ++i) finite(values[i]);
        op("plotCurve " + boxText(plot) + " n=" + std::to_string(count) + " " + paintText(line_paint) +
           (filled ? " fill=" + paintText(fill_paint) : std::string()));
    }

    view::Pointer pointer(view::Box b, const char* id, float /*drag_threshold*/ = -1.f) override {
        const std::string key = id ? id : "";
        queried_.insert(key);
        const auto it = pointers_.find(key);
        if (it == pointers_.end()) return {};
        view::Pointer pointer = it->second;
        if (tap_ids_.count(key)) pointer.pos = b.center();
        return pointer;
    }
    bool tapped(view::Box b, const char* id) override {
        const view::Pointer state = pointer(b, id, -1.f);
        return state.clicked && state.button == view::MouseLeft;
    }
    bool dragged(view::Box b, const char* id, view::Vec& pos) override {
        const view::Pointer state = pointer(b, id, -1.f);
        if (!(state.down || state.dragging) || state.button != view::MouseLeft) return false;
        pos = state.pos;
        return true;
    }

private:
    // Zapocita nakresleny prvek a zapise ho do prepisu.
    void op(const std::string& text) {
        ++calls;
        note(text);
    }
    // Zapise radek do prepisu bez zapocitani (orez, vrstva).
    void note(const std::string& text) {
        if (sink_) sink_->push_back(prefix_ + text);
        else ops.push_back(text);
    }
    void finite(float value) {
        if (!std::isfinite(value)) ++bad;
    }
    void point(view::Vec v) {
        if (!std::isfinite(v.x) || !std::isfinite(v.y)) { ++bad; return; }
        const float margin = 24.f;
        if (v.x < area_.x - margin || v.x > area_.right() + margin || v.y < area_.y - margin || v.y > area_.bottom() + margin) ++outside;
    }
    void box(view::Box b) {
        point({b.x, b.y});
        point({b.right(), b.bottom()});
    }
    static std::string roundText(float radius, uint8_t corners) {
        if (radius == 0.f) return {};
        std::string text = " r=" + num(radius);
        if (corners != view::CornersAll) text += " corners=" + std::to_string(static_cast<int>(corners));
        return text;
    }
    static std::string alignText(view::Align a) {
        if (a == view::Align::Center) return " center";
        if (a == view::Align::Right) return " right";
        return {};
    }

    view::Box area_;
    double time_ = 1.25;
    std::vector<std::string>* sink_ = nullptr;
    std::string prefix_;
    std::map<std::string, view::Pointer> pointers_;
    std::set<std::string> tap_ids_;
    std::set<std::string> queried_;
};

}  // namespace ithaca::testkit
