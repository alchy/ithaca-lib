// @component gui
// @purpose   Vnitrni 2D Metal renderer (IRenderer) pro EmbeddedView na macOS bez SDL a OpenGL.
// @depends   core, io, render_api
// @thread    gui
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>

#include <memory>

namespace ithaca::gui {

// Vytvori 2D Metal renderer nad existujicim id<MTLDevice> (predanym jako (__bridge void*)device).
// Vlakno: GUI. Chyba: InvalidArgument (null device), Device (nelze vytvorit frontu prikazu).
Result<std::unique_ptr<render::IRenderer>> createMetalRenderer(void* mtl_device);

// Vrati (__bridge void*)id<MTLTexture> barevne textury offscreen cile `id` v MetalRendereru,
// nebo nullptr pro cizi renderer ci nezname cislo cile. Umoznuje EmbeddedView::captureFrame()
// vykreslit ImGui_ImplMetal_RenderDrawData primo do offscreen MTLTexture bez viditelneho NSWindow.
// Vlakno: GUI. Chybu nehlasi.
void* metalTargetTexture(render::IRenderer& r, render::TargetId id);

}  // namespace ithaca::gui
