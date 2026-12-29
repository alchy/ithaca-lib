// @component gui
// @purpose   Vlozene graficke rozhrani do ciziho nativniho okna (DAW pluginy AUv3 / AU / VST3): NativeViewHandle, EmbeddedViewSpec a EmbeddedView.
// @depends   core, io, view, render_api
// @thread    gui
//
// Hostitel pro beh view::IApp uvnitr okna, ktere vlastni cizi proces nebo ramcova aplikace (napr.
// AUViewController NSView* na macOS nebo VST3 rodicovske HWND na Windows). Na rozdil od runApp /
// AppHost nevytvari okno SDL, nespousti vlastni smycku udalosti a na macOS se preklada bez SDL a
// OpenGL nad nativnim Metalem (-fapplication-extension, bezpecne pro App Sandbox / AUv3 .appex);
// na Windows bezi jako dcerine HWND nad Direct3D 11 ze standardniho Windows SDK.
//
// Aplikace i zde kresli tentyz kod view::IApp pres view::Ui a view::Canvas - tato hlavicka
// neobsahuje zadny typ Apple, Windows, Metal, Direct3D, SDL ani ImGui. Kazda instance
// EmbeddedView vlastni izolovany kontext ImGui, vlastni tabulku pisem, motiv, meritko a renderer,
// takze v jednom procesu smi bezet libovolny pocet otevrenych editoru soucasne.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/gui/app.h>
#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>
#include <ithaca/view/app.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/input.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::gui {

// Nepruhledny odkaz na rodicovske nativni okno/pohled poskytnuty hostitelem:
//   - macOS:   NSView* (napr. AUViewController.view nebo VST3 parent NSView*)
//   - Windows: HWND    (napr. VST3 IPlugView::attached parent HWND)
struct NativeViewHandle {
    void* ptr = nullptr;

    constexpr bool valid() const noexcept { return ptr != nullptr; }
};

// Konfigurace vlozeneho pohledu.
struct EmbeddedViewSpec {
    std::string app_id = "ithaca-plugin";    // identifikator podle util::isValidAppId
    int         width = 1200;                // pocatecni sirka v logickych bodech
    int         height = 760;                // pocatecni vyska v logickych bodech
    int         min_width = 320;             // nejmensi povolena sirka
    int         min_height = 240;            // nejmensi povolena vyska
    ThemeId     theme = ThemeId::N1;         // vychozi motiv teto instance
    float       ui_scale = 1.f;              // vychozi meritko rozhrani teto instance (0.5 .. 3.0)
    float       target_fps = 60.f;           // > 0 = automaticky casovac/display-link; <= 0 = jen rucni renderFrame()
    bool        capture_keyboard_when_idle = false; // false = mimo aktivni textove pole propoustet klavesy do DAW
    // Volitelne zpetne volani, kdyz IApp pozada pres AppServices::setWindowSize o zmenu rozmeru.
    std::function<void(int width, int height)> on_resize_request;
};

// Jedna vlozena instance rozhrani pripojena k rodicovskemu nativnimu pohledu.
class EmbeddedView {
public:
    // Pripoji novou grafickou plochu dovnitr `parent`, vytvori graficky backend (Metal na macOS,
    // Direct3D 11 na Windows), izolovany kontext, pisma a motiv a zavola tovarnu `make`.
    // Vlakno: hlavni / GUI vlakno hostitele.
    // Chyba: InvalidArgument (neplatny parent, app_id, rozmery nebo prazdna tovarna),
    //        Unsupported (platforma bez implementace embedded backendu),
    //        Device (graficke zarizeni nejde inicializovat),
    //        Internal (tovarna vratila nullptr).
    static Result<std::unique_ptr<EmbeddedView>> attach(NativeViewHandle parent, const EmbeddedViewSpec& spec,
                                                        const AppFactory& make);

    // Pokud je pohled stale pripojen, provede detach(). Vlakno: GUI. Chybu nehlasi.
    ~EmbeddedView();
    EmbeddedView(const EmbeddedView&) = delete;
    EmbeddedView& operator=(const EmbeddedView&) = delete;

    // Odpoji pohled od rodice, zastavi casovani snimku, zavola IApp::onShutdown a uvolni vsechny
    // graficke zdroje (aplikaci, obrazky, textury, kontext, renderer i dceriny pohled) aniz by
    // ovlivnil ostatni instance v procesu. Opakovane volani je bezpecne a vraci stejna konecna
    // pocitadla rendereru (test uniku: textures == 0 && targets == 0). Vlakno: GUI. Chybu nehlasi.
    render::RendererStats detach();

    // true = pohled je aktivne pripojen (nebylo zavolano detach). Vlakno: GUI. Chybu nehlasi.
    bool isAttached() const noexcept;

    // Zmeni logickou velikost pohledu (neklesne pod min_width x min_height). Vlakno: GUI.
    void setSize(int width, int height);

    // Nastavi pomer fyzickych pixelu k logickym bodum (napr. Retina = 2.0, Windows 150% = 1.5).
    // Pri zmene prebuduje atlas pisem teto instance pred dalsim snimkem. Vlakno: GUI.
    void setPixelScale(float scale);

    // Pozastavi nebo obnovi automaticke prekreslovani (napr. skryte okno editoru v DAW).
    // Rucni volani renderFrame() funguje i pri paused == true. Vlakno: GUI.
    void setPaused(bool paused);
    bool isPaused() const noexcept;

    // Okamzite vykresli jeden snimek na aktualnim GUI vlakne. Vraci false, pokud je pohled
    // odpojen nebo aplikace pozadala o ukonceni (requestQuit / quitRequested). Vlakno: GUI.
    bool renderFrame();

    // Sluzby teto instance (tytez, ktere dostala tovarna). Vlakno: GUI.
    AppServices& services();

    // Renderer teto instance. Vlakno: GUI.
    render::IRenderer& renderer();

    // Informace o naposledy dokoncenem snimku. Vlakno: GUI.
    const view::FrameInfo& lastFrame() const;

    // Rozmer ramce ve fyzickych pixelech (logicke body x pixelScale). Vlakno: GUI.
    render::PixelSize framePixelSize() const;

    // Vykresli aktualni snimek mimo obrazovku do RGBA8 obrazku (radky shora dolu).
    // Vlakno: GUI. Chyba: InvalidArgument (odpojeno / pred 1. snimkem), Unsupported, Device.
    Result<io::Image> captureFrame();

    // Obdelnik widgetu z naposledy dokonceneho snimku podle uplneho id nebo jednoznacneho konce
    // cesty (stejne jako AppHost::lastBox). Vlakno: GUI.
    std::optional<view::Box> lastBox(const std::string& id) const;

    // ---- vstrikovani vstupu pro automatizovane testy (projevi se v dalsim renderFrame) ----
    void injectMouseMove(view::Vec pos);
    void injectMouseButton(int button, bool down);
    void injectMouseWheel(float delta);
    void injectKey(view::Key key, bool down);
    void injectModifiers(uint8_t mods);
    void injectText(const std::string& utf8);
    void injectDrop(const std::vector<std::string>& paths);
    void injectSystemEvent(const SystemEvent& event);

private:
    EmbeddedView();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::gui
