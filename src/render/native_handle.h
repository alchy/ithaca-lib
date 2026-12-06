// @component render
// @purpose   Vnitrni rozhrani rendereru, ktere umi vydat cislo textury v grafickem API.
// @depends   render_api
// @thread    gui
//
// Vnitrni hlavicka vrstvy render. Verejna cesta je render::nativeTextureHandle (render/opengl.h).
#pragma once

#include <ithaca/render/renderer.h>

#include <cstdint>

namespace ithaca::render {

class INativeTextures {
public:
    virtual ~INativeTextures() = default;
    // Cislo textury v grafickem API (u OpenGL jmeno textury). Vlakno: GUI. Nezname cislo = 0.
    virtual uint64_t nativeHandle(TextureId id) const = 0;
};

}  // namespace ithaca::render
