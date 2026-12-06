// @component view
// @purpose   Mrizka GUI jako cista geometrie: stopy px/fr, Layout, ukrajovani pasu, Flow, pojmenovane oblasti.
// @depends   -
// @thread    any
//
// Stranka popise plochu sloupci a radky, mrizka vrati obdelniky bunek a do nich se skladaji widgety.
// Zadne kresleni, zadne okno - jde testovat samostatne.
//
//   using namespace ithaca::view::grid;
//   Layout page(ui.area(), Layout::equal(12), {px(40), fr(1), px(74)}, 12.f);
//   Box title = page.cell(0, 0, 12);          // sloupec, radek, pres kolik sloupcu
//   Box left  = page.cell(0, 1, 8);
//   Box right = page.cell(8, 1, 4);
//   Layout inner(right, Layout::equal(2), {fr(1), fr(1)}, 8.f);   // vnorena mrizka
//
// Stopy (sloupce i radky):
//   px(v)        pevny rozmer
//   fr(w, min)   podil zbyvajiciho mista podle vahy w (min = spodni mez)
// Jine rozliseni okna = jina sada stop, ne vetveni ve strance.
#pragma once

#include <ithaca/view/geometry.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace ithaca::view::grid {

// Jedna stopa mrizky (sloupec nebo radek).
struct Track {
    enum Kind { Px, Fr };
    Kind  kind = Fr;
    float value = 1.f;     // Px: rozmer; Fr: vaha
    float min = 0.f;       // Fr: spodni mez rozmeru
};

// Pevna stopa o rozmeru `v` (zaporne = 0). Vlakno: libovolne. Chybu nehlasi.
inline Track px(float v) { return {Track::Px, v < 0.f ? 0.f : v, 0.f}; }
// Podilova stopa s vahou a spodni mezi (vaha <= 0 se bere jako 1). Vlakno: libovolne. Chybu nehlasi.
inline Track fr(float weight = 1.f, float min = 0.f) { return {Track::Fr, weight <= 0.f ? 1.f : weight, min}; }

// Usek na ose: zacatek a konec.
struct Span {
    float lo = 0.f;
    float hi = 0.f;
};

// Rozlozi delku `total` od `origin` na stopy s mezerou `gap`. Pevne stopy dostanou svuj rozmer,
// zbytek se deli mezi fr podle vah (ne pod min). Kdyz se pevne stopy nevejdou, fr dostanou sve min
// a `overflow` rekne, o kolik obsah pretekl.
// Vlakno: libovolne (alokuje vysledek, ne RT). Chybu nehlasi.
inline std::vector<Span> resolve(float origin, float total, const std::vector<Track>& tracks, float gap,
                                 float* overflow = nullptr) {
    std::vector<Span> out(tracks.size());
    if (tracks.empty()) {
        if (overflow) *overflow = 0.f;
        return out;
    }
    const float gaps = gap * static_cast<float>(tracks.size() - 1);
    float fixed = 0.f;
    float weight = 0.f;
    for (const Track& track : tracks) {
        if (track.kind == Track::Px) fixed += track.value;
        else weight += track.value;
    }
    std::vector<float> size(tracks.size(), 0.f);
    float free_space = total - gaps - fixed;
    // Fr stopy: nejdriv ty, kterym podil nestaci na min (dostanou min a z deleni vypadnou),
    // zbytek se deli znovu - opakovat, dokud se nic nezmeni.
    std::vector<bool> pinned(tracks.size(), false);
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < tracks.size(); ++i) {
            const Track& track = tracks[i];
            if (track.kind != Track::Fr || pinned[i]) continue;
            const float share = weight > 0.f ? (std::max)(free_space, 0.f) * track.value / weight : 0.f;
            if (share < track.min) {
                pinned[i] = true;
                size[i] = track.min;
                free_space -= track.min;
                weight -= track.value;
                changed = true;
            }
        }
    }
    for (size_t i = 0; i < tracks.size(); ++i) {
        const Track& track = tracks[i];
        if (track.kind == Track::Px) size[i] = track.value;
        else if (!pinned[i]) size[i] = weight > 0.f ? (std::max)(free_space, 0.f) * track.value / weight : 0.f;
    }
    float pos = origin;
    float used = gaps;
    for (size_t i = 0; i < tracks.size(); ++i) {
        out[i] = {pos, pos + size[i]};
        pos += size[i] + gap;
        used += size[i];
    }
    if (overflow) *overflow = (std::max)(0.f, used - total);
    return out;
}

