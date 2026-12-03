#pragma once
// ============================================================================
//  B9: Inhaltsfläche des Erststart-Fensters. 96-DPI-Entwurf, portabel prüfbar.
//
//  Die vier Schrittzeilen wachsen mit der einheitlichen Knopfhöhe
//  (DIALOG_BUTTON_HEIGHT). Zwischen Knopf und nächster Zeile bleibt ein
//  kleiner Abstand, statt die Kante direkt auf den nächsten Titel zu setzen.
// ============================================================================

#include "editor/dialog_layout.h"

namespace rune::editor {

constexpr int FIRST_RUN_MARGIN = 12;
constexpr int FIRST_RUN_ROW_TOP = 12;
constexpr int FIRST_RUN_ROW_STEP = 92;   // 60 (Knopf unten) + 28 + 4 Luft
constexpr int FIRST_RUN_TITLE_HEIGHT = 18;
constexpr int FIRST_RUN_HINT_TOP = 20;
constexpr int FIRST_RUN_HINT_HEIGHT = 38;  // zweizeilige Hinweise passen
constexpr int FIRST_RUN_BUTTON_TOP = 60;
constexpr int FIRST_RUN_BUTTON_HEIGHT = DIALOG_BUTTON_HEIGHT;
constexpr int FIRST_RUN_STATUS_TOP = 382;
constexpr int FIRST_RUN_STATUS_HEIGHT = 20;
constexpr int FIRST_RUN_ACTIONS_TOP = 410;
constexpr int FIRST_RUN_ACTION_HEIGHT = DIALOG_BUTTON_HEIGHT;
constexpr int FIRST_RUN_CHECK_TOP = 444;
constexpr int FIRST_RUN_CHECK_HEIGHT = 22;

//   rechts: Knöpfe 232 + 250 = 482, Schließen 372 + 110 = 482
//   unten:  Häkchen 444 + 22 = 466, Rand 12 -> 478
constexpr int FIRST_RUN_CLIENT_WIDTH = 496;
constexpr int FIRST_RUN_CLIENT_HEIGHT = 478;

inline bool first_run_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= FIRST_RUN_CLIENT_WIDTH && bottom <= FIRST_RUN_CLIENT_HEIGHT;
}

} // namespace rune::editor
