#pragma once
// ============================================================================
//  B8: Inhaltsfläche des Playtest-Optionen-Dialogs.
//
//  Wie bei F7 (tileset_layout.h) stehen die Kanten des 96-DPI-Entwurfs hier
//  portabel, damit kopflos geprüft werden kann, dass kein Control abgeschnitten
//  wird. Die Win32-Schicht skaliert alles mit ui_px.
// ============================================================================

namespace rune::editor {

// Äußerste Control-Kanten des Entwurfs:
//   rechts: Truppenfeld 236 + 200 = 436, Knopfreihe bis 452
//   unten:  Knöpfe 330 + 28 = 358, Statuszeile 366 + 18 = 384
constexpr int PLAYTEST_CONTENT_RIGHT = 452;
constexpr int PLAYTEST_CONTENT_BOTTOM = 384;
constexpr int PLAYTEST_CONTENT_MARGIN = 12;

constexpr int PLAYTEST_CLIENT_WIDTH = PLAYTEST_CONTENT_RIGHT + PLAYTEST_CONTENT_MARGIN;
constexpr int PLAYTEST_CLIENT_HEIGHT = PLAYTEST_CONTENT_BOTTOM + PLAYTEST_CONTENT_MARGIN;

inline bool playtest_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= PLAYTEST_CLIENT_WIDTH && bottom <= PLAYTEST_CLIENT_HEIGHT;
}

} // namespace rune::editor
