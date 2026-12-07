#pragma once
// ============================================================================
//  Zeichenbefehle als reine PODs (portabel, ohne Windows/D3D).
//
//  Herausgelöst aus gfx/renderer.h, damit Sortier-/Sichtbarkeitslogik
//  (gfx/draw_batch.h) und die Modell-Optimierung kopflos getestet werden
//  können. Der Renderer benutzt weiterhin dieselben Namen und Felder.
// ============================================================================

#include <cstdint>

#include "math/math.h"

namespace rune::gfx {

// Eine Box (Würfel-Mesh des Renderers) mit Welt-Transform.
struct DrawCmd {
    math::Vec3 pos;
    math::Vec3 size;
    math::Vec3 rot;
    math::Vec4 color;
    int        tex;   // Index in die Texturliste, -1 = untexturiert
    float      tile;  // Kachelgrösse in Metern (<=0: UV wie geliefert)
};

// C5: eine platzierte Modell-Instanz (Mesh-ID + Welt-Transform).
struct MeshCmd {
    int        mesh;  // Index in die Mesh-Liste
    math::Vec3 pos;
    math::Vec3 size;
    math::Vec3 rot;
    math::Vec4 color;
    int        tex;
    float      tile;
};

} // namespace rune::gfx
