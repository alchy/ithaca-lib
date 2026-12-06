// @component render-tests
// @purpose   Test rendereru OpenGL 3.3 na skrytem okne: textury vsech formatu, nahrani oblasti, cil mimo obrazovku a jeho cteni, unik zdroju.
// @depends   render, render_api, io
// @thread    gui
//
// Test ma vlastni main(): kdyz v tomto prostredi nejde otevrit skryte okno s OpenGL 3.3 (stroj bez
// displeje), skonci kodem 77 a CTest ho oznaci jako preskoceny. Kontext vytvari primo SDL - vrstva
// render sama okno neotvira.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include <ithaca/io/image.h>
#include <ithaca/render/opengl.h>
#include <ithaca/render/renderer.h>

#include <SDL3/SDL.h>

#include <cstdio>
#include <memory>
#include <string>

using namespace ithaca;

namespace {

const int kSkipExitCode = 77;      // shodne se SKIP_RETURN_CODE v tests/render/CMakeLists.txt

// Skryte okno s kontextem OpenGL 3.3 core po dobu zivota objektu.
struct GlWindow {
    SDL_Window*   window = nullptr;
    SDL_GLContext context = nullptr;
    std::string   problem;

    GlWindow() {
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            problem = std::string("SDL_Init: ") + SDL_GetError();
            return;
        }
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
        window = SDL_CreateWindow("ithaca-lib render test", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        if (window == nullptr) {
            problem = std::string("SDL_CreateWindow: ") + SDL_GetError();
            return;
        }
        context = SDL_GL_CreateContext(window);
        if (context == nullptr) {
            problem = std::string("SDL_GL_CreateContext: ") + SDL_GetError();
            return;
        }
        SDL_GL_MakeCurrent(window, context);
    }
    ~GlWindow() {
        if (context) SDL_GL_DestroyContext(context);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
    }
    bool ok() const { return context != nullptr; }
    std::unique_ptr<render::IRenderer> renderer() {
        Result<std::unique_ptr<render::IRenderer>> created =
            render::createOpenGlRenderer(reinterpret_cast<render::GlLoader>(SDL_GL_GetProcAddress));
        REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
        return created.take();
    }
};

io::Image solid(int width, int height, io::PixelFormat format, uint8_t value) {
    io::Image image = io::makeImage(width, height, format);
    for (uint8_t& byte : image.pixels) byte = value;
    return image;
}

}  // namespace

TEST_CASE("OpenGL renderer: textury tri formatu, oblast, zmena rozmeru, pocitadla") {
    GlWindow gl;
    REQUIRE_MESSAGE(gl.ok(), gl.problem);
    std::unique_ptr<render::IRenderer> renderer = gl.renderer();

    const render::TextureId rgba = renderer->createTexture(solid(16, 8, io::PixelFormat::Rgba8, 255)).value();
    const render::TextureId rgb = renderer->createTexture(solid(5, 3, io::PixelFormat::Rgb8, 128)).value();      // lichy radek: zarovnani 1
    render::TextureOptions repeat;
    repeat.wrap = render::TextureWrap::Repeat;
    repeat.filter = render::TextureFilter::Nearest;
    const render::TextureId gray = renderer->createTexture(solid(7, 7, io::PixelFormat::Gray8, 40), repeat).value();
    CHECK(rgba.valid());
    CHECK(rgb.valid());
    CHECK(gray.valid());
    CHECK(renderer->stats().textures == 3);
    CHECK(renderer->stats().texture_bytes == 16u * 8u * 4u + 5u * 3u * 3u + 7u * 7u);
    CHECK(renderer->textureSize(rgb).width == 5);
    CHECK(render::nativeTextureHandle(*renderer, rgba) != 0);
    CHECK(render::nativeTextureHandle(*renderer, render::TextureId{9999}) == 0);

    CHECK(renderer->updateTextureRegion(rgba, 4, 2, solid(8, 4, io::PixelFormat::Rgba8, 0)).ok());
    CHECK(renderer->updateTextureRegion(rgba, 12, 2, solid(8, 4, io::PixelFormat::Rgba8, 0)).code == ErrorCode::InvalidArgument);
    CHECK(renderer->updateTextureRegion(rgba, 0, 0, solid(2, 2, io::PixelFormat::Rgb8, 0)).code == ErrorCode::InvalidArgument);
    CHECK(renderer->updateTexture(rgba, solid(32, 32, io::PixelFormat::Rgba8, 9)).ok());       // novy rozmer pod stejnym cislem
    CHECK(renderer->textureSize(rgba).width == 32);
    CHECK(renderer->updateTexture(render::TextureId{9999}, solid(2, 2, io::PixelFormat::Rgba8, 0)).code == ErrorCode::NotFound);
    CHECK(renderer->createTexture(io::Image{}).error().code == ErrorCode::InvalidArgument);
    CHECK(renderer->stats().uploads == 5);

    renderer->destroyTexture(rgba);
    renderer->destroyTexture(rgb);
    renderer->destroyTexture(gray);
    renderer->destroyTexture(gray);                    // podruhe se ignoruje
    CHECK(renderer->stats().textures == 0);
    CHECK(renderer->stats().texture_bytes == 0);
}

