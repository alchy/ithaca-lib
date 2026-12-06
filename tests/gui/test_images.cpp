// @component gui-tests
// @purpose   Test fronty aktualizaci obrazku bez okna: slucovani, rozpocet nahravani po pruzich, oblasti, zmena rozmeru, jine vlakno.
// @depends   gui, io, testkit
// @thread    gui
#include <doctest.h>

#include <ithaca/gui/images.h>
#include <ithaca/io/image.h>
#include <ithaca/testkit/fake_renderer.h>

#include <memory>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Obrazek RGBA vyplneny jednou hodnotou.
std::shared_ptr<const io::Image> solid(int width, int height, uint8_t value) {
    auto image = std::make_shared<io::Image>(io::makeImage(width, height, io::PixelFormat::Rgba8));
    for (uint8_t& byte : image->pixels) byte = value;
    return image;
}

// Prvni bajt textury obrazku (co je skutecne nahrano).
uint8_t firstByte(const testkit::FakeRenderer& renderer, const gui::ImageStore& images, view::ImageId id) {
    const io::Image* pixels = renderer.pixelsOf(images.textureOf(id));
    return pixels ? pixels->pixels[0] : 0;
}

}  // namespace

TEST_CASE("obrazky: vytvoreni, okamzita zmena, zruseni a unik zdroju") {
    testkit::FakeRenderer renderer;
    {
        gui::ImageStore images(renderer);
        const Result<view::ImageId> created = images.create(*solid(8, 8, 1));
        REQUIRE(created.ok());
        const view::ImageId id = created.value();
        CHECK(id.valid());
        CHECK(images.size(id).x == 8.f);
        CHECK(images.version(id) == 1);
        CHECK(images.update(id, *solid(4, 2, 9)).ok());
        CHECK(images.size(id).x == 4.f);
        CHECK(images.size(id).y == 2.f);
        CHECK(images.version(id) == 2);
        CHECK(images.update(view::ImageId{77}, *solid(4, 2, 9)).code == ErrorCode::NotFound);
        CHECK(images.create(io::Image{}).error().code == ErrorCode::InvalidArgument);

        const view::ImageId second = images.create(*solid(2, 2, 3)).value();
        CHECK(renderer.stats().textures == 2);
        images.release(second);
        CHECK(renderer.stats().textures == 1);
        CHECK(images.size(second).x == 0.f);
        CHECK(images.load("/nonexistent/ithaca-lib-test.png").error().code == ErrorCode::NotFound);
    }
    CHECK(renderer.stats().textures == 0);            // destruktor uvolnil zbytek
}

TEST_CASE("obrazky: novejsi cela aktualizace rusi starsi cekajici") {
    testkit::FakeRenderer renderer;
    gui::ImageStore images(renderer);
    const view::ImageId id = images.create(*solid(8, 8, 1)).value();
    renderer.clearCalls();

    // Sluzba publikuje rychleji, nez se kresli: tri cele aktualizace a mezi nimi oblast.
    images.postUpdate(id, solid(8, 8, 10));
    images.postRegion(id, {0, 0, 2, 2}, solid(2, 2, 99));
    images.postUpdate(id, solid(8, 8, 20));
    images.postUpdate(id, solid(8, 8, 30));
    CHECK(firstByte(renderer, images, id) == 1);       // do nahrani plati predchozi obsah

    const gui::UploadReport report = images.pumpUploads();
    CHECK(report.uploads == 1);                        // nahrala se jen posledni
    CHECK(report.pending == 0);
    CHECK(firstByte(renderer, images, id) == 30);
    CHECK(renderer.count("updateTexture") == 1);
    CHECK(renderer.count("updateTextureRegion") == 0);
    CHECK(images.version(id) == 2);
}

