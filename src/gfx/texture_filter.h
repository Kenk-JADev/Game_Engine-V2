// Teil C (C4): Textur-Filterung + Mip-Level. Portable, kein D3D.
//
// Opt-in: Standard mode = 0 (Point, Retro-Look) entspricht dem bisherigen
// Sampler. Höhere Modi schalten lineare/anisotrope Filterung; dafür erzeugt
// der Renderer eine volle Mip-Kette. Die Werte werden geklemmt, damit ein
// Tippfehler im Spiel-Skript nie einen ungültigen D3D-Sampler erzeugt.
#pragma once

#include <cmath>

namespace rune::gfx {

// Filter-Modi (Reihenfolge stabil, wird als int in Ruby/JSON geführt).
//   0 = Point      (harte Texel, Retro)
//   1 = Bilinear   (linear in der Ebene, harte Mip-Stufen)
//   2 = Trilinear  (linear + lineare Mip-Übergänge)
//   3 = Anisotrop  (richtungsabhängig, scharf auf schrägen Flächen)
struct TextureFilterSettings {
    int   mode = 0;
    int   anisotropy = 8;     // nur für mode 3, 1..16
    float lod_bias = 0.0f;    // Mip-Vorzug, -3..3 (negativ = schärfer)

    bool operator==(const TextureFilterSettings& o) const {
        return mode == o.mode && anisotropy == o.anisotropy && lod_bias == o.lod_bias;
    }
};

inline int tex_filter_clamp_int(int v, int lo, int hi, int fallback) {
    if (v < lo || v > hi) return fallback;
    return v;
}

inline float tex_filter_clamp(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v)) return fallback;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// Liefert eine gültige Kopie: unbekannter mode -> 0, Anisotropie 1..16,
// LOD-Bias -3..3. NaN/Inf -> Standard.
inline TextureFilterSettings texture_filter_sanitized(TextureFilterSettings s) {
    TextureFilterSettings out;
    out.mode = tex_filter_clamp_int(s.mode, 0, 3, 0);
    // Anisotropie an die Grenzen klemmen (nicht auf den Standard zurückfallen).
    out.anisotropy = s.anisotropy < 1 ? 1 : s.anisotropy > 16 ? 16 : s.anisotropy;
    out.lod_bias = tex_filter_clamp(s.lod_bias, -3.0f, 3.0f, 0.0f);
    return out;
}

// Ob der Modus eine Mip-Kette braucht (Trilinear/Anisotrop). Point/Bilinear
// kommen mit einer Ebene aus, nutzen Mips aber falls vorhanden.
inline bool tex_filter_needs_mips(int mode) {
    return mode == 2 || mode == 3;
}

} // namespace rune::gfx
