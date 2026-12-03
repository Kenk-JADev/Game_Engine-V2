#pragma once
// Etappe 34: Werkzeuge Verschieben, Boden malen, Höhe malen verbessert.
// Reine Rechenlogik ohne Win32/Renderer, kopflos getestet (json_test.cpp).
//
//  - Pinselstriche: Malen/Höhe bei gedrückter Maus entlang des Wegs, mit
//    Mindestabstand zwischen zwei Stempeln (kein Budget-Verbrauch durch
//    hunderte gleiche Einträge) und EINEM Undo-Schritt pro Strich.
//  - Sichtbare Pinselform: Ring für den runden Höhenpinsel, Rahmen für den
//    quadratischen Bodenpinsel, lokales Raster um den Cursor.
//  - Marker (Events/NPCs) ziehen mit Rasterfang wie Objekte.

#include <algorithm>
#include <cmath>
#include <vector>

namespace rune::editor {

struct BrushPoint {
    float x = 0.0f, z = 0.0f;
};

inline bool brush_finite(float v) { return std::isfinite(v) && std::fabs(v) <= 1.0e6f; }

// Auf das Raster runden (wie splat_edit/height_edit es intern tun).
inline float brush_snap(float v, float grid) {
    if (!brush_finite(v)) return 0.0f;
    if (!(grid > 0.0f) || !std::isfinite(grid)) return v;
    return std::round(v / grid) * grid;
}

// Abstand zwischen zwei Stempeln eines Strichs: halbe Pinselgröße (beim
// Höhenpinsel = sein Radius, beim Bodenpinsel = halbe Kante), nie kleiner
// als eine Rasterzelle. So überlappen die Stempel lückenlos.
inline float brush_stroke_spacing(float brush_size, float grid) {
    const float g = (grid > 0.0f && std::isfinite(grid)) ? grid : 1.0f;
    const float s = (brush_size > 0.0f && std::isfinite(brush_size)) ? brush_size : g;
    return std::max(g, s * 0.5f);
}

// Radius des Höhenpinsels wie height_edit: max(Raster, Pinselgröße/2).
inline float brush_height_radius(float brush_size, float grid) {
    return brush_stroke_spacing(brush_size, grid);
}

// Neuer Stempel nötig? Vergleicht die GERASTERTEN Mittelpunkte, damit
// kleine Mausbewegungen innerhalb derselben Zelle nichts doppelt anlegen.
inline bool brush_stroke_should_stamp(const BrushPoint& last, const BrushPoint& now,
                                      float spacing, float grid) {
    if (!brush_finite(now.x) || !brush_finite(now.z)) return false;
    const float lx = brush_snap(last.x, grid), lz = brush_snap(last.z, grid);
    const float nx = brush_snap(now.x, grid), nz = brush_snap(now.z, grid);
    if (lx == nx && lz == nz) return false;
    const float dx = nx - lx, dz = nz - lz;
    return std::sqrt(dx * dx + dz * dz) + 1e-4f >= spacing;
}

// Gelände-Neuaufbau während des Strichs drosseln (ms seit letztem Aufbau).
constexpr unsigned BRUSH_REGEN_INTERVAL_MS = 60;

inline bool brush_regen_due(unsigned long long now_ms, unsigned long long last_ms) {
    return now_ms < last_ms || now_ms - last_ms >= BRUSH_REGEN_INTERVAL_MS;
}

// Punkte auf einem Kreis (Ring-Vorschau des Höhenpinsels). Anzahl wächst
// mit dem Radius, begrenzt auf 16..64 Segmente.
inline std::vector<BrushPoint> brush_ring_points(float cx, float cz, float radius) {
    std::vector<BrushPoint> out;
    if (!brush_finite(cx) || !brush_finite(cz) || !(radius > 0.0f) || !brush_finite(radius)) return out;
    const int count = std::clamp(static_cast<int>(radius * 4.0f), 16, 64);
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(count);
        out.push_back({cx + std::cos(a) * radius, cz + std::sin(a) * radius});
    }
    return out;
}

