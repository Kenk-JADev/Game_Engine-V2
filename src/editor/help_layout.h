#pragma once
// ============================================================================
//  B9: Inhaltsflächen für Hilfe (F1) und Undo-Verlauf.
//
//  Wie bei F7/F4 stehen die Kanten der 96-DPI-Entwürfe portabel, damit kopflos
//  geprüft werden kann, dass kein Control abgeschnitten wird. Die Win32-Schicht
//  skaliert alles mit ui_px.
// ============================================================================

namespace rune::editor {

// Hilfe-Fenster: Reiter "Bedienung" / "Tastenkürzel" / "Dialoge", unten Knopfreihe.
//   rechts: Textfeld 20 + 676 = 696, Schließen 596 + 112 = 708
//   unten:  Knöpfe 480 + 28 = 508
constexpr int HELP_CLIENT_WIDTH = 720;
constexpr int HELP_CLIENT_HEIGHT = 520;
constexpr int HELP_PAGE_COUNT = 3;

// Reiter "Dialoge": links die Liste der Fenster, rechts die Erklärung.
//   rechts: Text 252 + 444 = 696 (wie die anderen Reiter)
//   unten:  42 + 420 = 462
constexpr int HELP_CTX_LIST_X = 20;
constexpr int HELP_CTX_LIST_Y = 42;
constexpr int HELP_CTX_LIST_W = 220;
constexpr int HELP_CTX_LIST_H = 420;
constexpr int HELP_CTX_TEXT_X = 252;
constexpr int HELP_CTX_TEXT_Y = 42;
constexpr int HELP_CTX_TEXT_W = 444;
constexpr int HELP_CTX_TEXT_H = 420;

// Verlaufs-Fenster: Liste plus drei Knöpfe und Hinweis.
//   rechts: Liste 12 + 436 = 448, Schließen 338 + 110 = 448
//   unten:  Hinweis 382 + 30 = 412
constexpr int UNDO_HISTORY_CLIENT_WIDTH = 460;
constexpr int UNDO_HISTORY_CLIENT_HEIGHT = 424;

inline bool help_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= HELP_CLIENT_WIDTH && bottom <= HELP_CLIENT_HEIGHT;
}

inline bool undo_history_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= UNDO_HISTORY_CLIENT_WIDTH && bottom <= UNDO_HISTORY_CLIENT_HEIGHT;
}

} // namespace rune::editor
