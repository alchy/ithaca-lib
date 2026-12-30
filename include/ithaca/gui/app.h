// @component gui
// @purpose   Spusteni aplikace v okne: AppSpec, AppServices (vcetne ikony v oznamovaci oblasti, notifikaci a udalosti relace OS), runApp, runHeadless a krokovatelny hostitel AppHost.
// @depends   core, io, view, render_api
// @thread    gui
//
// Aplikace napise tridu podle view::IApp (view/app.h) a preda knihovne tovarnu. Knihovna udela
// zbytek: okno, kontext grafiky, motiv a pisma, smycku snimku, vstup, obrazky, dialogy a cisty
// konec. Aplikace NIKDY nevola ImGui, SDL ani OpenGL - tato hlavicka je take nevklada.
//
//   int main(int argc, char** argv) {
//       ithaca::gui::AppSpec spec;
//       spec.app_id = "hello-gui";
//       spec.title = "Hello";
//       return ithaca::gui::runApp(spec, [](ithaca::gui::AppServices& services) {
//           return std::make_unique<HelloApp>(services);
//       }, argc, argv);
//   }
//
// Poradi v jednom snimku (vse na vlakne GUI, smycka NIKDY neceka na vypocet):
//   udalosti okna -> odlozene funkce (defer) -> nahrani cekajicich obrazku v ramci rozpoctu ->
//   IApp::onFrameBegin (sem patri JobManager::pump) -> IApp::draw(ui) -> vykresleni a prezentace.
//
// Bezici uloha okno nezamyka: zamykaji se jen ovladace podle hooks::LockInfo (Ui::beginLocked).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/gui/images.h>
#include <ithaca/gui/system.h>
#include <ithaca/gui/theme.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>
#include <ithaca/view/app.h>
#include <ithaca/view/dialogs.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/input.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ithaca::gui {

// Informace o pripojenem displeji (pro vyber druhe obrazovky, napr. XREAL Pro).
struct DisplayInfo {
    int         index = 0;
    std::string name;
    int         x = 0;
    int         y = 0;
    int         width = 0;
    int         height = 0;
    bool        primary = false;
};

// Popis aplikace a jejiho okna.
struct AppSpec {
    std::string app_id;                  // identifikator aplikace (util::isValidAppId): jmeno souboru
                                         // konfigurace okna a logu, napr. "ithaca-editor"
    std::string title = "Ithaca";
    int  width = 1280;                   // vychozi velikost okna v logickych bodech
    int  height = 800;
    int  min_width = 800;
    int  min_height = 500;
    bool resizable = true;
    int  swap_interval = 1;              // 1 = cekat na obnovu obrazovky; skryte okno pouziva vzdy 0
    bool hidden = false;                 // okno existuje, ale neni videt (testy, snimky bez obsluhy)
    bool headless = false;               // zadne okno ani grafika (jen runHeadless / AppHost)
    bool remember_window = true;         // ukladat polohu a velikost okna do slozky konfigurace
    int  display_index = -1;             // -1 = vychozi/ulozeny; >= 0 = konkretni displej (1 = druhy monitor / XREAL)
    bool fullscreen = false;             // otevrit okno rovnou na celou obrazovku ciloveho displeje
    std::string config_dir;              // presmerovani slozky konfigurace (testy: docasna slozka);
                                         // prazdne = ITHACA_CONFIG_DIR nebo vychozi (util/config_dir.h)
    ThemeId theme = ThemeId::N1;         // motiv pri startu
    io::Image window_icon;               // volitelna RGBA8 ikona okna a Docku / hlavniho panelu OS
    // Port systemove integrace (ikona v oznamovaci oblasti, notifikace, zamceni relace, necinnost).
    // nullptr = adapter OS jen u viditelneho okna; skryte okno a beh bez okna dostanou prazdny port
    // (vse Unsupported), aby testy nic neukazovaly. Testy sem davaji FakeSystemPort.
    std::shared_ptr<SystemPort> system_port;
};

