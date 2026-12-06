// @component gui
// @purpose   Obrazky pro Ui a Canvas (Images): nacteni, zmena za behu i z jineho vlakna s rozpoctem nahravani na snimek.
// @depends   core, io, view, render_api
// @thread    gui
//
// Aplikace nikdy nevidi cislo textury grafickeho API - dostane view::ImageId a to preda do
// Ui::image, Canvas::image a pozdeji do 3D viewportu (stejne cislo = stejna textura, jedna
// aktualizace se projevi vsude).
//
// Prubezna aktualizace z jineho vlakna: graficky kontext patri vlaknu GUI, proto pracovni vlakno
// texturu nenahrava - jen ODEVZDA data (postUpdate / postRegion). Vlakno GUI je na zacatku snimku
// nahraje v ramci rozpoctu (vychozi 8 MB a 4 ms na snimek); co se nevejde, pocka na dalsi snimek.
// Do nahrani se kresli predchozi obsah. Pravidla fronty:
//   * novejsi CELA aktualizace obrazku rusi vsechny starsi cekajici (cele i oblasti) tehoz obrazku;
//   * oblasti se nahravaji v poradi, v jakem prisly, bez slucovani;
//   * velka cela aktualizace se stejnym rozmerem se nahrava po vodorovnych pruzich pres vice snimku;
//   * zmena rozmeru nebo formatu se nahraje najednou (textura se zalozi znovu pod stejnym ImageId);
//   * kazdy snimek se nahraje aspon jeden pruh, i kdyz je vetsi nez rozpocet (fronta se nezasekne).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>
#include <ithaca/view/geometry.h>

#include <cstdint>
#include <memory>
#include <string>

namespace ithaca::gui {

// Obdelnik v pixelech obrazku (levy horni roh a rozmer).
struct PixelRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

class Images {
public:
    virtual ~Images() = default;

    // Nacte PNG nebo JPG ze souboru a vytvori obrazek. Vlakno: GUI (blokuje po dobu dekodovani -
    // pro velke soubory dekoduj v uloze a pouzij create / postUpdate).
    // Chyba: NotFound, Io, Format, Unsupported (jako io::loadImage), Device.
    virtual Result<view::ImageId> load(const std::string& path) = 0;
    // Vytvori obrazek z dat v pameti. Vlakno: GUI. Chyba: InvalidArgument, Device.
    virtual Result<view::ImageId> create(const io::Image& image) = 0;
    // Nahradi obsah obrazku hned (bez fronty a rozpoctu). Vlakno: GUI. Chyba: NotFound, InvalidArgument.
    virtual Status update(view::ImageId id, const io::Image& image) = 0;
    // Zrusi obrazek i jeho cekajici aktualizace. Vlakno: GUI. Chybu nehlasi (nezname cislo se ignoruje).
    virtual void release(view::ImageId id) = 0;
    // Rozmer obrazku v pixelech (po poslednim nahrani). Vlakno: GUI. Chybu nehlasi (nezname = 0, 0).
    virtual view::Vec size(view::ImageId id) const = 0;

    // Zaradi nahrazeni celeho obrazku. Data se nekopiruji (sdileny ukazatel) a odesilatel je uz
    // nesmi menit. Vlakno: LIBOVOLNE, neblokuje (kratky zamek fronty).
    // Chybu nehlasi (neplatna data a nezname cislo se zahodi pri nahravani a zapisi do logu).
    virtual void postUpdate(view::ImageId id, std::shared_ptr<const io::Image> full_image) = 0;
    // Zaradi nahrazeni casti obrazku: `part` se zapise do `region` (rozmery se musi shodovat).
    // Vlakno: LIBOVOLNE, neblokuje. Chybu nehlasi (jako postUpdate).
    virtual void postRegion(view::ImageId id, PixelRect region, std::shared_ptr<const io::Image> part) = 0;
    // Verze obrazku: roste s kazdou DOKONCENOU aktualizaci (update, postUpdate po poslednim pruhu,
    // postRegion). Vlakno: GUI. Chybu nehlasi (nezname cislo = 0).
    virtual uint64_t version(view::ImageId id) const = 0;
    // Rozpocet nahravani cekajicich aktualizaci na jeden snimek. Vlakno: GUI. Chybu nehlasi
    // (hodnoty <= 0 znamenaji "bez omezeni").
    virtual void setUploadBudget(int max_megabytes_per_frame, float max_ms_per_frame) = 0;

