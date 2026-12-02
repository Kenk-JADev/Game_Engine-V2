#pragma once
// ============================================================================
//  B9: Inhaltsfläche des Erststart-Fensters. 96-DPI-Entwurf, portabel prüfbar.
// ============================================================================

namespace rune::editor {

//   rechts: Knöpfe 232 + 250 = 482, Schließen 372 + 110 = 482
//   unten:  Knopfreihe 356 + 28 = 384, Häkchen 392 + 22 = 414
constexpr int FIRST_RUN_CLIENT_WIDTH = 496;
constexpr int FIRST_RUN_CLIENT_HEIGHT = 426;

inline bool first_run_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= FIRST_RUN_CLIENT_WIDTH && bottom <= FIRST_RUN_CLIENT_HEIGHT;
}

} // namespace rune::editor