// Tempo snimku. Smycka okna na vypocet neceka nikdy; tempo jen omezuje, jak casto se kresli.
struct FramePacing {
    int   swap_interval = 1;             // 1 = cekat na obnovu obrazovky, 0 = necekat, 2 = kazda druha obnova
    float max_fps = 0.f;                 // > 0: nejvys tolik snimku za sekundu (uspora pri necinnosti); 0 = bez stropu
};

// Co aplikace smi chtit po okne (misto volani SDL). Odkaz plati po celou dobu behu aplikace.
class AppServices {
public:
    virtual ~AppServices() = default;

    // Zmeni titulek okna. Vlakno: GUI. Chybu nehlasi.
    virtual void setTitle(const std::string& title) = 0;
    // Pozada o konec aplikace (smycka skonci po tomto snimku, IApp::allowClose se nepta).
    // Vlakno: GUI. Chybu nehlasi.
    virtual void requestQuit() = 0;
    // Otevre adresu ve vychozim prohlizeci. Vlakno: GUI. Chyba: Unsupported (bez okna), Device.
    virtual Status openUrl(const std::string& url) = 0;
    // Ukaze soubor nebo slozku ve spravci souboru (Finder, Pruzkumnik): otevre slozku, ve ktere
    // polozka lezi (u slozky ji samotnou). Nespousti shell. Vlakno: GUI.
    // Chyba: NotFound (cesta neexistuje), Unsupported (bez okna), Device.
    virtual Status revealInFileManager(const std::string& path) = 0;
    // Vlozi text do systemove schranky (pri behu bez okna do pametove schranky hostitele).
    // Vlakno: GUI. Chybu nehlasi.
    virtual void setClipboardText(const std::string& text) = 0;
    // Precte text ze systemove schranky (pri behu bez okna z pametove schranky hostitele).
    // Vlakno: GUI. Chybu nehlasi (prazdna schranka = prazdny retezec).
    virtual std::string clipboardText() const { return {}; }
    // Vlozi citlivy text do schranky (na macOS/Windows s priznakem proti archivaci ve spravcich
    // schranky) a naplanuje v AppHost casovac, ktery po `clear_after_ms` milisekundach v ramci
    // frame() schranku automaticky vymaze, pokud v ni stale lezi tentyz text.
    // Vlakno: GUI. Chybu nehlasi.
    virtual void setSensitiveClipboardText(const std::string& text, uint32_t clear_after_ms = 30000) {
        setClipboardText(text);
        (void)clear_after_ms;
    }
    // Zapne nebo vypne ochranu okna proti snimani obrazovky, screenshotum a screen-recorderum
    // (Windows: SetWindowDisplayAffinity WDA_EXCLUDEFROMCAPTURE, macOS: NSWindowSharingNone).
    // Vraci true, pokud operacni system ochranu nastavil; v behu bez okna nebo na platforme bez
    // podpory (X11/Wayland) si stav zapamatuje a bezpecne vrati false. Vlakno: GUI. Chybu nehlasi.
    virtual bool setScreenCaptureProtected(bool enabled) {
        (void)enabled;
        return false;
    }
    // true = okno ma aktivni nativni ochranu proti snimani obrazovky. Vlakno: GUI. Chybu nehlasi.
    virtual bool isScreenCaptureProtected() const { return false; }
    // Asynchronni systemove dialogy (soubor, slozka). Vlakno: GUI. Chybu nehlasi.
    virtual view::Dialogs& dialogs() = 0;
    // Obrazky pro Ui::image a Canvas::image. Vlakno: GUI (postUpdate / postRegion libovolne).
    virtual Images& images() = 0;
    // Odlozi funkci na zacatek DALSIHO snimku (zmeny struktury mimo kresleni). Vlakno: GUI.
    // Chybu nehlasi.
    virtual void defer(std::function<void()> fn) = 0;
    // Ulozi snimek okna jako PNG na konci PRAVE kresleneho snimku. Vlakno: GUI.
    // Chybu nehlasi hned - neuspech zapisu se zapise do logu.
    virtual void requestScreenshot(const std::string& path) = 0;
    // Nastavi tempo snimku (cekani na obnovu obrazovky, strop snimku za sekundu). Skryte okno a
    // beh bez okna na obnovu obrazovky necekaji nikdy. Vlakno: GUI. Chybu nehlasi.
    virtual void setFramePacing(const FramePacing& pacing) = 0;
    // Zmeni velikost okna v logickych bodech (neklesne pod min_width x min_height z AppSpec).
    // Vlakno: GUI. Chybu nehlasi (nekladne hodnoty se ignoruji).
    virtual void setWindowSize(int width, int height) = 0;
    // Velikost okna v logickych bodech. Vlakno: GUI. Chybu nehlasi.
    virtual view::Vec windowSize() const = 0;
    // Pomer pixelu ramce k logickym bodum (Retina = 2). Vlakno: GUI. Chybu nehlasi.
    virtual float pixelScale() const = 0;
    // Renderer okna (pri behu bez okna render::MemoryRenderer). Pro vrstvy nad rendererem
    // (view3d::Viewport); stranky aplikaci ho nepotrebuji. Vlakno: GUI. Chybu nehlasi.
    virtual render::IRenderer& renderer() = 0;
    // Seznam pripojenych displeju (pro vyber druhe obrazovky, napr. XREAL Pro). Vlakno: GUI.
    virtual std::vector<DisplayInfo> displays() const { return {}; }
    // Zda je okno na cele obrazovce. Vlakno: GUI.
    virtual bool isFullscreen() const { return false; }
    // Prepne fullscreen; je-li display_index >= 0, presune okno nejdrive na dany displej. Vlakno: GUI.
    virtual void setFullscreen(bool enabled, int display_index = -1) {
        (void)enabled;
        (void)display_index;
    }

