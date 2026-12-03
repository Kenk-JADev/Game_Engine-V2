#pragma once
// ============================================================================
//  B9: Inhaltsflächen für Hilfe (F1) und Undo-Verlauf.
//
//  Wie bei F7/F4 stehen die Kanten der 96-DPI-Entwürfe portabel, damit kopflos
//  geprüft werden kann, dass kein Control abgeschnitten wird. Die Win32-Schicht
//  skaliert alles mit ui_px.
//
//  P1 3.1: Das Hilfe-Fenster hat WS_THICKFRAME. help_layout() rechnet die
//  Flächen aus der aktuellen Clientgröße, damit Ziehen am Rand den Inhalt
//  mitnimmt und nicht nur den Rahmen vergrößert. 720x520 ist der Entwurf und
//  liefert exakt die bisherigen Kanten; kleinere Flächen werden auf
//  HELP_MIN_* begrenzt (WM_GETMINMAXINFO setzt dieselbe Untergrenze).
// ============================================================================

#include "editor/dialog_layout.h"

#include <algorithm>

namespace rune::editor {

// Hilfe-Fenster: Reiter "Bedienung" / "Tastenkürzel" / "Dialoge", unten Knopfreihe.
//   rechts: Textfeld 20 + 676 = 696, Schließen 596 + 112 = 708
//   unten:  Knöpfe 480 + 28 = 508
constexpr int HELP_CLIENT_WIDTH = 720;
constexpr int HELP_CLIENT_HEIGHT = 520;
constexpr int HELP_PAGE_COUNT = 3;

// Untergrenze für das Ziehen am Rand. Bei 480x280 bleibt die Dialogspalte
// (Liste + Text) lesbar und die Suchzeile hat noch Platz für die Trefferzahl.
constexpr int HELP_MIN_WIDTH = 480;
constexpr int HELP_MIN_HEIGHT = 280;

// Entwurfsmaße, aus denen help_layout() die aktuellen Kanten rechnet.
constexpr int HELP_MARGIN = 12;
constexpr int HELP_TAB_TOP = 10;
constexpr int HELP_TAB_GAP = 8;          // Reiter -> Knopfreihe
constexpr int HELP_BUTTON_HEIGHT = DIALOG_BUTTON_HEIGHT;
constexpr int HELP_CLOSE_WIDTH = 112;
constexpr int HELP_CONTENT_LEFT = 8;     // innerhalb des Reiters
constexpr int HELP_CONTENT_RIGHT = 12;
constexpr int HELP_CONTENT_TOP = 32;     // Reiterkopf
constexpr int HELP_CONTENT_BOTTOM = 10;
constexpr int HELP_ROW_GAP = 12;         // Suchfeld -> Trefferzahl, Liste -> Text
constexpr int HELP_LIST_TOP = 32;        // Suchzeile -> Liste
constexpr int HELP_SEARCH_WIDTH = 300;
constexpr int HELP_SEARCH_HEIGHT = 24;
constexpr int HELP_COUNT_HEIGHT = 20;
constexpr int HELP_HINT_HEIGHT = 20;
constexpr int HELP_HINT_GAP = 24;        // Hinweistext -> Schließen

struct HelpLayoutRect {
    int x = 0, y = 0, w = 0, h = 0;
};

struct HelpLayout {
    HelpLayoutRect tabs;
    HelpLayoutRect usage;
    HelpLayoutRect search;
    HelpLayoutRect count;
    HelpLayoutRect list;
    HelpLayoutRect ctx_list;
    HelpLayoutRect ctx_text;
    HelpLayoutRect hint;
    HelpLayoutRect close;
};

// Reiter "Dialoge": links die Liste der Fenster, rechts die Erklärung.
// Diese Werte gelten für den Entwurf 720x520; help_layout() liefert sie dort
// unverändert und verteilt bei anderen Größen denselben Aufbau neu.
constexpr int HELP_CTX_LIST_X = 20;
constexpr int HELP_CTX_LIST_Y = 42;
constexpr int HELP_CTX_LIST_W = 260;   // lange Einträge wie "Playtest-Optionen (Umschalt+F4)"
constexpr int HELP_CTX_LIST_H = 420;
constexpr int HELP_CTX_TEXT_X = 292;
constexpr int HELP_CTX_TEXT_Y = 42;
constexpr int HELP_CTX_TEXT_W = 404;
constexpr int HELP_CTX_TEXT_H = 420;

// Verlaufs-Fenster: Liste plus drei Knöpfe und Hinweis.
//   rechts: Liste 12 + 436 = 448, Schließen 338 + 110 = 448
//   unten:  Hinweis 382 + 30 = 412
constexpr int UNDO_HISTORY_CLIENT_WIDTH = 460;
constexpr int UNDO_HISTORY_CLIENT_HEIGHT = 424;

inline bool help_rect_inside(const HelpLayoutRect& r, int width, int height) {
    return r.x >= 0 && r.y >= 0 && r.w >= 0 && r.h >= 0 &&
           r.x + r.w <= width && r.y + r.h <= height;
}

inline bool help_rects_overlap(const HelpLayoutRect& a, const HelpLayoutRect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w &&
           a.y < b.y + b.h && b.y < a.y + a.h;
}

inline bool help_layout_fits(const HelpLayout& l, int width, int height) {
    return help_rect_inside(l.tabs, width, height) &&
           help_rect_inside(l.usage, width, height) &&
           help_rect_inside(l.search, width, height) &&
           help_rect_inside(l.count, width, height) &&
           help_rect_inside(l.list, width, height) &&
           help_rect_inside(l.ctx_list, width, height) &&
           help_rect_inside(l.ctx_text, width, height) &&
           help_rect_inside(l.hint, width, height) &&
           help_rect_inside(l.close, width, height);
}

// Rechnet den Aufbau für eine Clientgröße in 96-DPI-Einheiten. Werte unterhalb
// der Mindestgröße werden angehoben, damit kein Control negativ wird; das
// Fenster selbst darf per WM_GETMINMAXINFO nicht kleiner werden.
inline HelpLayout help_layout(int width, int height) {
    const int w = std::max(width, HELP_MIN_WIDTH);
    const int h = std::max(height, HELP_MIN_HEIGHT);

    HelpLayout l;
    l.close = {w - HELP_MARGIN - HELP_CLOSE_WIDTH,
               h - HELP_MARGIN - HELP_BUTTON_HEIGHT,
               HELP_CLOSE_WIDTH, HELP_BUTTON_HEIGHT};

    const int tab_bottom = l.close.y - HELP_TAB_GAP;
    l.tabs = {HELP_MARGIN, HELP_TAB_TOP,
              w - 2 * HELP_MARGIN, tab_bottom - HELP_TAB_TOP};

    const int cx = l.tabs.x + HELP_CONTENT_LEFT;
    const int cw = l.tabs.w - HELP_CONTENT_LEFT - HELP_CONTENT_RIGHT;
    const int cy = l.tabs.y + HELP_CONTENT_TOP;
    const int ch = l.tabs.h - HELP_CONTENT_TOP - HELP_CONTENT_BOTTOM;

    l.usage = {cx, cy, cw, ch};

    // Die Suchzeile wächst mit, damit die Trefferzahl nicht verdrängt wird.
    const int search_w = std::min(HELP_SEARCH_WIDTH, std::max(180, cw / 2));
    l.search = {cx, cy, search_w, std::min(HELP_SEARCH_HEIGHT, ch)};
    l.count = {cx + search_w + HELP_ROW_GAP, cy + 4,
               cw - search_w - HELP_ROW_GAP, HELP_COUNT_HEIGHT};
    l.list = {cx, cy + HELP_LIST_TOP, cw, ch - HELP_LIST_TOP};

    // Dialogspalte: links die Fensterliste, rechts die Erklärung.
    const int list_w = std::min(HELP_CTX_LIST_W, std::max(120, cw * 2 / 5));
    l.ctx_list = {cx, cy, list_w, ch};
    l.ctx_text = {cx + list_w + HELP_ROW_GAP, cy,
                  cw - list_w - HELP_ROW_GAP, ch};

    l.hint = {HELP_MARGIN, l.close.y + 4,
              std::max(0, l.close.x - HELP_MARGIN - HELP_HINT_GAP), HELP_HINT_HEIGHT};
    return l;
}

inline bool help_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= HELP_CLIENT_WIDTH && bottom <= HELP_CLIENT_HEIGHT;
}

inline bool undo_history_control_fits(int right, int bottom) {
    return right >= 0 && bottom >= 0 &&
           right <= UNDO_HISTORY_CLIENT_WIDTH && bottom <= UNDO_HISTORY_CLIENT_HEIGHT;
}

} // namespace rune::editor
