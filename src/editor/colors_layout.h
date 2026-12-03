#pragma once
// ============================================================================
//  B9: Inhaltsfläche des Farben-Dialogs (Ansicht -> "Farben...").
//  Kanten des 96-DPI-Entwurfs, portabel prüfbar (kein Control abgeschnitten).
// ============================================================================

namespace rune::editor {

//   rechts: rechte Spalte 268 + 232 = 500, Schließen 390 + 118 = 508
//   unten:  Hinweis 382 + 30 = 412
constexpr int COLORS_CLIENT_WIDTH = 520;
constexpr int COLORS_CLIENT_HEIGHT = 424;

inline bool colors_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= COLORS_CLIENT_WIDTH && bottom <= COLORS_CLIENT_HEIGHT;
}

} // namespace rune::editor