    // ---- systemova integrace (gui/system.h) ------------------------------------------------------
    // Ukaze nebo zmeni ikonu v oznamovaci oblasti s menu; vyber polozky prijde jako
    // SystemEvent::TrayItemSelected. Vlakno: GUI. Chyba: InvalidArgument (ikona neni RGBA8
    // 16..256 bodu, prazdne nebo zdvojene id polozky, prilis dlouhy text, prilis mnoho polozek),
    // Unsupported (system ani port ikonu nemaji), Device.
    virtual Status setTrayIcon(const TrayIcon& tray) {
        (void)tray;
        return makeError(ErrorCode::Unsupported, "setTrayIcon: not supported");
    }
    // Odebere ikonu z oznamovaci oblasti. Vlakno: GUI. Chybu nehlasi.
    virtual void removeTrayIcon() {}
    // Ukaze lokalni notifikaci. Text skryje podle notification.privacy DRIV, nez ho preda OS.
    // Klik na notifikaci obnovi a vyzvedne okno (i skryte) a prijde jako NotificationClicked.
    // Do logu jde jen uroven soukromi a vysledek, nikdy titulek, text ani id.
    // Vlakno: GUI. Chyba: InvalidArgument (prazdny titulek po skryti, prilis dlouhe id/titulek/text),
    // Unsupported (macOS mimo balicek .app, Linux, skryte okno, beh bez okna), Device.
    virtual Status showNotification(const Notification& notification) {
        (void)notification;
        return makeError(ErrorCode::Unsupported, "showNotification: not supported");
    }
    // Nastavi obsluhu systemovych udalosti (fokus, minimalizace, zamceni relace, ikona, notifikace);
    // nova obsluha nahradi starou, prazdna funkce obsluhu zrusi. Udalosti bez obsluhy se zahodi.
    // Vlakno: GUI. Chybu nehlasi.
    virtual void setSystemEventHandler(SystemEventHandler handler) { (void)handler; }
    // Okamzity stav okna a relace OS (pro rozhodnuti hned po startu nebo po propasnute udalosti).
    // Vlakno: GUI. Chybu nehlasi.
    virtual SystemState systemState() const { return {}; }
    // Doba od posledniho vstupu uzivatele v celem systemu (macOS CGEventSource, Windows
    // GetLastInputInfo). nullopt = nepodporovano - zamek aplikace pak musi pocitat necinnost sam
    // nebo selhat bezpecne. Vlakno: GUI. Chybu nehlasi.
    virtual std::optional<uint64_t> userIdleMilliseconds() const { return std::nullopt; }
    // Skryje nebo ukaze okno (napr. zavreni do oznamovaci oblasti). Ukazani okno i obnovi z
    // minimalizace a vyzvedne. Smycka snimku bezi dal i se skrytym oknem. Vlakno: GUI. Chybu nehlasi.
    virtual void setWindowVisible(bool visible) { (void)visible; }
};

