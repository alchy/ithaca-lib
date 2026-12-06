// @component render
// @purpose   Tovarna rendereru nad OpenGL 3.3 core a cislo textury pro kreslici backend rozhrani.
// @depends   core, render_api
// @thread    gui
//
// Hlavicka neobsahuje zadny typ OpenGL. Kontext OpenGL 3.3 core vytvari okno (vrstva gui pres SDL);
// renderer ho jen pouziva na vlakne, kde je kontext aktivni.
//
// Platformy: macOS pouziva systemove hlavicky OpenGL (zavadec funkci neni potreba, `loader` se
// ignoruje). Jinde (Windows, Linux) se funkce nacitaji zavadecem glad z 3rd-party pres `loader`
// (u SDL: SDL_GL_GetProcAddress) - tato vetev je NEOVERENA, viz docs/api/render.md.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/render/renderer.h>

#include <cstdint>
#include <memory>

namespace ithaca::render {

// Ukazatel na funkci grafickeho API a funkce, ktera ho najde podle jmena (napr. "glGenTextures").
using GlFunction = void (*)();
using GlLoader = GlFunction (*)(const char* name);

// Vytvori renderer nad PRAVE AKTIVNIM kontextem OpenGL 3.3 core. Kontext musi zit dele nez
// renderer. Vlakno: GUI (vlastnik kontextu).
// Chyba: Device (funkce OpenGL nejdou nacist nebo je kontext starsi nez 3.3).
Result<std::unique_ptr<IRenderer>> createOpenGlRenderer(GlLoader loader);

// Nepruhledne cislo textury v grafickem API pro kreslici backend uzivatelskeho rozhrani (vrstva
// gui ho preda ImGui). U rendereru bez grafiky (render::MemoryRenderer) vraci hodnotu TextureId. Aplikace ho nepotrebuji.
// Vlakno: GUI. Chybu nehlasi (nezname cislo = 0).
uint64_t nativeTextureHandle(const IRenderer& renderer, TextureId id);

}  // namespace ithaca::render