// Linien eines lokalen Rasters um den Cursor: je Richtung `cells` Zellen.
// Jede Linie als Start/Ende. Bei sehr feinem Raster (unter 0,25 m) leer,
// damit die Ansicht nicht zugekleistert wird.
struct BrushLine {
    BrushPoint a, b;
};

inline std::vector<BrushLine> brush_grid_lines(float cx, float cz, float grid, int cells) {
    std::vector<BrushLine> out;
    if (!(grid >= 0.25f) || !std::isfinite(grid) || cells <= 0 || cells > 32 ||
        !brush_finite(cx) || !brush_finite(cz)) return out;
    const float ox = brush_snap(cx, grid), oz = brush_snap(cz, grid);
    const float half = grid * static_cast<float>(cells);
    for (int i = -cells; i <= cells; ++i) {
        const float o = grid * static_cast<float>(i);
        out.push_back({{ox + o, oz - half}, {ox + o, oz + half}}); // entlang z
        out.push_back({{ox - half, oz + o}, {ox + half, oz + o}}); // entlang x
    }
    return out;
}

// Marker ziehen: Zielposition mit Rasterfang. Solange die Bewegung unter
// einer halben Zelle bleibt, bleibt der Startwert exakt erhalten (wie
// object_drag_prepare), damit ein Klick ohne Bewegung nichts verändert.
// double, nicht float: Der unveränderte Startwert muss BITGENAU erhalten
// bleiben, sonst würde 3.3 still zu 3.2999999… umgeschrieben.
inline double brush_drag_axis(double start, double delta, double grid) {
    if (!std::isfinite(start) || !std::isfinite(delta)) return start;
    if (!(grid > 0.0) || !std::isfinite(grid)) return start + delta;
    if (std::round(delta / grid) == 0.0) return start;
    return std::round((start + delta) / grid) * grid;
}

// Pfeiltasten: Objekt um eine Rasterzelle schieben (ebenfalls gerastert).
inline float brush_nudge(double value, int direction, double grid) {
    const double g = (grid > 0.0 && std::isfinite(grid)) ? grid : 1.0;
    if (!std::isfinite(value) || direction == 0) return static_cast<float>(value);
    return static_cast<float>(std::round(value / g) * g + (direction > 0 ? g : -g));
}

// ---------------------------------------------------------------- B2: Formen
// XP hat Zeichenwerkzeuge (Stift/Rechteck/Ellipse/Füllen). Für Boden und Höhe
// heißt das: beim Ziehen eine Form aufspannen und beim Loslassen EINmalig
// füllen - ein Undo-Schritt, wie beim Pinselstrich. Die Rechnung steht hier,
// damit sie kopflos geprüft ist (json_test.cpp).

enum class BrushShape { Pen = 0, Rect = 1, Ellipse = 2, Fill = 3 };

inline bool brush_shape_is_area(BrushShape shape) {
    return shape == BrushShape::Rect || shape == BrushShape::Ellipse;
}

inline bool brush_shape_is_fill(BrushShape shape) {
    return shape == BrushShape::Fill;
}

// Werkzeugname für Statuszeile/Tooltip (deutsch, wie XP-Begriffe).
inline const char* brush_shape_name(BrushShape shape) {
    switch (shape) {
    case BrushShape::Rect:    return "Rechteck";
    case BrushShape::Ellipse: return "Ellipse";
    case BrushShape::Fill:    return "Füllen";
    case BrushShape::Pen:     break;
    }
    return "Stift";
}