// Tovarna aplikace: knihovna ji zavola jednou, az je okno pripravene.
using AppFactory = std::function<std::unique_ptr<view::IApp>(AppServices& services)>;

// Spusti aplikaci v okne a vrati se az po jejim konci: log do souboru, okno, motiv a pisma, smycka
// snimku, ulozeni polohy okna, cisty konec. Navratova hodnota je kod procesu (0 = v poradku).
//
// Parametry prikazove radky, ktere knihovna zpracuje sama (pro testy a nahledy bez obsluhy):
//   --frames N          vykresli N snimku a skonci
//   --screenshot PATH   po poslednim snimku (--frames, jinak po 30.) ulozi PNG a skonci
//   --hidden            okno neni videt
// Promenne prostredi: ITHACA_SCREENSHOT, ITHACA_SCREENSHOT_FRAME, ITHACA_QUIT_FRAME (totez bez
// zasahu do parametru). V techto rezimech se poloha okna neuklada.
//
// Vlakno: hlavni (stane se vlaknem GUI). Chyba: nenulovy kod a duvod v logu a na stderr.
int runApp(const AppSpec& spec, const AppFactory& make, int argc, char** argv);

// Spusti stejnou aplikaci BEZ okna a grafiky na `frames` snimku (skutecne widgety kresli
// naprazdno, cas snimku je pevnych 1/60 s). Pro testy: nic nespadne, hooky se volaji ve spravnem
// poradi. Vlakno: libovolne (stane se vlaknem GUI). Chyba: InvalidArgument, Internal.
Status runHeadless(const AppSpec& spec, const AppFactory& make, int frames);

// Krokovatelny hostitel aplikace: runApp i runHeadless jsou jen smycka nad nim. Testy si snimky
// krokuji samy a vstrikuji vstup (mys, klavesy, text), aniz by okno bylo videt.
class AppHost {
public:
    // Otevre okno (nebo beh bez okna podle spec.headless / spec.hidden), pripravi motiv, pisma a
    // sluzby a vytvori aplikaci tovarnou. Vlakno: GUI.
    // Chyba: InvalidArgument (app_id, rozmery), Unsupported (okno nejde otevrit - stroj bez
    // displeje), Device (kontext grafiky), Internal (tovarna vratila nullptr).
    static Result<std::unique_ptr<AppHost>> open(const AppSpec& spec, const AppFactory& make);
    // Zavola IApp::onShutdown, zrusi aplikaci, obrazky, renderer a okno. Vlakno: GUI. Chybu nehlasi.
    ~AppHost();
    AppHost(const AppHost&) = delete;
    AppHost& operator=(const AppHost&) = delete;

