#pragma once
// ============================================================================
//  B5: Inhaltsflächen der Karten-Dialoge — F2 (Eigenschaften) und "Neue Karte".
//
//  Beide teilen sich das dlg_*-Gerüst in editor_main.cpp. Bisher waren es feste
//  Fenster ohne Rand-Resize und ohne Scrollleisten: bei 200 % DPI auf kleinen
//  Schirmen (z. B. 1366x768) lagen "Übernehmen"/"Abbrechen" ausserhalb des
//  Bildschirms und waren nicht erreichbar.
//
//  Jetzt tragen beide ihre feste Inhaltsfläche (96-DPI-Entwurf) und nutzen
//  denselben Scroll-/Resize-Ausschnitt wie F6/F7/F9 (event_view_win.h). Die
//  Zahlen stehen portabel, damit kopflos geprüft werden kann, dass der Entwurf
//  wirklich in die Inhaltsfläche passt.
// ============================================================================

namespace rune::editor {

constexpr int MAP_PROPS_CLIENT_WIDTH  = 580;
constexpr int MAP_PROPS_CLIENT_HEIGHT = 470;
constexpr int MAP_NEW_CLIENT_WIDTH    = 370;
constexpr int MAP_NEW_CLIENT_HEIGHT   = 214;

// Äußerste Control-Kanten des F2-Entwurfs:
//   rechts: "Abbrechen" 470 + 102 = 572 (und die Reiterleiste endet bei 572)
//   unten:  "Übernehmen"/"Abbrechen" 434 + 26 = 460
constexpr int MAP_PROPS_CONTENT_RIGHT  = 572;
constexpr int MAP_PROPS_CONTENT_BOTTOM = 460;

inline bool map_props_content_fits() {
    return MAP_PROPS_CONTENT_RIGHT <= MAP_PROPS_CLIENT_WIDTH &&
           MAP_PROPS_CONTENT_BOTTOM <= MAP_PROPS_CLIENT_HEIGHT;
}

} // namespace rune::editor
