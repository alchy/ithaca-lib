// @component view
// @purpose   Sdilene vysokourovnove widgety nad view::Ui a view::Canvas: DiagnosticBanner (vcetne nezaviratelneho DangerLocked) a StepHeader.
// @depends   -
// @thread    gui
//
// Komponenty jsou slozene z primitiv view::Ui a view::Canvas (zadne ImGui ani SDL), takze funguji
// jak ve skutecnem okne (ithaca::gui), tak v bezokennich testech (testkit::RecordingUi).
#pragma once

#include <ithaca/view/canvas.h>
#include <ithaca/view/format.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/style.h>
#include <ithaca/view/ui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace ithaca::view {

// Zavaznost diagnostickeho pruhu.
enum class DiagnosticKind : uint8_t {
    Info = 0,          // klidne informacni oznameni
    Success = 1,       // potvrzeni uspesneho stavu
    Warning = 2,       // varovani (volitelne zaviratelne)
    DangerLocked = 3,  // kriticke bezpecnostni varovani - NIKDY nema zaviraci tlacitko
};

// Volby diagnostickeho pruhu.
struct DiagnosticBannerOptions {
    const char* title = nullptr;         // volitelny nadpis pruhu
    const char* action_label = nullptr;  // volitelne akcni tlacitko vpravo
    bool        closable = false;        // zaviraci tlacitko (u DangerLocked se vzdy ignoruje)
    float       width = 0.f;             // 0 = dostupna sirka kontejneru
};

// Co uzivatel v diagnostickem pruhu udelal.
struct DiagnosticBannerResult {
    bool action_clicked = false;
    bool closed = false;                 // u DangerLocked vzdy false
    Box  box;
};