    // Jeden snimek (poradi viz uvod hlavicky). Vraci false, kdyz aplikace konci (zavreni okna
    // povolene IApp::allowClose, requestQuit, IApp::quitRequested). Vlakno: GUI. Chybu nehlasi.
    bool frame();
    // Sluzby okna (tytez, ktere dostala tovarna). Vlakno: GUI. Chybu nehlasi.
    AppServices& services();
    // Renderer okna (testy: pocitadla zdroju). Vlakno: GUI. Chybu nehlasi.
    render::IRenderer& renderer();
    // Casy naposledy dokonceneho snimku. Vlakno: GUI. Chybu nehlasi.
    const view::FrameInfo& lastFrame() const;
    // Velikost ramce v pixelech (logicke body x pixelScale). Vlakno: GUI. Chybu nehlasi.
    render::PixelSize framePixelSize() const;
    // Obrazek naposledy vykresleneho snimku (RGBA, radky shora dolu), kresleny mimo obrazovku -
    // funguje i u skryteho okna. Vlakno: GUI. Chyba: Unsupported (beh bez okna), Device.
    Result<io::Image> captureFrame();
    // Ukonci aplikaci driv nez destruktor: IApp::onShutdown, uvolneni obrazku, rendereru a okna.
    // Vraci pocitadla rendereru PO uklidu (test uniku: textures == 0 a targets == 0). Dalsi volani
    // frame() vraci false. Vlakno: GUI. Chybu nehlasi (opakovane volani vraci stejna pocitadla).
    render::RendererStats close();

    // Obdelnik prvku z naposledy dokonceneho snimku podle uplneho id - cesta z Ui::pushId,
    // kontejneru (panel, rolovani, tabulka, popup, modal) a id widgetu, stejne jako v
    // testkit::RecordingUi: "project/table/3/open". Staci i konec cesty ("open"), kdyz je
    // jednoznacny. Casti widgetu maji index: zalozka "tabs/2" (tabBar, stepTabs), chip "chips/0".
    // Platno a oblast ukazatele (Ui::canvas, Ui::pointer) maji sve id. Pro vstrikovani kliku v
    // testech: stranky si obdelniky nemusi drzet samy. Vlakno: GUI.
    // Chybu nehlasi (nenalezeno nebo nejednoznacny konec cesty = nullopt).
    std::optional<view::Box> lastBox(const std::string& id) const;

    // ---- vstrikovani vstupu (testy) - projevi se od dalsiho snimku -------------------------------
    // Posune mys na bod v logickych bodech okna. Vlakno: GUI. Chybu nehlasi.
    void injectMouseMove(view::Vec pos);
    // Stiskne nebo pusti tlacitko mysi (view::MouseLeft ...). Vlakno: GUI. Chybu nehlasi.
    void injectMouseButton(int button, bool down);
    // Otoci koleckem. Vlakno: GUI. Chybu nehlasi.
    void injectMouseWheel(float delta);
    // Stiskne nebo pusti klavesu. Vlakno: GUI. Chybu nehlasi (Key::None se ignoruje).
    void injectKey(view::Key key, bool down);
    // Nastavi drzene modifikatory (maska view::Mod): FYZICKE klavesy Shift, Ctrl, Alt, Super (Cmd
    // na macOS); ModPrimary = Cmd na macOS, Ctrl jinde. Posila se totez co backend SDL, takze
    // projde i prohozenim Cmd/Ctrl v ImGui na macOS. Vlakno: GUI. Chybu nehlasi.
    void injectModifiers(uint8_t mods);
    // Vlozi text (UTF-8) do pole s fokusem. Vlakno: GUI. Chybu nehlasi.
    void injectText(const std::string& utf8);
    // Zadost o zavreni okna (jako klik na krizek): zepta se IApp::allowClose. Vlakno: GUI.
    void injectCloseRequest();
    // Soubory pretazene na okno: zavola IApp::onDrop v dalsim snimku. Vlakno: GUI. Chybu nehlasi.
    void injectDrop(const std::vector<std::string>& paths);
    // Systemova udalost (fokus, minimalizace, zamceni relace, ikona, notifikace): v dalsim snimku ji
    // dostane obsluha ze setSystemEventHandler a promitne se do systemState(). Vlakno: GUI.
    // Chybu nehlasi.
    void injectSystemEvent(const SystemEvent& event);

private:
    AppHost();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::gui
