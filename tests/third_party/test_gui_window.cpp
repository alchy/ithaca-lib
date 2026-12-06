// @component third_party-tests
// @purpose   Smoke test SDL3 + OpenGL 3.3 core (glad) + Dear ImGui: skryte okno, pismo Inter, tri snimky.
// @depends   -
// @thread    gui
//
// Test ma vlastni main(): nejdriv zkusi, jestli v tomto prostredi vubec jde otevrit okno
// s OpenGL. Kdyz ne (stroj bez displeje, CI), skonci kodem 77 a CTest ho oznaci jako
// preskoceny. Jakmile okno otevrit jde, kazda dalsi chyba uz je skutecne selhani testu.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest.h>

#include <SDL3/SDL.h>
#include <glad/gl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <cstdio>
#include <string>

namespace {

const int kSkipExitCode = 77;  // shodne se SKIP_RETURN_CODE v tests/third_party/CMakeLists.txt
const int kWindowWidth = 320;
const int kWindowHeight = 240;

// Pozada SDL o kontext OpenGL 3.3 core (forward compatible - nutne na macOS).
void requestOpenGl33Core() {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
}

SDL_Window* createHiddenWindow() {
    return SDL_CreateWindow("ithaca-lib smoke test", kWindowWidth, kWindowHeight,
                            SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
}

// Zjisti, zda jde otevrit skryte okno s kontextem OpenGL. Pri neuspechu vrati duvod.
bool canOpenWindow(std::string& reason) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        reason = std::string("SDL_Init: ") + SDL_GetError();
        return false;
    }
    requestOpenGl33Core();
    SDL_Window* window = createHiddenWindow();
    if (window == nullptr) {
        reason = std::string("SDL_CreateWindow: ") + SDL_GetError();
        SDL_Quit();
        return false;
    }
    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (gl_context == nullptr) {
        reason = std::string("SDL_GL_CreateContext: ") + SDL_GetError();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return false;
    }
    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return true;
}

}  // namespace

TEST_CASE("gui: skryte okno, OpenGL 3.3 core, ImGui s pismem Inter, tri snimky") {
    // --- SDL3: okno a kontext ---
    REQUIRE(SDL_Init(SDL_INIT_VIDEO));
    requestOpenGl33Core();
    SDL_Window* window = createHiddenWindow();
    REQUIRE_MESSAGE(window != nullptr, SDL_GetError());
    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    REQUIRE_MESSAGE(gl_context != nullptr, SDL_GetError());
    REQUIRE(SDL_GL_MakeCurrent(window, gl_context));
    SDL_GL_SetSwapInterval(0);  // necekat na obnovu obrazovky, test ma byt rychly

    // --- glad: nacteni funkci OpenGL ---
    const int gl_version = gladLoadGL(SDL_GL_GetProcAddress);
    REQUIRE_MESSAGE(gl_version != 0, "gladLoadGL nenacetl OpenGL");
    const int gl_major = GLAD_VERSION_MAJOR(gl_version);
    const int gl_minor = GLAD_VERSION_MINOR(gl_version);
    const std::string renderer_name = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const std::string video_driver = SDL_GetCurrentVideoDriver();
    MESSAGE("OpenGL ", gl_major, ".", gl_minor, ", ", renderer_name, ", video: ", video_driver);
    const bool at_least_33 = (gl_major > 3) || (gl_major == 3 && gl_minor >= 3);
    REQUIRE(at_least_33);

    // --- Dear ImGui: kontext, pismo, backendy ---
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // test nesmi zapisovat imgui.ini

    const std::string font_path = std::string(ITHACA_TEST_FONTS_DIR) + "/Inter-Regular.ttf";
    const float font_size_px = 16.0f;
    ImFont* font = io.Fonts->AddFontFromFileTTF(font_path.c_str(), font_size_px);
    REQUIRE_MESSAGE(font != nullptr, "pismo nejde nacist: ", font_path);

    REQUIRE(ImGui_ImplSDL3_InitForOpenGL(window, gl_context));
    REQUIRE(ImGui_ImplOpenGL3_Init("#version 330 core"));

    // --- tri snimky ---
    const int frame_count = 3;
    int frames_done = 0;
    for (int frame = 0; frame < frame_count; ++frame) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Smoke test");
        ImGui::Text("ithaca-lib, snimek %d", frame);
        ImGui::Button("Tlacitko");
        ImGui::End();

        ImGui::Render();
        const ImDrawData* draw_data = ImGui::GetDrawData();
        REQUIRE(draw_data != nullptr);
        // Nove okno ImGui je prvni snimek skryte (meri si velikost), proto se seznam prikazu
        // kontroluje az na poslednim snimku.
        if (frame == frame_count - 1) {
            CHECK(draw_data->CmdListsCount > 0);
            CHECK(draw_data->TotalVtxCount > 0);
        }

        glViewport(0, 0, static_cast<GLsizei>(io.DisplaySize.x), static_cast<GLsizei>(io.DisplaySize.y));
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        CHECK(SDL_GL_SwapWindow(window));
        CHECK(glGetError() == static_cast<GLenum>(GL_NO_ERROR));
        ++frames_done;
    }
    CHECK(frames_done == frame_count);
    CHECK(io.DisplaySize.x == static_cast<float>(kWindowWidth));
    CHECK(io.DisplaySize.y == static_cast<float>(kWindowHeight));
    CHECK(font->IsLoaded());
    CHECK(io.Fonts->IsBuilt());  // atlas pisma je sestaveny a nahrany jako textura
    CHECK(ImGui::GetFrameCount() == frame_count);

    // --- ciste ukonceni v opacnem poradi ---
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    CHECK(SDL_GL_DestroyContext(gl_context));
    SDL_DestroyWindow(window);
    SDL_Quit();
}

int main(int argc, char** argv) {
    std::string reason;
    if (!canOpenWindow(reason)) {
        std::printf("PRESKOCENO: v tomto prostredi nejde otevrit okno s OpenGL 3.3 (%s).\n", reason.c_str());
        std::printf("Test s oknem potrebuje displej; na stroji s displejem musi projit.\n");
        return kSkipExitCode;
    }
    doctest::Context context(argc, argv);
    return context.run();
}
