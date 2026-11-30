#pragma once
// ============================================================================
//  Teil C: Post-Processing-Einstellungen (Bloom, Vignette, Color Correction).
//  Reine Daten + Klemmlogik ohne D3D, damit kopflos geprüft (tools/json_test.cpp)
//  und von Editor wie Spiel exakt gleich benutzt. Standard: alles aus, damit das
//  bisherige Bild unverändert bleibt (opt-in).
// ============================================================================

#include <algorithm>
#include <cmath>

namespace rune::gfx {

struct PostSettings {
    // C7 Bloom: helle Bereiche extrahieren, weichzeichnen, additiv beimischen.
    bool  bloom_on = false;
    float bloom_threshold = 0.70f;   // Helligkeit, ab der geblüht wird (0..1)
    float bloom_intensity = 0.65f;   // Stärke der Beimischung (0..2)

    // C9 Vignette: Randabdunklung.
    bool  vignette_on = false;
    float vignette_intensity = 0.55f; // Stärke der Abdunklung (0..1)
    float vignette_radius = 0.72f;    // ab diesem Radius beginnt es (0..1.5)
    float vignette_softness = 0.45f;  // Weichheit des Übergangs (0.05..1)

    // C10 Color Correction: Helligkeit/Kontrast/Sättigung/Temperatur.
    bool  color_on = false;
    float brightness = 0.0f;   // -1..1 (additiv)
    float contrast = 1.0f;     // 0..2 (um 0.5 skaliert)
    float saturation = 1.0f;   // 0..2 (0 = grau)
    float temperature = 0.0f;  // -1..1 (kühl .. warm)

    bool any() const { return bloom_on || vignette_on || color_on; }
};

inline float post_clamp(float v, float lo, float hi, float fallback) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}

// Liefert eine gültige Kopie (nicht-endliche/außerhalb liegende Werte werden
// auf den Standard bzw. Bereich gebracht). Der Renderer benutzt nur dies.
inline PostSettings post_sanitized(const PostSettings& s) {
    PostSettings r = s;
    r.bloom_threshold = post_clamp(s.bloom_threshold, 0.0f, 1.0f, 0.70f);
    r.bloom_intensity = post_clamp(s.bloom_intensity, 0.0f, 2.0f, 0.65f);
    r.vignette_intensity = post_clamp(s.vignette_intensity, 0.0f, 1.0f, 0.55f);
    r.vignette_radius = post_clamp(s.vignette_radius, 0.0f, 1.5f, 0.72f);
    r.vignette_softness = post_clamp(s.vignette_softness, 0.05f, 1.0f, 0.45f);
    r.brightness = post_clamp(s.brightness, -1.0f, 1.0f, 0.0f);
    r.contrast = post_clamp(s.contrast, 0.0f, 2.0f, 1.0f);
    r.saturation = post_clamp(s.saturation, 0.0f, 2.0f, 1.0f);
    r.temperature = post_clamp(s.temperature, -1.0f, 1.0f, 0.0f);
    return r;
}

} // namespace rune::gfx