// Vykresli stavovy pruh (Info, Success, Warning, DangerLocked). U DangerLocked je pruh vykreslen
// v barve nebezpeci s ikonou zamku a NIKDY neobsahuje zaviraci tlacitko.
// Tlacitko akce ma id "<id>/action", zaviraci tlacitko (jen mimo DangerLocked) "<id>/close".
// Vlakno: GUI. Chybu nehlasi.
inline DiagnosticBannerResult diagnosticBanner(
    Ui& ui, const char* id, DiagnosticKind kind, const char* message,
    const DiagnosticBannerOptions& options = {}) {
    DiagnosticBannerResult result;
    const float scale = std::max(0.5f, ui.scale());
    const Metrics metrics = ui.metrics();
    const Vec start = ui.cursorPos();
    const float width = options.width > 0.f ? options.width : std::max(160.f, ui.available().x);

    const bool has_title = (options.title != nullptr && options.title[0] != '\0');
    const bool has_action = (options.action_label != nullptr && options.action_label[0] != '\0');
    const bool can_close = options.closable && (kind != DiagnosticKind::DangerLocked);

    Ink accent = Ink::Cerulean;
    switch (kind) {
        case DiagnosticKind::Info:         accent = Ink::Cerulean; break;
        case DiagnosticKind::Success:      accent = Ink::Sage; break;
        case DiagnosticKind::Warning:      accent = Ink::Warn; break;
        case DiagnosticKind::DangerLocked: accent = Ink::Error; break;
    }

    const float pad_x = 12.f * scale;
    const float pad_y = 9.f * scale;
    const float stripe_w = 4.f * scale;
    const float gap = 8.f * scale;
    const float title_h = has_title ? ui.lineHeight(Font::Label) : 0.f;
    const float body_h = ui.lineHeight(Font::Body);
    const float text_block_h = has_title ? (title_h + 3.f * scale + body_h) : body_h;
    const float height = std::round(std::max(metrics.frame_height + 2.f * pad_y, text_block_h + 2.f * pad_y));

    const Box banner_box{start.x, start.y, width, height};
    result.box = banner_box;

    float right_edge = banner_box.right() - pad_x;
    Box close_box{};
    if (can_close) {
        const float btn_side = metrics.frame_height;
        close_box = {right_edge - btn_side, banner_box.y + (height - btn_side) * 0.5f, btn_side, btn_side};
        right_edge = close_box.x - gap;
    }
    Box action_box{};
    if (has_action) {
        const float btn_w = ui.textWidth(options.action_label, Font::Body) + 2.f * metrics.frame_padding_x + 10.f * scale;
        const float btn_h = metrics.frame_height;
        action_box = {right_edge - btn_w, banner_box.y + (height - btn_h) * 0.5f, btn_w, btn_h};
        right_edge = action_box.x - gap;
    }

    ui.pushId(id && id[0] ? id : "banner");
    Canvas& canvas = ui.canvas("bg", banner_box);
    const float bg_alpha = (kind == DiagnosticKind::DangerLocked) ? 0.18f : 0.12f;
    const float border_alpha = (kind == DiagnosticKind::DangerLocked) ? 0.85f : 0.45f;
    const float border_width = (kind == DiagnosticKind::DangerLocked) ? 1.5f : 1.f;
    canvas.rect(banner_box, Paint(accent, bg_alpha), 6.f * scale);
    canvas.frame(banner_box, Paint(accent, border_alpha), 6.f * scale, border_width);
    canvas.rect({banner_box.x, banner_box.y, stripe_w, banner_box.h}, Paint(accent, 0.95f), 6.f * scale, CornersLeft);

    float text_x = banner_box.x + stripe_w + pad_x;
    if (kind == DiagnosticKind::DangerLocked) {
        // Vektorovy symbol zamku pro kriticke bezpecnostni varovani.
        const float lock_s = 12.f * scale;
        const float lock_x = text_x;
        const float lock_y = banner_box.cy() - lock_s * 0.5f;
        canvas.rect({lock_x, lock_y + lock_s * 0.42f, lock_s, lock_s * 0.58f}, Paint(accent), 2.f * scale);
        canvas.arc({lock_x + lock_s * 0.5f, lock_y + lock_s * 0.42f}, lock_s * 0.28f, 3.1415926f, 6.2831853f,
                   Paint(accent), 1.6f * scale);
        text_x += lock_s + gap;
    } else {
        canvas.disc({text_x + 4.f * scale, banner_box.cy()}, 4.f * scale, Paint(accent));
        text_x += 10.f * scale + gap * 0.5f;
    }

    const float max_text_w = std::max(20.f, right_edge - text_x);
    const float text_top = banner_box.y + (height - text_block_h) * 0.5f;
    if (has_title) {
        canvas.textFit({text_x, text_top}, options.title, max_text_w, Paint(accent),
                       FontSpec(Font::Label, 1.f, FontWeight::Bold));
        if (message != nullptr && message[0] != '\0') {
            canvas.textFit({text_x, text_top + title_h + 3.f * scale}, message, max_text_w, Paint(Ink::Text), Font::Body);
        }
    } else if (message != nullptr && message[0] != '\0') {
        const Paint msg_paint = (kind == DiagnosticKind::DangerLocked) ? Paint(Ink::Text) : Paint(Ink::Text);
        canvas.textFit({text_x, text_top}, message, max_text_w, msg_paint, Font::Body);
    }

    if (has_action) {
        ui.place(action_box);
        ButtonStyle btn_style;
        if (kind == DiagnosticKind::DangerLocked) btn_style.ink = Ink::Coral;
        result.action_clicked = ui.button("action", options.action_label, btn_style).clicked;
    }
    if (can_close) {
        ui.place(close_box);
        result.closed = ui.iconButton("close", Icon::Close).clicked;
    }
    ui.popId();

    ui.setCursorPos(start);
    ui.spacing(height);
    return result;
}

// Volby vodorovneho ukazatele kroku pruvodce.
struct StepHeaderOptions {
    float width = 0.f;     // 0 = dostupna sirka kontejneru
    float height = 40.f;   // vyska pruhu v logickych bodech (pred meritkem)
};

