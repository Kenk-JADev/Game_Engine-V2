#pragma once
// ============================================================================
//  Editor-Kamera ohne Win32/D3D: Perspektive und echte orthografische
//  Draufsicht. Rendering und Maus-Picking benutzen dieselbe Rechnung.
//
//  Bei Perspektive starten alle Strahlen am Kamerapunkt. Bei Orthografie hat
//  jedes Pixel einen eigenen Ursprung auf der Kameraebene; nur die Richtung
//  ist gemeinsam. Genau dieser Unterschied verhindert versetztes Picking.
// ============================================================================

#include "math/math.h"

#include <algorithm>
#include <cmath>

namespace rune::editor {

constexpr float EDITOR_ORTHO_MIN_HEIGHT = 4.0f;
constexpr float EDITOR_ORTHO_MAX_HEIGHT = 800.0f;
constexpr float EDITOR_ORTHO_DEFAULT_HEIGHT = 60.0f;

struct EditorViewRay {
    math::Vec3 origin{};
    math::Vec3 direction{0.0f, 0.0f, 1.0f};
};

inline float editor_ortho_height(float value) {
    if (!std::isfinite(value)) return EDITOR_ORTHO_DEFAULT_HEIGHT;
    return std::clamp(value, EDITOR_ORTHO_MIN_HEIGHT, EDITOR_ORTHO_MAX_HEIGHT);
}

// Ein positiver Radschritt zoomt hinein (kleinere sichtbare Weltspannweite).
inline float editor_ortho_zoom(float height, float wheel_steps) {
    if (!std::isfinite(wheel_steps)) return editor_ortho_height(height);
    return editor_ortho_height(editor_ortho_height(height) * std::pow(1.18f, -wheel_steps));
}

inline math::Vec3 editor_camera_forward(bool top_down, float yaw, float pitch) {
    if (top_down) return {0.0f, -1.0f, 0.0f};
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch),
            std::cos(yaw) * std::cos(pitch)};
}

// Senkrechter Blick braucht eine andere Oben-Referenz: Welt-Y waere parallel
// zur Blickrichtung und wuerde die Kamerabasis degenerieren lassen.
inline math::Vec3 editor_camera_up(bool top_down) {
    return top_down ? math::Vec3{0.0f, 0.0f, 1.0f} : math::Vec3{0.0f, 1.0f, 0.0f};
}

inline EditorViewRay editor_view_ray(bool top_down, const math::Vec3& camera,
                                     float yaw, float pitch, float ortho_height,
                                     float ndc_x, float ndc_y, float aspect) {
    const math::Vec3 forward = editor_camera_forward(top_down, yaw, pitch);
    const math::Vec3 up_reference = editor_camera_up(top_down);
    const math::Vec3 right = math::normalize(math::cross(up_reference, forward));
    const math::Vec3 up = math::cross(forward, right);
    const float safe_aspect = std::isfinite(aspect) && aspect > 1e-6f ? aspect : 1.0f;
    if (!top_down) {
        const float tangent = std::tan(math::PI / 6.0f); // 60 Grad vertikal
        return {camera, math::normalize(math::add(
            math::add(forward, math::scale(right, ndc_x * tangent * safe_aspect)),
            math::scale(up, ndc_y * tangent)))};
    }
    const float half_height = editor_ortho_height(ortho_height) * 0.5f;
    const math::Vec3 offset = math::add(
        math::scale(right, ndc_x * half_height * safe_aspect),
        math::scale(up, ndc_y * half_height));
    return {math::add(camera, offset), forward};
}

} // namespace rune::editor
