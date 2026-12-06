// @component view-tests
// @purpose   Test vstupu (klavesy, zkratky, KeypadEnter), stylu (Paint, FontSpec), typograficke rezervy a formatovani.
// @depends   view
#include <doctest.h>

#include <ithaca/view/format.h>
#include <ithaca/view/input.h>
#include <ithaca/view/spacing.h>
#include <ithaca/view/style.h>

#include <string>

using namespace ithaca::view;

namespace {

void press(Input& input, Key key) {
    input.key_pressed[static_cast<int>(key)] = true;
    input.key_down[static_cast<int>(key)] = true;
}

}  // namespace

TEST_CASE("input: stisk, drzeni, opakovani a pusteni klavesy") {
    Input input;
    CHECK_FALSE(input.keyPressed(Key::Enter));
    press(input, Key::KeypadEnter);
    CHECK(input.keyPressed(Key::KeypadEnter));        // Enter na numericke klavesnici je samostatna klavesa
    CHECK_FALSE(input.keyPressed(Key::Enter));
    CHECK(input.keyDown(Key::KeypadEnter));

    input.key_repeated[static_cast<int>(Key::Down)] = true;
    CHECK_FALSE(input.keyPressed(Key::Down));         // bez opakovani
    CHECK(input.keyPressed(Key::Down, true));         // s opakovanim

    input.key_released[static_cast<int>(Key::Space)] = true;
    CHECK(input.keyReleased(Key::Space));

    // Neplatne klavesy nikdy nepadaji.
    CHECK_FALSE(input.keyPressed(Key::None));
    CHECK_FALSE(input.keyPressed(Key::Count));
    CHECK_FALSE(input.keyDown(static_cast<Key>(60000)));
}

TEST_CASE("input: zkratka vyzaduje presne modifikatory a mlci pri psani textu") {
    Input input;
    press(input, Key::Z);
    input.mods = ModPrimary;
    CHECK(input.shortcut({Key::Z, ModPrimary}));
    CHECK_FALSE(input.shortcut({Key::Z, ModNone}));                   // jine modifikatory
    CHECK_FALSE(input.shortcut({Key::Z, ModPrimary | ModShift}));
    CHECK_FALSE(input.shortcut({Key::A, ModPrimary}));

    input.text_input_active = true;                                   // pise se do pole
    CHECK_FALSE(input.shortcut({Key::Z, ModPrimary}));
    CHECK(input.keyPressed(Key::Z));                                  // holy dotaz na klavesu funguje dal

    input.mods = ModShift;
    CHECK(input.shift());
}

TEST_CASE("pointer a casy snimku: vychozi hodnoty") {
    const Pointer pointer;
    CHECK_FALSE(pointer.hovered);
    CHECK_FALSE(pointer.dragging);
    CHECK(pointer.button == MouseLeft);
    CHECK(MouseRight == 1);
    CHECK(MouseMiddle == 2);

    const FrameInfo frame;
    CHECK(frame.index == 0);
    CHECK(frame.delta == 0.f);
}

TEST_CASE("style: role z motivu, barva z dat a pismo s velikosti a rezem") {
    // Puvodni zapis z modulu legacy se musi prelozit beze zmeny.
    const Paint role(Ink::Aqua, 0.5f);
    CHECK_FALSE(role.from_data);
    CHECK(role.ink == Ink::Aqua);
    CHECK(role.alpha == 0.5f);
    const Paint implicit = Ink::Error;
    CHECK(implicit.alpha == 1.f);

    const Paint data = Paint::data(rgba8(255, 0, 51, 128));
    CHECK(data.from_data);
    CHECK(data.color.r == doctest::Approx(1.f));
    CHECK(data.color.b == doctest::Approx(0.2f));
    CHECK(data.color.a == doctest::Approx(128.f / 255.f));

    const FontSpec from_role = Font::Body;                            // z role vznika samo
    CHECK(from_role.role == Font::Body);
    CHECK(from_role.scale == 1.f);
    const FontSpec big(Font::Big, 0.8f, FontWeight::Bold);
    CHECK(big.scale == 0.8f);
    CHECK(big.weight == FontWeight::Bold);

    CHECK((CornersTop | CornersBottom) == CornersAll);
    CHECK((CornersLeft & CornerTopRight) == 0);
}

TEST_CASE("spacing: vnitrni okraj roste se zaoblenim a meritkem") {
    CHECK(padFor(0.f).x == doctest::Approx(10.f));
    CHECK(padFor(0.f).y == doctest::Approx(7.f));
    CHECK(padFor(10.f).x == doctest::Approx(14.f));
    CHECK(padFor(10.f).y == doctest::Approx(10.f));
    CHECK(padFor(10.f, 2.f).x == doctest::Approx(28.f));
}

TEST_CASE("format: kratky i dlouhy text") {
    CHECK(format("%d voices", 5) == "5 voices");
    CHECK(format("%.1f dB", -6.54) == "-6.5 dB");
    const std::string long_text(1000, 'x');
    CHECK(format("%s!", long_text.c_str()).size() == 1001);           // delsi nez vnitrni buffer
}

TEST_CASE("format: zkracovani textu odebira prave jeden znak UTF-8") {
    // "e s hackem" ma dva bajty (C4 9B). Puvodni kod z legacy odebral za znakem ASCII rovnou dva znaky.
    std::string text = "a\xC4\x9B" "b";
    utf8DropLast(text);
    CHECK(text == "a\xC4\x9B");
    utf8DropLast(text);
    CHECK(text == "a");
    utf8DropLast(text);
    CHECK(text.empty());
    utf8DropLast(text);                                               // prazdny text zustane prazdny
    CHECK(text.empty());

    // 7 bodu na znak: 6 znaku (42 bodu) se do 35 bodu nevejde; zbydou 2 znaky + tri tecky.
    auto measure = [](const char* s) {
        int count = 0;
        for (const char* c = s; *c; ++c) count += (static_cast<unsigned char>(*c) & 0xC0) != 0x80 ? 1 : 0;
        return 7.f * static_cast<float>(count);
    };
    CHECK(fitText("\xC4\x9B" "a\xC4\x9B" "a\xC4\x9B" "a", 35.f, measure) == "\xC4\x9B" "a...");
    CHECK(fitText("ok", 42.f, measure) == "ok");
    CHECK(fitText(nullptr, 42.f, measure).empty());
}
