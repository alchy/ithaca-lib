// @component view3d_core
// @purpose   Rozmisteni popisku bodu v obraze: odsunuti od bodu tak, aby se popisky neprekryvaly a nezakryvaly body; co se nevejde, zustane skryte (ukaze se pri najeti).
// @depends   view
// @thread    any
//
// Cista funkce bez okna (testuje se i bez GUI). Pouziva ji view3d::Viewport pro popisky znacek,
// smi ji pouzit i aplikace pro vlastni 2D prekryvy. Souradnice jsou v logickych bodech okna.
//
// Postup (hladovy, deterministicky): popisky se berou podle priority (vyssi driv, pri shode podle
// poradi), kazdy zkusi kandidatni polohy kolem sveho bodu - vpravo, vlevo, sikmo nahoru a dolu,
// nad, pod - nejdriv tesne u bodu, pak dal (`far_ring`). Prvni poloha, ktera lezi cela v oblasti,
// neprekryva uz umistene popisky a nezakryva zadny bod, vyhraje. Kdyz zadna nevyhovuje, popisek
// zustane skryty (visible = false) - Viewport ho pak ukaze jen pri najeti mysi na bod.
#pragma once

#include <ithaca/view/geometry.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace ithaca::view3d {

// Jeden popisek k rozmisteni.
struct LabelRequest {
    view::Vec anchor;                 // poloha bodu v obraze
    view::Vec size;                   // sirka a vyska popisku
    float     point_radius = 5.f;     // polomer bodu (popisek ho nesmi zakryt)
    int       priority = 0;           // vyssi = umisti se driv (najeti, vyber)
    bool      force = false;          // true = ukazat vzdy (kdyz nic nevyhovuje, vpravo od bodu)
};

// Vysledek pro jeden popisek.
struct LabelPlacement {
    view::Box box;                    // kam popisek patri (plati jen pri visible)
    bool      visible = false;
    bool      far = false;            // popisek je odsunuty dal od bodu (vyplati se spojnice)
};

// Volby rozmisteni.
struct LabelLayoutOptions {
    float gap = 3.f;                  // mezera mezi okrajem bodu a popiskem
    float far_ring = 18.f;            // o kolik dal lezi druhy kruh kandidatu
    float margin = 1.f;               // minimalni mezera mezi popisky
};

namespace detail {

inline bool overlaps(const view::Box& a, const view::Box& b, float margin) {
    return a.x < b.right() + margin && b.x < a.right() + margin && a.y < b.bottom() + margin && b.y < a.bottom() + margin;
}

inline bool inside(const view::Box& inner, const view::Box& outer) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.right() <= outer.right() && inner.bottom() <= outer.bottom();
}

// Zakryva obdelnik kruh (stred, polomer)?
inline bool coversDisc(const view::Box& box, view::Vec center, float radius) {
    const float nx = std::clamp(center.x, box.x, box.right());
    const float ny = std::clamp(center.y, box.y, box.bottom());
    const float dx = center.x - nx;
    const float dy = center.y - ny;
    return dx * dx + dy * dy < radius * radius;
}

}  // namespace detail

// Rozmisti `count` popisku v oblasti `area`; `out` musi mit misto pro `count` prvku.
// Vlakno: libovolne. Chybu nehlasi (nullptr nebo count == 0 = nic).
inline void layoutLabels(const LabelRequest* labels, size_t count, view::Box area, LabelPlacement* out,
                         const LabelLayoutOptions& options = {}) {
    if (labels == nullptr || out == nullptr || count == 0) return;
    std::vector<size_t> order(count);
    for (size_t i = 0; i < count; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return labels[a].priority > labels[b].priority; });
    std::vector<view::Box> placed;
    placed.reserve(count);

    for (const size_t index : order) {
        const LabelRequest& label = labels[index];
        LabelPlacement& result = out[index];
        result = LabelPlacement{};
        const float w = label.size.x;
        const float h = label.size.y;
        bool found = false;
        for (int ring = 0; ring < 2 && !found; ++ring) {
            const float d = label.point_radius + options.gap + (ring == 1 ? options.far_ring : 0.f);
            const float ax = label.anchor.x;
            const float ay = label.anchor.y;
            // Poradi kandidatu: vpravo, vlevo, vpravo nahore, vpravo dole, vlevo nahore, vlevo dole, nad, pod.
            const view::Box candidates[8] = {
                {ax + d, ay - h * 0.5f, w, h},
                {ax - d - w, ay - h * 0.5f, w, h},
                {ax + d * 0.7f, ay - d * 0.7f - h, w, h},
                {ax + d * 0.7f, ay + d * 0.7f, w, h},
                {ax - d * 0.7f - w, ay - d * 0.7f - h, w, h},
                {ax - d * 0.7f - w, ay + d * 0.7f, w, h},
                {ax - w * 0.5f, ay - d - h, w, h},
                {ax - w * 0.5f, ay + d, w, h},
            };
            for (const view::Box& box : candidates) {
                if (!detail::inside(box, area)) continue;
                bool free = true;
                for (const view::Box& other : placed) {
                    if (detail::overlaps(box, other, options.margin)) {
                        free = false;
                        break;
                    }
                }
                for (size_t k = 0; free && k < count; ++k) {
                    if (detail::coversDisc(box, labels[k].anchor, labels[k].point_radius)) free = false;
                }
                if (!free) continue;
                result.box = box;
                result.visible = true;
                result.far = ring == 1;
                found = true;
                break;
            }
        }
        if (!found && label.force) {
            result.box = {label.anchor.x + label.point_radius + options.gap, label.anchor.y - h * 0.5f, w, h};
            result.visible = true;
        }
        if (result.visible) placed.push_back(result.box);
    }
}

}  // namespace ithaca::view3d
