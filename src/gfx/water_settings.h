// Teil C (C6): Wasser/Reflections. Portable Einstellungen + Klemmlogik ohne
// D3D, damit kopflos geprüft (tools/json_test.cpp). Standard: aus, damit das
// bisherige Bild unverändert bleibt (opt-in).
//
// Die Wasserfläche reflektiert den prozeduralen Himmel (Verlauf + Sonnenglanz)
// Fresnel-gewichtet und mischt die Wasserfarbe bei; Wellen stören die Normale
// zeitanimiert. Das ist der dominante Anteil einer Wasserreflexion.
#pragma once

#include <cmath>
#include <cstdint>

#include "math/math.h"

namespace rune::gfx {

// C6 (planar): Spiegelmatrix an der Ebene y=height, Zeilenvektor-Konvention
// (punkt * R). Ein Punkt auf der Ebene bleibt fix, darüber/unter wird gespiegelt.
inline math::Mat4 water_reflection_matrix(float height) {
    math::Mat4 r = math::identity();
    r.m[5] = -1.0f;
    r.m[13] = 2.0f * height;
    return r;
}

// Spiegel-View-Projection: erst Welt an der Ebene spiegeln, dann normale VP.
inline math::Mat4 water_reflect_view_proj(const math::Mat4& view_proj, float height) {
    return math::mul(water_reflection_matrix(height), view_proj);
}

struct WaterSettings {
    bool         on = false;
    float        height = 0.0f;          // Welt-Y der Oberfläche (-200..200)
    std::uint32_t color = 0x2A6E8F;      // Wasserfarbe (RGB)
    float        reflectivity = 0.7f;    // Stärke der Spiegelung (0..1)
    float        waves = 0.5f;           // Wellenstärke (0..1)
    float        alpha = 0.85f;          // Deckkraft (0.3..1)

    bool any() const { return on; }
};

inline float water_clamp(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v)) return fallback;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

inline WaterSettings water_sanitized(WaterSettings s) {
    WaterSettings r = s;
    r.height = water_clamp(s.height, -200.0f, 200.0f, 0.0f);
    r.color = s.color & 0xFFFFFF;
    r.reflectivity = water_clamp(s.reflectivity, 0.0f, 1.0f, 0.7f);
    r.waves = water_clamp(s.waves, 0.0f, 1.0f, 0.5f);
    r.alpha = water_clamp(s.alpha, 0.3f, 1.0f, 0.85f);
    return r;
}

} // namespace rune::gfx