TEST_CASE("obrazky: velka aktualizace se nahrava po pruzich podle rozpoctu") {
    testkit::FakeRenderer renderer;
    gui::ImageStore images(renderer);
    // 1024 x 1024 RGBA = 4 MB; rozpocet 1 MB na snimek = 256 radku na snimek.
    const view::ImageId id = images.create(*solid(1024, 1024, 1)).value();
    images.setUploadBudget(1, 0.f);
    renderer.clearCalls();
    images.postUpdate(id, solid(1024, 1024, 50));

    int frames = 0;
    gui::UploadReport report;
    do {
        report = images.pumpUploads();
        ++frames;
        CHECK(report.bytes <= 1024u * 1024u);          // rozpocet snimku se neprekroci
        if (report.pending > 0) CHECK(images.version(id) == 1);   // verze roste az po poslednim pruhu
    } while (report.pending > 0 && frames < 20);
    CHECK(frames == 4);
    CHECK(renderer.count("updateTextureRegion") == 4);
    CHECK(renderer.count("updateTexture") == 0);
    CHECK(images.version(id) == 2);
    const io::Image* pixels = renderer.pixelsOf(images.textureOf(id));
    REQUIRE(pixels != nullptr);
    CHECK(pixels->pixels.front() == 50);
    CHECK(pixels->pixels.back() == 50);                // i posledni pruh je nahrany

    // Bez omezeni se totez nahraje jednim volanim.
    images.setUploadBudget(0, 0.f);
    renderer.clearCalls();
    images.postUpdate(id, solid(1024, 1024, 60));
    CHECK(images.pumpUploads().uploads == 1);
    CHECK(renderer.count("updateTexture") == 1);
}

TEST_CASE("obrazky: pruh vetsi nez rozpocet frontu nezasekne a oblasti jdou v poradi") {
    testkit::FakeRenderer renderer;
    gui::ImageStore images(renderer);
    const view::ImageId id = images.create(*solid(64, 64, 1)).value();
    images.setUploadBudget(1, 0.f);
    renderer.clearCalls();

    images.postRegion(id, {0, 0, 4, 4}, solid(4, 4, 11));
    images.postRegion(id, {0, 0, 2, 2}, solid(2, 2, 22));          // pozdejsi oblast prepise roh
    images.postRegion(id, {60, 60, 8, 8}, solid(8, 8, 33));        // presahuje obrazek: zahodi se
    images.postRegion(id, {0, 0, 4, 4}, solid(2, 2, 44));          // rozmer nesedi: zahodi se
    images.postUpdate(view::ImageId{999}, solid(2, 2, 55));        // neznamy obrazek: zahodi se
    const gui::UploadReport report = images.pumpUploads();
    CHECK(report.uploads == 2);
    CHECK(report.pending == 0);
    CHECK(firstByte(renderer, images, id) == 22);
    CHECK(images.version(id) == 3);

    // Zmena rozmeru: najednou, pod stejnym cislem obrazku.
    images.postUpdate(id, solid(32, 16, 70));
    CHECK(images.pumpUploads().uploads == 1);
    CHECK(images.size(id).x == 32.f);
    CHECK(images.size(id).y == 16.f);
    CHECK(firstByte(renderer, images, id) == 70);

    // Zruseny obrazek: cekajici aktualizace se zahodi.
    images.postUpdate(id, solid(32, 16, 80));
    images.release(id);
    CHECK(images.pumpUploads().uploads == 0);
    CHECK(renderer.stats().textures == 0);
}

TEST_CASE("obrazky: aktualizace odevzdane z jineho vlakna nahraje az vlakno GUI") {
    testkit::FakeRenderer renderer;
    gui::ImageStore images(renderer);
    const view::ImageId id = images.create(*solid(16, 16, 1)).value();
    renderer.clearCalls();

    std::vector<std::thread> workers;
    for (int worker = 0; worker < 3; ++worker) {
        workers.emplace_back([&images, id, worker] {
            for (int i = 0; i < 50; ++i) images.postUpdate(id, solid(16, 16, static_cast<uint8_t>(100 + worker)));
        });
    }
    for (std::thread& worker : workers) worker.join();
    CHECK(renderer.calls.empty());                     // pracovni vlakna renderer nevolala

    const gui::UploadReport report = images.pumpUploads();
    CHECK(report.uploads == 1);                        // 150 aktualizaci se slilo do jedne
    const uint8_t value = firstByte(renderer, images, id);
    CHECK(value >= 100);
    CHECK(value <= 102);
}