// Vykresli vodorovny ukazatel kroku pruvodce 1..count.
// `current_step` je 0-indexovany aktivni krok: kroky < current_step jsou dokoncene (fajfka),
// krok == current_step je aktivni (zvyrazneny akcentem), kroky > current_step cekaji.
// Vraci obdelnik, ktery pruh zabral. Vlakno: GUI. Chybu nehlasi.
inline Box stepHeader(
    Ui& ui, const char* id, const char* const* labels, int count, int current_step,
    const StepHeaderOptions& options = {}) {
    const float scale = std::max(0.5f, ui.scale());
    const Vec start = ui.cursorPos();
    const float width = options.width > 0.f ? options.width : std::max(160.f, ui.available().x);
    const float height = std::round(std::max(28.f, options.height) * scale);
    const Box box{start.x, start.y, width, height};

    Canvas& canvas = ui.canvas(id && id[0] ? id : "steps", box);
    if (count <= 0) {
        ui.setCursorPos(start);
        ui.spacing(height);
        return box;
    }

    const float radius = 11.f * scale;
    const float cy = box.cy();
    const float step_w = box.w / static_cast<float>(count);
    const float label_h = canvas.lineHeight(Font::Label);
    const float num_h = canvas.lineHeight(Font::Small);

    // Nejdrive spojovaci linky na pozadi mezi sousednimi kroky.
    canvas.setLayer(CanvasLayer::Back);
    for (int i = 0; i + 1 < count; ++i) {
        const float x0 = box.x + step_w * static_cast<float>(i) + radius * 1.4f;
        const float x1 = box.x + step_w * static_cast<float>(i + 1) + radius * 1.4f;
        const Paint line_paint = (i < current_step) ? Paint(Ink::Sage, 0.75f) : Paint(Ink::LineSoft);
        canvas.line({x0 + radius, cy}, {x1 - radius, cy}, line_paint, 2.f * scale);
    }
    canvas.setLayer(CanvasLayer::Front);

    for (int i = 0; i < count; ++i) {
        const bool done = (i < current_step);
        const bool active = (i == current_step);
        const float slot_x = box.x + step_w * static_cast<float>(i);
        const float cx = slot_x + radius + 4.f * scale;

        if (done) {
            canvas.disc({cx, cy}, radius, Paint(Ink::Sage));
            // Vektorova fajfka uvnitr krouzku.
            const Vec p0{cx - radius * 0.42f, cy + radius * 0.04f};
            const Vec p1{cx - radius * 0.10f, cy + radius * 0.36f};
            const Vec p2{cx + radius * 0.46f, cy - radius * 0.30f};
            canvas.line(p0, p1, Paint(Ink::Panel), 2.f * scale);
            canvas.line(p1, p2, Paint(Ink::Panel), 2.f * scale);
        } else if (active) {
            canvas.disc({cx, cy}, radius, Paint(Ink::Aqua));
            const std::string num = format("%d", i + 1);
            canvas.text({cx, cy - num_h * 0.5f}, num.c_str(), Paint(Ink::Panel),
                        FontSpec(Font::Small, 1.f, FontWeight::Bold), Align::Center);
        } else {
            canvas.disc({cx, cy}, radius, Paint(Ink::Trough));
            canvas.circle({cx, cy}, radius, Paint(Ink::Line), 1.2f * scale);
            const std::string num = format("%d", i + 1);
            canvas.text({cx, cy - num_h * 0.5f}, num.c_str(), Paint(Ink::Hint), Font::Small, Align::Center);
        }

        const char* raw_label = (labels != nullptr && labels[i] != nullptr) ? labels[i] : "";
        if (raw_label[0] != '\0') {
            const float text_x = cx + radius + 8.f * scale;
            const float max_label_w = std::max(12.f, slot_x + step_w - text_x - 8.f * scale);
            // Male meritko plochy kolem popisku, aby nesplyval se spojovaci linkou.
            const float shown_w = std::min(max_label_w, canvas.textWidth(raw_label, Font::Label) + 8.f * scale);
            canvas.rect({text_x - 3.f * scale, cy - label_h * 0.6f, shown_w, label_h * 1.2f}, Paint(Ink::Panel, 0.85f),
                        3.f * scale);
            const Paint label_paint = (done || active) ? Paint(Ink::Text) : Paint(Ink::Label);
            const FontWeight weight = active ? FontWeight::Bold : FontWeight::Regular;
            canvas.textFit({text_x, cy - label_h * 0.5f}, raw_label, max_label_w, label_paint,
                           FontSpec(Font::Label, 1.f, weight));
        }
    }

    ui.setCursorPos(start);
    ui.spacing(height);
    return box;
}

}  // namespace ithaca::view
