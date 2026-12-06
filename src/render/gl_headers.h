// @component render
// @purpose   Jedine misto, kde se vkladaji hlavicky OpenGL 3.3 core (macOS systemove, jinde glad).
// @depends   -
// @thread    gui
//
// Vnitrni hlavicka vrstvy render - neni na vkladaci ceste aplikaci.
#pragma once

#if defined(__APPLE__)
    // OpenGL je na macOS oznacene jako zastarale; knihovna ho presto pouziva (rozhodnuti: OpenGL 3.3).
    #ifndef GL_SILENCE_DEPRECATION
        #define GL_SILENCE_DEPRECATION
    #endif
    #include <OpenGL/gl3.h>
    #define ITHACA_RENDER_USES_GLAD 0
#else
    // Windows a ostatni: zavadec glad z 3rd-party (WGL / GLX kontext dodava SDL). NEOVERENO.
    #include <glad/gl.h>
    #define ITHACA_RENDER_USES_GLAD 1
#endif
