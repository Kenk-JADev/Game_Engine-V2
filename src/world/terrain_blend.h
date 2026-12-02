#pragma once
// ============================================================================
//  B7: Weiche Boden-Übergänge statt harter Splat-Ränder.
//
//  Reine Rechnung ohne Win32/D3D, damit CI sie portabel prüfen kann
//  (tools/terrain_test.cpp). Das Gelände zeichnet pro Quad eine Atlas-Zelle.
//  Bisher entschied die Quad-Mitte hart über die Zelle: an einer Splat-Kante
//  sprang die Textur. Jetzt bekommt jeder Vertex zwei Zellen und ein Gewicht;
//  der Pixel-Shader mischt beide (siehe renderer.cpp, gParams/gBlend).
//
//  Regel: Für einen Punkt wird die OBERSTE Fläche gesucht, deren um die halbe
//  Übergangsbreite erweitertes Rechteck ihn enthält. Der Anteil dieser Fläche
//  wächst über die Kante hinweg weich von 0 auf 1 (smoothstep). Der Untergrund
//  ist die Zelle, die ohne diese Fläche (und ohne alle späteren) dort läge.
//  Punkte außerhalb jeder Übergangszone bleiben hart bei einer Zelle - das
//  spart Shader-Arbeit und hält die Fläche innen unverändert.
//
//  Bewusst unverändert: die Splat-Reihenfolge (später gewinnt), die Rückfall-
//  regel für unbekannte Texturnamen (Basis) und das Budget aus
//  terrain_check_splats. Ein Übergang kostet keine zusätzlichen Quads.
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "world/atlas.h"

namespace rune::world {

// Übergangsbreite in Metern. 0 = harte Kanten (altes Verhalten).
inline constexpr float TERRAIN_BLEND_DEFAULT = 0.75f;
inline constexpr float TERRAIN_BLEND_MAX = 8.0f;

inline float terrain_blend_width(float wanted) {
    if (!std::isfinite(wanted) || wanted <= 0.0f) return 0.0f;
    return std::min(wanted, TERRAIN_BLEND_MAX);
}

// Anteil der Auftragsfläche an einem Punkt: 0 ganz außerhalb, 1 ganz innerhalb,
// dazwischen ein weicher Übergang über `breite` Meter. `tiefe` ist der Abstand
// zur Rechteckkante (positiv innen, negativ außen).
inline float terrain_blend_weight(float tiefe, float breite) {
    if (!(breite > 0.0f) || !std::isfinite(tiefe)) return tiefe > 0.0f ? 1.0f : 0.0f;
    const float halb = breite * 0.5f;
    const float t = std::clamp((tiefe + halb) / breite, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);   // smoothstep
}

// Abstand eines Punkts zur Kante eines Splat-Rechtecks (innen positiv).
inline float terrain_splat_depth(float px, float pz, const SplatRect& s) {
    const float dx = std::min(px - s.x, s.x + s.w - px);
    const float dz = std::min(pz - s.z, s.z + s.h - pz);
    return std::min(dx, dz);
}

struct TerrainBlend {
    int cell_a = 0;      // Untergrund
    int cell_b = 0;      // Auftragsfläche
    float weight = 0.0f; // Anteil von cell_b (0..1)

    bool mixed() const { return weight > 0.0f && weight < 1.0f && cell_a != cell_b; }
};

// Zellenwahl ohne Mischung: letzter überdeckender Splat, sonst Basis. Ein
// unbekannter Name fällt auf die Basis zurück (wie generate_splat bisher).
// `bis` begrenzt die betrachteten Flächen (exklusiv) - damit lässt sich der
// Untergrund unter einer Fläche ausrechnen.
inline int terrain_cell_at(float px, float pz, int base_cell,
                           const std::vector<SplatRect>& splats, const AtlasInfo& atlas,
                           std::size_t bis) {
    const std::size_t cells = static_cast<std::size_t>(std::max(1, atlas.cols)) *
                              static_cast<std::size_t>(std::max(1, atlas.rows));
    int cell = base_cell;
    const std::size_t ende = std::min(bis, splats.size());
    for (std::size_t i = 0; i < ende; ++i) {
        const SplatRect& s = splats[i];
        if (!(px >= s.x && px < s.x + s.w && pz >= s.z && pz < s.z + s.h)) continue;
        const auto c = atlas.cell_of.find(s.tex);
        cell = c != atlas.cell_of.end() && c->second >= 0 &&
               static_cast<std::size_t>(c->second) < cells ? c->second : base_cell;
    }
    return cell;
}

// Die zwei Zellen und das Gewicht für einen Punkt. Ohne Übergangsbreite ist
// das Ergebnis hart (weight 0 oder 1, cell_a == cell_b) und entspricht genau
// der bisherigen Quad-Mitten-Entscheidung.
inline TerrainBlend terrain_blend_at(float px, float pz, int base_cell,
                                     const std::vector<SplatRect>& splats,
                                     const AtlasInfo& atlas, float breite) {
    TerrainBlend out;
    const int hart = terrain_cell_at(px, pz, base_cell, splats, atlas, splats.size());
    out.cell_a = hart;
    out.cell_b = hart;
    out.weight = 0.0f;
    const float band = terrain_blend_width(breite);
    if (!(band > 0.0f) || !std::isfinite(px) || !std::isfinite(pz)) return out;

    const std::size_t cells = static_cast<std::size_t>(std::max(1, atlas.cols)) *
                              static_cast<std::size_t>(std::max(1, atlas.rows));
    const float halb = band * 0.5f;
    // Die OBERSTE Fläche in Reichweite gewinnt - dieselbe Reihenfolge wie hart.
    for (std::size_t i = splats.size(); i > 0; --i) {
        const SplatRect& s = splats[i - 1];
        const float tiefe = terrain_splat_depth(px, pz, s);
        if (!(tiefe > -halb && tiefe < halb)) continue;   // außerhalb der Zone
        const auto c = atlas.cell_of.find(s.tex);
        const bool bekannt = c != atlas.cell_of.end() && c->second >= 0 &&
                             static_cast<std::size_t>(c->second) < cells;
        const int oben = bekannt ? c->second : base_cell;
        const int unten = terrain_cell_at(px, pz, base_cell, splats, atlas, i - 1);
        if (oben == unten) continue;   // gleiche Textur: nichts zu mischen
        out.cell_a = unten;
        out.cell_b = oben;
        out.weight = terrain_blend_weight(tiefe, band);
        return out;
    }
    return out;
}

} // namespace rune::world
