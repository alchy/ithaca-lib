// @component gui
// @purpose   2D renderer nad Direct3D 11 (implementace render::IRenderer pro Windows EmbeddedView) a pomocny pristup k RTV offscreen cile.
// @depends   core, io, render_api
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui. Nevnasi do volajiciho <d3d11.h> - pouziva jen dopredne deklarace
// rozhrani COM (stejne jako imgui_impl_dx11.h). Implementace lezi v d3d11_renderer.cpp a preklada
// se jen na Windows (_WIN32).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/render/renderer.h>

#include <memory>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;

namespace ithaca::gui {

// Vytvori 2D renderer nad existujicim zarizenim a kontextem Direct3D 11. Renderer si prida vlastni
// COM reference (AddRef), takze zarizeni a kontext mohou byt sdileny s hostitelem (EmbeddedView).
// Vlakno: GUI. Chyba: InvalidArgument (device nebo context je nullptr).
Result<std::unique_ptr<render::IRenderer>> createD3D11Renderer(ID3D11Device* device,
                                                               ID3D11DeviceContext* context);

// Vrati ID3D11RenderTargetView* offscreen cile `id` (nebo nullptr, pokud `r` neni D3D11Renderer
// nebo `id` neexistuje). Nevydava vlastnictvi (platne do resizeTarget / destroyTarget).
// Pouziva EmbeddedView::captureFrame() k vykresleni ImGui_ImplDX11_RenderDrawData primo do cile.
// Vlakno: GUI. Chybu nehlasi.
ID3D11RenderTargetView* d3d11TargetRtv(render::IRenderer& r, render::TargetId id);

}  // namespace ithaca::gui