// Mrizka nad plochou: sloupce x radky, bunky vraci jako Box.
class Layout {
public:
    // Mrizka s ruznou mezerou mezi sloupci a mezi radky. Vlakno: libovolne. Chybu nehlasi.
    Layout(const Box& area, std::vector<Track> cols, std::vector<Track> rows, float col_gap, float row_gap)
        : area_(area) {
        cols_ = resolve(area.x, area.w, cols, col_gap, &over_x_);
        rows_ = resolve(area.y, area.h, rows, row_gap, &over_y_);
    }
    // Mrizka se stejnou mezerou v obou smerech. Vlakno: libovolne. Chybu nehlasi.
    Layout(const Box& area, std::vector<Track> cols, std::vector<Track> rows, float gap)
        : Layout(area, std::move(cols), std::move(rows), gap, gap) {}

    // n stejne sirokych sloupcu nebo radku. Vlakno: libovolne. Chybu nehlasi (n < 0 = zadne).
    static std::vector<Track> equal(int n) { return std::vector<Track>(static_cast<size_t>(n < 0 ? 0 : n), fr(1.f)); }

    // Pocet sloupcu. Vlakno: libovolne. Chybu nehlasi.
    int cols() const { return static_cast<int>(cols_.size()); }
    // Pocet radku. Vlakno: libovolne. Chybu nehlasi.
    int rows() const { return static_cast<int>(rows_.size()); }
    // Plocha mrizky. Vlakno: libovolne. Chybu nehlasi.
    const Box& area() const { return area_; }

    // Bunka (col, row) pres colspan x rowspan stop vcetne mezer mezi nimi. Rozsah mimo mrizku se
    // orizne; prazdny rozsah = prazdny Box. Vlakno: libovolne. Chybu nehlasi.
    Box cell(int col, int row, int colspan = 1, int rowspan = 1) const {
        const Span x = span(cols_, col, colspan);
        const Span y = span(rows_, row, rowspan);
        return Box::fromCorners(x.lo, y.lo, x.hi, y.hi);
    }
    // Cely radek (pres vsechny sloupce). Vlakno: libovolne. Chybu nehlasi.
    Box row(int r, int rowspan = 1) const { return cell(0, r, cols(), rowspan); }
    // Cely sloupec (pres vsechny radky). Vlakno: libovolne. Chybu nehlasi.
    Box col(int c, int colspan = 1) const { return cell(c, 0, colspan, rows()); }

    // O kolik se obsah nevesel na sirku (pevne stopy + min > plocha); 0 = vesel se.
    // Vlakno: libovolne. Chybu nehlasi.
    float overflowX() const { return over_x_; }
    // O kolik se obsah nevesel na vysku. Vlakno: libovolne. Chybu nehlasi.
    float overflowY() const { return over_y_; }

private:
    static Span span(const std::vector<Span>& tracks, int first, int count) {
        const int n = static_cast<int>(tracks.size());
        const int a = (std::max)(first, 0);
        const int b = (std::min)(first + count, n);
        if (n == 0 || a >= b) return {};
        return {tracks[static_cast<size_t>(a)].lo, tracks[static_cast<size_t>(b) - 1].hi};
    }

    Box area_;
    std::vector<Span> cols_;
    std::vector<Span> rows_;
    float over_x_ = 0.f;
    float over_y_ = 0.f;
};

// -- postupne ukrajovani plochy (pasy: hlavicka, paticka, postranni sloupec) --

// Ukroji pas vysky `h` shora; `rest` se zmensi o pas a mezeru. Vlakno: libovolne. Chybu nehlasi.
inline Box takeTop(Box& rest, float h, float gap = 0.f) {
    h = (std::min)(h, rest.h);
    const Box out{rest.x, rest.y, rest.w, h};
    const float cut = (std::min)(rest.h, h + gap);
    rest.y += cut;
    rest.h -= cut;
    return out;
}
// Ukroji pas vysky `h` zdola. Vlakno: libovolne. Chybu nehlasi.
inline Box takeBottom(Box& rest, float h, float gap = 0.f) {
    h = (std::min)(h, rest.h);
    const Box out{rest.x, rest.bottom() - h, rest.w, h};
    rest.h -= (std::min)(rest.h, h + gap);
    return out;
}
// Ukroji pas sirky `w` zleva. Vlakno: libovolne. Chybu nehlasi.
inline Box takeLeft(Box& rest, float w, float gap = 0.f) {
    w = (std::min)(w, rest.w);
    const Box out{rest.x, rest.y, w, rest.h};
    const float cut = (std::min)(rest.w, w + gap);
    rest.x += cut;
    rest.w -= cut;
    return out;
}
// Ukroji pas sirky `w` zprava. Vlakno: libovolne. Chybu nehlasi.
inline Box takeRight(Box& rest, float w, float gap = 0.f) {
    w = (std::min)(w, rest.w);
    const Box out{rest.right() - w, rest.y, w, rest.h};
    rest.w -= (std::min)(rest.w, w + gap);
    return out;
}

