// @component view3d_core-tests
// @purpose   Test rozmisteni popisku (layoutLabels): shluk bodu - zadne dva viditelne popisky se neprekryvaji, zadny nezakryva bod, priorita a vynucene popisky, okraj oblasti.
// @depends   view3d_core, view
// @thread    any
#include <doctest.h>

#include <ithaca/view3d/labels.h>

#include <vector>

using namespace ithaca;
using view3d::LabelPlacement;
using view3d::LabelRequest;

namespace {

bool overlap(const view::Box& a, const view::Box& b) {
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

// Shluk `n` bodu v ctverci 12 x 12 bodu kolem (200, 150) (jako koutky ust a oci na hlave).
std::vector<LabelRequest> cluster(int n) {
    std::vector<LabelRequest> out;
    for (int i = 0; i < n; ++i) {
        LabelRequest r;
        r.anchor = {200.f + static_cast<float>(i % 4) * 4.f, 150.f + static_cast<float>(i / 4) * 4.f};
        r.size = {64.f, 14.f};
        r.point_radius = 4.f;
        out.push_back(r);
    }
    return out;
}

}  // namespace

TEST_CASE("labels: shluk 12 bodu - viditelne popisky se neprekryvaji a nezakryvaji body") {
    const view::Box area{0.f, 0.f, 400.f, 300.f};
    std::vector<LabelRequest> labels = cluster(12);
    std::vector<LabelPlacement> places(labels.size());
    view3d::layoutLabels(labels.data(), labels.size(), area, places.data());
    int visible = 0;
    for (size_t i = 0; i < places.size(); ++i) {
        if (!places[i].visible) continue;
        ++visible;
        const view::Box& box = places[i].box;
        CHECK(box.x >= area.x);
        CHECK(box.right() <= area.right());
        for (size_t k = 0; k < places.size(); ++k) {
            if (k != i && places[k].visible) CHECK_FALSE(overlap(box, places[k].box));
            CHECK_FALSE(view3d::detail::coversDisc(box, labels[k].anchor, labels[k].point_radius));
        }
    }
    // Ve shluku se vejde jen cast: aspon 4 popisky (8 smeru x 2 kruhy), ale ne vsech 12.
    CHECK(visible >= 4);
    CHECK(visible < 12);
}

TEST_CASE("labels: priorita vyhraje misto, vynuceny popisek se ukaze vzdy, popisek se drzi v oblasti") {
    std::vector<LabelRequest> labels = cluster(12);
    labels[11].priority = 2;                         // bod pod mysi
    std::vector<LabelPlacement> places(labels.size());
    view3d::layoutLabels(labels.data(), labels.size(), {0.f, 0.f, 400.f, 300.f}, places.data());
    CHECK(places[11].visible);
    CHECK_FALSE(places[11].far);                     // prvni dostane misto tesne u bodu

    // Bod u prave hrany: popisek se presune doleva (vpravo se nevejde).
    LabelRequest edge;
    edge.anchor = {395.f, 150.f};
    edge.size = {60.f, 14.f};
    LabelPlacement place;
    view3d::layoutLabels(&edge, 1, {0.f, 0.f, 400.f, 300.f}, &place);
    REQUIRE(place.visible);
    CHECK(place.box.right() <= 400.f);
    CHECK(place.box.right() < edge.anchor.x);

    // Oblast mensi nez popisek: bez force nic, s force vpravo od bodu.
    view3d::layoutLabels(&edge, 1, {380.f, 140.f, 20.f, 20.f}, &place);
    CHECK_FALSE(place.visible);
    edge.force = true;
    view3d::layoutLabels(&edge, 1, {380.f, 140.f, 20.f, 20.f}, &place);
    CHECK(place.visible);

    // Prazdny vstup nic nedela.
    view3d::layoutLabels(nullptr, 0, {}, nullptr);
}