// Stempelmittelpunkte einer Form. Anfang/Ende sind die beiden Ziehecken;
// die Form wächst um die halbe Pinselgröße, damit der Rand mitgemalt wird.
// Reihenfolge: Zeilen entlang x, dann z - bestimmbar und damit testbar.
// max_stamps schützt das Splat-Budget vor riesigen Zügen.
inline std::vector<BrushPoint> brush_shape_stamps(BrushShape shape, const BrushPoint& a,
                                                  const BrushPoint& b, float brush_size,
                                                  float grid, int max_stamps = 4096) {
    std::vector<BrushPoint> out;
    if (!brush_finite(a.x) || !brush_finite(a.z) || !brush_finite(b.x) || !brush_finite(b.z))
        return out;
    const float g = (grid > 0.0f && std::isfinite(grid)) ? grid : 1.0f;
    const float step = brush_stroke_spacing(brush_size, g);
    const float half = std::max(g, brush_size) * 0.5f;
    const float x0 = brush_snap(std::min(a.x, b.x) - half, g);
    const float x1 = brush_snap(std::max(a.x, b.x) + half, g);
    const float z0 = brush_snap(std::min(a.z, b.z) - half, g);
    const float z1 = brush_snap(std::max(a.z, b.z) + half, g);
    if (!brush_finite(x0) || !brush_finite(x1) || !brush_finite(z0) || !brush_finite(z1))
        return out;
    if (shape == BrushShape::Pen || shape == BrushShape::Fill) {
        out.push_back({brush_snap(b.x, g), brush_snap(b.z, g)});
        return out;
    }
    const float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f;
    const float rx = std::max(g * 0.5f, (x1 - x0) * 0.5f);
    const float rz = std::max(g * 0.5f, (z1 - z0) * 0.5f);
    const int limit = std::max(1, max_stamps);
    // Besuchsgrenze: eine sehr dünne Ellipse über eine riesige Fläche könnte
    // sonst Millionen Zellen prüfen, ohne einen Stempel zu setzen.
    int besucht = 0;
    const int besuch_limit = 200000;
    for (float z = z0; z <= z1 + g * 0.5f; z += step) {
        for (float x = x0; x <= x1 + g * 0.5f; x += step) {
            if (++besucht > besuch_limit) return out;
            if (shape == BrushShape::Ellipse) {
                const float dx = (x - cx) / rx, dz = (z - cz) / rz;
                // Kleine Toleranz, damit die Randzellen einer Ellipse nicht
                // durch Rundungsfehler wegfallen.
                if (dx * dx + dz * dz > 1.02f) continue;
            }
            out.push_back({brush_snap(x, g), brush_snap(z, g)});
            if (static_cast<int>(out.size()) >= limit) return out;
        }
    }
    return out;
}

// Umriss der Form für die Vorschau im Viewport: geschlossener Zug von
// Eckpunkten (Rechteck) bzw. Polygonzug (Ellipse). Leer beim Stift.
inline std::vector<BrushPoint> brush_shape_outline(BrushShape shape, const BrushPoint& a,
                                                   const BrushPoint& b, float brush_size,
                                                   float grid) {
    std::vector<BrushPoint> out;
    if (shape == BrushShape::Pen || shape == BrushShape::Fill) return out;
    if (!brush_finite(a.x) || !brush_finite(a.z) || !brush_finite(b.x) || !brush_finite(b.z))
        return out;
    const float g = (grid > 0.0f && std::isfinite(grid)) ? grid : 1.0f;
    const float half = std::max(g, brush_size) * 0.5f;
    const float x0 = brush_snap(std::min(a.x, b.x) - half, g);
    const float x1 = brush_snap(std::max(a.x, b.x) + half, g);
    const float z0 = brush_snap(std::min(a.z, b.z) - half, g);
    const float z1 = brush_snap(std::max(a.z, b.z) + half, g);
    if (shape == BrushShape::Rect) {
        out.push_back({x0, z0});
        out.push_back({x1, z0});
        out.push_back({x1, z1});
        out.push_back({x0, z1});
        out.push_back({x0, z0});
        return out;
    }
    const float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f;
    const float rx = std::max(g * 0.5f, (x1 - x0) * 0.5f);
    const float rz = std::max(g * 0.5f, (z1 - z0) * 0.5f);
    const int schritte = 48;
    for (int i = 0; i <= schritte; ++i) {
        const float t = 6.28318530718f * static_cast<float>(i) / static_cast<float>(schritte);
        out.push_back({cx + rx * std::cos(t), cz + rz * std::sin(t)});
    }
    return out;
}

} // namespace rune::editor
