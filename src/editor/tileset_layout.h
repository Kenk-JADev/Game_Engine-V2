#pragma once
// ============================================================================
//  B5: Inhaltsfläche des Tileset-Dialogs (F7).
//
//  Der Dialog war ein festes Fenster von 674x470 logischen Pixeln, obwohl die
//  rechte Spalte ("Boden-Flächen") bis x=700 reicht: die Flächenliste und ihre
//  Knöpfe wurden also abgeschnitten und waren auf kleinen Schirmen unerreichbar.
//
//  Jetzt trägt der Dialog seine feste Inhaltsgröße (96-DPI-Entwurf) und nutzt
//  denselben Scroll-/Resize-Ausschnitt wie F6 und F9 (event_view_win.h). Die
//  Zahlen stehen hier portabel, damit kopflos geprüft werden kann, dass jede
//  Control-Kante wirklich in die Inhaltsfläche passt.
//
//  B7: Rechts daneben steht jetzt die XP-Rasterspalte (Grafikvorschau im
//  8-Spalten-Raster, Kachelgröße, Terrain-Tag, Übergangsbreite). Sie endet bei
//  x=988; der Scroll-/Resize-Ausschnitt aus B5 macht sie auch auf kleinen
//  Schirmen erreichbar.
// ============================================================================

namespace rune::editor {

// Äußerste Control-Kanten des 96-DPI-Entwurfs:
//   rechts: B7-Rasterspalte 716 + 272 = 988 (vorher Flächenliste 540 + 160 = 700)
//   unten:  "Übernehmen"/"Schließen" 410 + 28 = 438, dazu 28 Einheiten Luft,
//   damit die horizontale Scrollleiste die Knöpfe nicht verdeckt
constexpr int TILESET_CONTENT_RIGHT  = 988;
constexpr int TILESET_CONTENT_BOTTOM = 466;
constexpr int TILESET_CONTENT_MARGIN = 12;

constexpr int TILESET_CLIENT_WIDTH  = TILESET_CONTENT_RIGHT + TILESET_CONTENT_MARGIN;
constexpr int TILESET_CLIENT_HEIGHT = TILESET_CONTENT_BOTTOM + TILESET_CONTENT_MARGIN;

// Alte feste Fenstergröße — nur noch als Vergleich in den Tests interessant.
constexpr int TILESET_LEGACY_WINDOW_WIDTH = 674;

// Passt eine Control-Kante in die Inhaltsfläche? (rand inklusive)
inline bool tileset_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= TILESET_CLIENT_WIDTH && bottom <= TILESET_CLIENT_HEIGHT;
}

} // namespace rune::editor
