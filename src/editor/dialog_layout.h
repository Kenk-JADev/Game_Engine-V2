#pragma once
// ============================================================================
//  Gemeinsame Maße und Rechnung für die B8/B9-Dialoge.
//
//  Alle Angaben sind 96-DPI-Einheiten. Die Win32-Schicht (dialog_win.h) skaliert
//  sie mit dialog_scale() und holt die Rahmenzugaben über
//  AdjustWindowRectExForDpi. Die Formeln hier sind portabel und werden in
//  tools/dialog_layout_test.cpp geprüft.
//
//  Einheitliche Knopfhöhe: Die Push-Buttons der Dialoge (Hilfe, Verlauf,
//  Farben, Erststart, Playtest) sind alle DIALOG_BUTTON_HEIGHT hoch. Vorher
//  waren die Schrittknöpfe im Erststart 24, die übrigen 28 - das sah schief
//  aus und schnitt den Text unterschiedlich ab.
// ============================================================================

#include "editor/event_layout.h"

#include <algorithm>

namespace rune::editor {

constexpr int DIALOG_BUTTON_HEIGHT = 28;
constexpr int DIALOG_ROW_HEIGHT = 24;

inline int dialog_scale(int value, unsigned dpi) {
    return event_layout_scale(value, dpi);
}

inline int dialog_rescale(int value, unsigned from_dpi, unsigned to_dpi) {
    return event_layout_rescale(value, from_dpi, to_dpi);
}

struct DialogRect {
    int x = 0, y = 0, w = 0, h = 0;
};

inline DialogRect dialog_rect_scale(DialogRect rect, unsigned from_dpi, unsigned to_dpi) {
    return {dialog_rescale(rect.x, from_dpi, to_dpi),
            dialog_rescale(rect.y, from_dpi, to_dpi),
            dialog_rescale(rect.w, from_dpi, to_dpi),
            dialog_rescale(rect.h, from_dpi, to_dpi)};
}

// CreateWindowExW erwartet Außenmaße. frame_width/frame_height sind die
// Zugaben aus AdjustWindowRectExForDpi (Rahmen, Titel, Menü). Negative
// Zugaben würden das Fenster verkleinern und werden deshalb auf 0 begrenzt.
struct DialogOuterSize {
    int width = 0;
    int height = 0;
};

inline DialogOuterSize dialog_outer_size(int client_width, int client_height,
                                         int frame_width, int frame_height) {
    return {std::max(0, client_width) + std::max(0, frame_width),
            std::max(0, client_height) + std::max(0, frame_height)};
}

} // namespace rune::editor
