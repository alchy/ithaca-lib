// @component render_api
// @purpose   Rozhrani rendereru (IRenderer) bez typu grafickeho API: textury, cile kresleni mimo obrazovku, zakladni stavy.
// @depends   core, io
// @thread    gui
//
// Aplikace toto rozhrani bezne nepotrebuji - pouziva ho vrstva gui (obrazky, snimek okna) a pozdeji
// view3d (viewport do textury). Rozhrani je zamerne bez typu OpenGL: zdroje jsou nepruhledna cisla
// (TextureId, TargetId), kresleni do cile je ohranicene beginTarget / endTarget a zadny stav se
// neprenasi "bokem". Dnes existuje implementace nad OpenGL 3.3 core (render/opengl.h); druha
// implementace (napr. SDL3 GPU) se da doplnit bez zmeny volajicich.
//
// VSECHNA volani patri vlaknu, ktere vlastni graficky kontext (vlakno GUI). Data z jinych vlaken
// se nahravaji pres gui::Images::postUpdate / postRegion, nikdy primo.
//
// Site (createMesh, drawMesh ...) pribudou s 3D viewportem v milniku M8.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>

#include <cstdint>

namespace ithaca::render {

// Cislo textury vydane rendererem. 0 = zadna.
struct TextureId {
    uint32_t value = 0;
    // true = cislo ukazuje na texturu. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool valid() const { return value != 0; }
};

// Cislo cile kresleni mimo obrazovku. 0 = zadny.
struct TargetId {
    uint32_t value = 0;
    // true = cislo ukazuje na cil. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    constexpr bool valid() const { return value != 0; }
};

// Filtrovani textury pri zvetseni a zmenseni.
enum class TextureFilter : uint8_t { Linear, Nearest };

// Chovani mimo rozsah souradnic 0..1.
enum class TextureWrap : uint8_t { Clamp, Repeat };

// Volby nove textury.
struct TextureOptions {
    TextureFilter filter = TextureFilter::Linear;
    TextureWrap   wrap = TextureWrap::Clamp;
};

// Rozmer v pixelech.
struct PixelSize {
    int width = 0;
    int height = 0;
};

// Michani barev pri kresleni.
enum class BlendMode : uint8_t { None, Alpha, Additive };

// Pocitadla zdroju a prace rendereru (testy uniku, mereni rozpoctu nahravani).
struct RendererStats {
    int      textures = 0;            // prave existujici textury (bez textur cilu)
    int      targets = 0;             // prave existujici cile
    uint64_t texture_bytes = 0;       // pamet zivych textur (odhad: sirka * vyska * bajty na pixel)
    uint64_t uploads = 0;             // kolikrat se nahravala data (create, update, region)
    uint64_t uploaded_bytes = 0;      // kolik bajtu se celkem nahralo
};

class IRenderer {
public:
    virtual ~IRenderer() = default;

    // ====== textury ==============================================================================
    // Vytvori texturu z obrazku (Gray8, Rgb8 nebo Rgba8). Vlakno: GUI.
    // Chyba: InvalidArgument (neplatny obrazek), Device (graficke API texturu nevytvorilo).
    virtual Result<TextureId> createTexture(const io::Image& image, const TextureOptions& options = {}) = 0;
    // Nahradi cely obsah textury; kdyz ma obrazek jiny rozmer nebo format, textura se pod stejnym
    // cislem vytvori znovu. Vlakno: GUI. Chyba: NotFound (nezname cislo), InvalidArgument.
    virtual Status updateTexture(TextureId id, const io::Image& image) = 0;
    // Nahraje cast textury: `part` se zapise s levym hornim rohem v (x, y). Format musi byt stejny
    // jako u textury. Vlakno: GUI.
    // Chyba: NotFound, InvalidArgument (jiny format, oblast presahuje texturu, neplatny obrazek).
    virtual Status updateTextureRegion(TextureId id, int x, int y, const io::Image& part) = 0;
    // Zrusi texturu. Vlakno: GUI. Chybu nehlasi (nezname cislo se ignoruje).
    virtual void destroyTexture(TextureId id) = 0;
    // Rozmer textury v pixelech. Vlakno: GUI. Chybu nehlasi (nezname cislo = 0 x 0).
    virtual PixelSize textureSize(TextureId id) const = 0;

    // ====== cil kresleni mimo obrazovku =============================================================
    // Vytvori cil s barevnou texturou RGBA (a volitelne hloubkou). Vlakno: GUI.
    // Chyba: InvalidArgument (nekladny rozmer), Device.
    virtual Result<TargetId> createTarget(int width, int height, bool depth) = 0;
    // Zmeni rozmer cile (obsah se zahodi). Vlakno: GUI. Chyba: NotFound, InvalidArgument, Device.
    virtual Status resizeTarget(TargetId id, int width, int height) = 0;
    // Zrusi cil i jeho texturu. Vlakno: GUI. Chybu nehlasi (nezname cislo se ignoruje).
    virtual void destroyTarget(TargetId id) = 0;
    // Zacne kreslit do cile: nastavi vykreslovaci oblast na cely cil a vymaze ho barvou
    // `clear_rgba` (4 slozky 0..1). Cile se nevnoruji. Vlakno: GUI.
    // Chyba: NotFound, Busy (jiny cil je prave otevreny).
    virtual Status beginTarget(TargetId id, const float clear_rgba[4]) = 0;
    // Ukonci kresleni do cile a vrati kresleni na obrazovku. Vlakno: GUI. Chybu nehlasi.
    virtual void endTarget() = 0;
    // Textura, do ktere cil kresli (lze ji ukazat jako obrazek). Vlakno: GUI.
    // Chybu nehlasi (nezname cislo = neplatne TextureId).
    virtual TextureId targetTexture(TargetId id) const = 0;
    // Precte obsah cile jako obrazek RGBA, radky shora dolu. Vlakno: GUI (blokuje do dokonceni
    // kresleni - jen pro snimky okna, nahledy a testy). Chyba: NotFound, Device.
    virtual Result<io::Image> readTarget(TargetId id) = 0;

    // ====== snimek na obrazovku a zakladni stavy =======================================================
    // Zacatek snimku na obrazovce: vykreslovaci oblast na cely ramec `width` x `height` pixelu a
    // vymazani barvou. Vlakno: GUI. Chybu nehlasi.
    virtual void beginFrame(int width, int height, const float clear_rgba[4]) = 0;
    // Vykreslovaci oblast v pixelech prave otevreneho cile nebo obrazovky (polovina cile = jedno
    // oko stereo nahledu). Vlakno: GUI. Chybu nehlasi.
    virtual void setViewport(int x, int y, int width, int height) = 0;
    // Michani barev pro dalsi kresleni. Vlakno: GUI. Chybu nehlasi.
    virtual void setBlend(BlendMode mode) = 0;
    // Zapne nebo vypne test hloubky. Vlakno: GUI. Chybu nehlasi.
    virtual void setDepthTest(bool enabled) = 0;

    // ====== mereni ========================================================================================
    // Pocitadla zdroju a nahravani. Vlakno: GUI. Chybu nehlasi.
    virtual RendererStats stats() const = 0;
};

}  // namespace ithaca::render