TEST_CASE("OpenGL renderer: cil mimo obrazovku se vymaze barvou a precte zpet") {
    GlWindow gl;
    REQUIRE_MESSAGE(gl.ok(), gl.problem);
    std::unique_ptr<render::IRenderer> renderer = gl.renderer();

    const Result<render::TargetId> created = renderer->createTarget(40, 20, true);
    REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
    const render::TargetId target = created.value();
    CHECK(renderer->stats().targets == 1);
    CHECK(renderer->stats().textures == 0);            // textura cile se mezi textury nepocita
    CHECK(renderer->targetTexture(target).valid());

    const float orange[4] = {1.f, 0.5f, 0.f, 1.f};
    CHECK(renderer->beginTarget(target, orange).ok());
    CHECK(renderer->beginTarget(target, orange).code == ErrorCode::Busy);
    renderer->setViewport(0, 0, 20, 20);              // polovina cile = jedno oko
    renderer->setBlend(render::BlendMode::Alpha);
    renderer->setDepthTest(true);
    renderer->setDepthTest(false);
    renderer->setBlend(render::BlendMode::None);
    renderer->endTarget();

    Result<io::Image> image = renderer->readTarget(target);
    REQUIRE_MESSAGE(image.ok(), errorText(image.error()));
    CHECK(image.value().width == 40);
    CHECK(image.value().height == 20);
    const uint8_t* first = image.value().pixels.data();
    const uint8_t* last = &image.value().pixels[image.value().pixels.size() - 4];
    CHECK(first[0] == 255);
    CHECK(first[1] >= 127);
    CHECK(first[1] <= 128);
    CHECK(first[2] == 0);
    CHECK(last[0] == 255);
    CHECK(last[3] == 255);

    CHECK(renderer->resizeTarget(target, 8, 8).ok());
    const float blue[4] = {0.f, 0.f, 1.f, 1.f};
    CHECK(renderer->beginTarget(target, blue).ok());
    renderer->endTarget();
    image = renderer->readTarget(target);
    REQUIRE(image.ok());
    CHECK(image.value().width == 8);
    CHECK(image.value().pixels[2] == 255);

    // Snimek na obrazovku cil uzavre a nespadne ani u skryteho okna.
    const float black[4] = {0.f, 0.f, 0.f, 1.f};
    renderer->beginFrame(64, 64, black);

    renderer->destroyTexture(renderer->targetTexture(target));    // texturu cile nejde zrusit zvlast
    CHECK(renderer->targetTexture(target).valid());
    CHECK(renderer->readTarget(target).ok());
    renderer->destroyTarget(target);
    CHECK(renderer->stats().targets == 0);
    CHECK(renderer->readTarget(target).error().code == ErrorCode::NotFound);
    CHECK(renderer->createTarget(0, 4, false).error().code == ErrorCode::InvalidArgument);
}

int main(int argc, char** argv) {
    {
        GlWindow probe;
        if (!probe.ok()) {
            std::printf("PRESKOCENO: v tomto prostredi nejde otevrit okno s OpenGL 3.3 (%s).\n", probe.problem.c_str());
            std::printf("Test s oknem potrebuje displej; na stroji s displejem musi projit.\n");
            return kSkipExitCode;
        }
    }
    doctest::Context context(argc, argv);
    return context.run();
}
