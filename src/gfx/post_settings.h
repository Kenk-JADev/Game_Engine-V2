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

    // C12 Depth of Field: Unschärfe außerhalb der Fokusebene. Die Tiefe wird
    // als NDC-Anteil (0..1) gelesen; focus/range arbeiten in diesem Raum.
    bool  dof_on = false;
    float dof_focus = 0.5f;      // Fokustiefe (0..1)
    float dof_range = 0.15f;     // scharfer Bereich um den Fokus (0.001..1)
    float dof_intensity = 0.6f;  // maximale Unschärfe (0..1)

    // C8 Outline: Kantenerkennung über die Szene-Tiefe, dunkle Konturen.
    bool  outline_on = false;
    float outline_intensity = 0.7f;  // Abdunklung der Kante (0..1)
    float outline_threshold = 0.02f; // Tiefen-Sprung für eine Kante (0.0001..0.5)
    float outline_thickness = 1.0f;  // Kantenbreite in Pixeln (0.5..3)

    // C3 Ambient Occlusion (SSAO): Tiefe-basierte Kontaktverschattung.
    bool  ao_on = false;
    float ao_radius = 8.0f;      // Suchradius in Pixeln (1..32)
    float ao_intensity = 0.5f;   // Stärke der Abdunklung (0..1)
    float ao_bias = 0.05f;       // Mindest-Tiefenunterschied in Metern (0.001..1)
    float ao_range = 2.0f;       // Reichweite des Occluders in Metern (0.1..10)

    // C2 Kantenglättung (SMAA-Auftrag, umgesetzt als morphologisches FXAA):
    // glättet Silhouetten nach der Komposition. Braucht keine Lookup-Texturen.
    bool  smaa_on = false;
    float smaa_intensity = 1.0f;   // Mischung geglättet/Original (0..1)

    bool any() const { return bloom_on || vignette_on || color_on || dof_on || outline_on || ao_on || smaa_on; }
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
    r.dof_focus = post_clamp(s.dof_focus, 0.0f, 1.0f, 0.5f);
    r.dof_range = post_clamp(s.dof_range, 0.001f, 1.0f, 0.15f);
    r.dof_intensity = post_clamp(s.dof_intensity, 0.0f, 1.0f, 0.6f);
    r.outline_intensity = post_clamp(s.outline_intensity, 0.0f, 1.0f, 0.7f);
    r.outline_threshold = post_clamp(s.outline_threshold, 0.0001f, 0.5f, 0.02f);
    r.outline_thickness = post_clamp(s.outline_thickness, 0.5f, 3.0f, 1.0f);
    r.ao_radius = post_clamp(s.ao_radius, 1.0f, 32.0f, 8.0f);
    r.ao_intensity = post_clamp(s.ao_intensity, 0.0f, 1.0f, 0.5f);
    r.ao_bias = post_clamp(s.ao_bias, 0.001f, 1.0f, 0.05f);
    r.ao_range = post_clamp(s.ao_range, 0.1f, 10.0f, 2.0f);
    r.smaa_intensity = post_clamp(s.smaa_intensity, 0.0f, 1.0f, 1.0f);
    return r;
}

} // namespace rune::gfx
