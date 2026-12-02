#pragma once

#include "math/math.h"

namespace rune::gfx {

// Das Terrain und der Renderer teilen sich dieses Format. Es hat keine
// Win32-Abhängigkeit, damit die echte Geländegenerierung kopflos testbar ist.
struct MeshVertex {
    math::Vec3 pos;
    math::Vec3 nrm;
    math::Vec3 col;
    float      uv[2];
    // B7: weiche Boden-Übergänge. uv2 ist die zweite Atlas-Zelle, blend der
    // Anteil davon (0 = nur uv, 1 = nur uv2). Für Nicht-Gelände-Meshes bleibt
    // beides null und der Shader nimmt den alten Weg (ein Abgriff).
    float      uv2[2] = {0.0f, 0.0f};
    float      blend = 0.0f;
};

} // namespace rune::gfx