// Rozmisteni n stejnych polozek do radku se zalamovanim (chipy, dlazdice).
struct Flow {
    Box   area;
    float cell_w = 0.f;
    float cell_h = 0.f;
    float gap = 0.f;

    // Kolik polozek se vejde na radek (nejmene 1). Vlakno: libovolne. Chybu nehlasi.
    int perRow() const {
        if (cell_w <= 0.f) return 1;
        const int n = static_cast<int>((area.w + gap) / (cell_w + gap));
        return n < 1 ? 1 : n;
    }
    // Obdelnik polozky `i`. Vlakno: libovolne. Chybu nehlasi.
    Box item(int i) const {
        const int per = perRow();
        const int c = i % per;
        const int r = i / per;
        return {area.x + static_cast<float>(c) * (cell_w + gap), area.y + static_cast<float>(r) * (cell_h + gap), cell_w,
                cell_h};
    }
    // Vyska n polozek vcetne mezer. Vlakno: libovolne. Chybu nehlasi.
    float height(int n) const {
        if (n <= 0) return 0.f;
        const int rows = (n + perRow() - 1) / perRow();
        return static_cast<float>(rows) * cell_h + static_cast<float>(rows - 1) * gap;
    }
};

// Pojmenovana oblast mrizky: bunka (col, row) pres colspan x rowspan.
struct NamedArea {
    std::string name;
    int col = 0;
    int row = 0;
    int colspan = 1;
    int rowspan = 1;
};

// Rozvrzeni jako DATA: stopy + pojmenovane oblasti. Stranka se pta jmenem ("left", "timeline"),
// uzivatel smi menit vahy stop (tahlo mezi panely) a aplikace popis ulozi do predvoleb.
// Nacitani a ukladani (JSON) patri aplikaci nebo vrstve gui; zde je jen geometrie.
struct NamedLayout {
    std::vector<Track>     columns;
    std::vector<Track>     rows;
    std::vector<NamedArea> areas;
    float                  gap = 0.f;

    // Obdelnik pojmenovane oblasti v plose `area`; prazdny Box, kdyz jmeno neexistuje.
    // Vlakno: libovolne. Chybu hlasi prazdnym obdelnikem.
    Box area(const Box& area_box, const std::string& name) const {
        for (const NamedArea& item : areas) {
            if (item.name == name) return Layout(area_box, columns, rows, gap).cell(item.col, item.row, item.colspan, item.rowspan);
        }
        return {};
    }
    // true = oblast s timto jmenem existuje. Vlakno: libovolne. Chybu nehlasi.
    bool has(const std::string& name) const {
        for (const NamedArea& item : areas) {
            if (item.name == name) return true;
        }
        return false;
    }
    // Presune `delta` bodu mezi dvema sousednimi sloupci (tahlo mezi sloupcem `index` a `index + 1`).
    // Pevne stopy meni rozmer, podilove vahu v pomeru k aktualni sirce; zadna stopa neklesne pod
    // `min_size`. Vraci false, kdyz index neplati nebo neni co presunout.
    // Vlakno: libovolne. Chybu hlasi navratovou hodnotou.
    bool dragColumn(const Box& area_box, int index, float delta, float min_size = 40.f) {
        return dragTrack(columns, area_box.x, area_box.w, index, delta, min_size);
    }
    // Totez pro radky (tahlo mezi radkem `index` a `index + 1`). Vlakno: libovolne.
    bool dragRow(const Box& area_box, int index, float delta, float min_size = 40.f) {
        return dragTrack(rows, area_box.y, area_box.h, index, delta, min_size);
    }

private:
    bool dragTrack(std::vector<Track>& tracks, float origin, float total, int index, float delta, float min_size) const {
        if (index < 0 || index + 1 >= static_cast<int>(tracks.size())) return false;
        const std::vector<Span> spans = resolve(origin, total, tracks, gap);
        const size_t a = static_cast<size_t>(index);
        const size_t b = a + 1;
        const float size_a = spans[a].hi - spans[a].lo;
        const float size_b = spans[b].hi - spans[b].lo;
        // Posun omezime tak, aby obe stopy zustaly aspon `min_size`.
        const float lo = (std::min)(0.f, min_size - size_a);
        const float hi = (std::max)(0.f, size_b - min_size);
        const float move = (std::clamp)(delta, lo, hi);
        if (move == 0.f) return false;
        setTrackSize(tracks[a], size_a, size_a + move);
        setTrackSize(tracks[b], size_b, size_b - move);
        return true;
    }
    static void setTrackSize(Track& track, float old_size, float new_size) {
        if (track.kind == Track::Px) {
            track.value = new_size;
        } else if (old_size > 0.f) {
            track.value *= new_size / old_size;   // vaha v pomeru k sirce: soucet vah dvou sousedu se zachova
        }
    }
};

}  // namespace ithaca::view::grid