    // ---- pro vrstvy nad rendererem (view3d); aplikace je bezne nepotrebuji -----------------------
    // Zpristupni cizi texturu rendereru (napr. texturu cile kresleni) jako obrazek. Obrazek texturu
    // NEVLASTNI: release ji nezrusi a update / postUpdate ji nemeni (NotFound, zahozeni). Rozmer
    // cte size() vzdy znovu z rendereru. Vlakno: GUI. Chyba: InvalidArgument (nezname cislo).
    virtual Result<view::ImageId> wrapTexture(render::TextureId texture) = 0;
    // Textura rendereru za obrazkem (napr. textura site ve 3D). Vlakno: GUI. Chybu nehlasi
    // (nezname cislo = neplatne TextureId).
    virtual render::TextureId textureOf(view::ImageId id) const = 0;
};

// Co se pri jednom volani pumpUploads() stalo.
struct UploadReport {
    int      uploads = 0;             // kolik nahrani (pruhu, oblasti, celych obrazku) probehlo
    uint64_t bytes = 0;               // kolik bajtu se nahralo
    int      pending = 0;             // kolik aktualizaci jeste ceka na dalsi snimek
};

// Skutecna implementace Images nad rendererem. Okno ji vlastni samo (AppServices::images());
// samostatne se pouziva v testech fronty a rozpoctu proti testkit::FakeRenderer.
class ImageStore final : public Images {
public:
    // Renderer musi zit dele nez ImageStore. Vlakno: GUI. Chybu nehlasi.
    explicit ImageStore(render::IRenderer& renderer);
    // Zrusi vsechny obrazky (textury se uvolni). Vlakno: GUI. Chybu nehlasi.
    ~ImageStore() override;
    ImageStore(const ImageStore&) = delete;
    ImageStore& operator=(const ImageStore&) = delete;

    // Popis u Images::load. Vlakno: GUI. Chyba: NotFound, Io, Format, Unsupported, Device.
    Result<view::ImageId> load(const std::string& path) override;
    // Popis u Images::create. Vlakno: GUI. Chyba: InvalidArgument, Device.
    Result<view::ImageId> create(const io::Image& image) override;
    // Popis u Images::update. Vlakno: GUI. Chyba: NotFound, InvalidArgument.
    Status update(view::ImageId id, const io::Image& image) override;
    // Popis u Images::release. Vlakno: GUI. Chybu nehlasi.
    void release(view::ImageId id) override;
    // Popis u Images::size. Vlakno: GUI. Chybu nehlasi.
    view::Vec size(view::ImageId id) const override;
    // Popis u Images::postUpdate. Vlakno: LIBOVOLNE, neblokuje. Chybu nehlasi.
    void postUpdate(view::ImageId id, std::shared_ptr<const io::Image> full_image) override;
    // Popis u Images::postRegion. Vlakno: LIBOVOLNE, neblokuje. Chybu nehlasi.
    void postRegion(view::ImageId id, PixelRect region, std::shared_ptr<const io::Image> part) override;
    // Popis u Images::version. Vlakno: GUI. Chybu nehlasi.
    uint64_t version(view::ImageId id) const override;
    // Popis u Images::setUploadBudget. Vlakno: GUI. Chybu nehlasi.
    void setUploadBudget(int max_megabytes_per_frame, float max_ms_per_frame) override;
    // Popis u Images::wrapTexture. Vlakno: GUI. Chyba: InvalidArgument.
    Result<view::ImageId> wrapTexture(render::TextureId texture) override;
    // Popis u Images::textureOf. Vlakno: GUI. Chybu nehlasi (nezname = neplatne).
    render::TextureId textureOf(view::ImageId id) const override;

    // Nahraje cekajici aktualizace v ramci rozpoctu. Vola okno jednou na zacatku snimku.
    // Vlakno: GUI. Chybu nehlasi (vadna aktualizace se zahodi a zapise do logu).
    UploadReport pumpUploads();
    // Pocet zivych obrazku. Vlakno: GUI. Chybu nehlasi.
    int count() const;

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace ithaca::gui
