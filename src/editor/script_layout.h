#pragma once
// ============================================================================
//  B5: Layout des RGSS Script-Editors (F11) — portabel und kopflos prüfbar.
//
//  F11 scrollt nicht wie F6/F7/F9, sondern FLIESST um: die Schriftliste links
//  und das Codefenster rechts wachsen mit dem Fenster. Das ist für einen
//  Code-Editor besser als Scrollleisten. Damit die Zusage "keine abgeschnittenen
//  Controls bei 100/125/150/200 %" auch ohne Windows überprüfbar ist, steht die
//  gesamte Rechteck-Rechnung hier; script_dialog_win.h setzt sie nur noch um.
//
//  Die Rechnung ist absichtlich zeichengleich zur bisherigen sc_layout()-
//  Implementierung (gleiche Reihenfolge, gleiche Klammern), damit sich das
//  Verhalten nicht still ändert.
// ============================================================================

#include "editor/main_layout.h"

#include <algorithm>

namespace rune::editor {

struct ScriptRect {
    int x = 0, y = 0, w = 0, h = 0;
    int right() const { return x + w; }
    int bottom() const { return y + h; }
};

struct ScriptLayout {
    ScriptRect list_label, list, neu, del, close;
    ScriptRect name_label, name, autoload, code_label, gutter, code;
    ScriptRect find_label, find, find_next, find_all;
    ScriptRect replace_label, replace, replace_one, replace_all;
    ScriptRect status, cursor;
    ScriptRect apply, check, save, reload;
    int gutter_used = 0;   // tatsächlich verwendete Spaltenbreite der Zeilennummern
};

// Mindestgröße des Fensters (logische Pixel), wie WM_GETMINMAXINFO sie setzt.
constexpr int SCRIPT_MIN_WIDTH = 720;
constexpr int SCRIPT_MIN_HEIGHT = 440;

inline ScriptRect script_rect(int x, int y, int w, int h) {
    // MoveWindow bekommt nie eine Breite/Höhe unter 1 (wie bisher im Lambda).
    return { x, y, std::max(1, w), std::max(1, h) };
}

// client_width/client_height sind echte Client-Pixel, dpi die Fenster-DPI,
// gutter_width die gewünschte Breite der Zeilennummernspalte (aus der Zeilenzahl).
inline ScriptLayout script_layout_compute(int client_width, int client_height,
                                          unsigned dpi, int gutter_width) {
    ScriptLayout L;
    const auto s = [dpi](int n) { return main_layout_scale(n, dpi); };
    const int width = std::max(1, client_width);
    const int height = std::max(1, client_height);
    const int margin = s(12), gap = s(12);
    const int left = std::clamp(width / 4, s(150), s(260));
    const int right_x = margin + left + gap;
    const int right_w = std::max(s(80), width - right_x - margin);

    L.list_label = script_rect(margin, s(10), left, s(21));
    L.list = script_rect(margin, s(34), left, std::max(s(30), height - s(150)));
    const int left_y = height - s(108);
    const int half = (left - s(8)) / 2;
    L.neu = script_rect(margin, left_y, half, s(30));
    L.del = script_rect(margin + half + s(8), left_y, half, s(30));
    L.close = script_rect(margin, height - s(69), left, s(30));

    L.name_label = script_rect(right_x, s(12), s(56), s(21));
    L.name = script_rect(right_x + s(58), s(8), std::max(s(80), right_w - s(58)), s(27));
    L.autoload = script_rect(right_x, s(43), right_w, s(25));
    L.code_label = script_rect(right_x, s(75), right_w, s(21));
    const int code_y = s(99), code_h = std::max(s(25), height - code_y - s(162));
    const int gutter = std::min(gutter_width, std::max(1, right_w / 3));
    L.gutter_used = gutter;
    L.gutter = script_rect(right_x, code_y, gutter, code_h);
    L.code = script_rect(right_x + gutter, code_y, right_w - gutter, code_h);

    const int find_y = height - s(160), replace_y = height - s(130);
    L.find_label = script_rect(right_x, find_y + s(3), s(50), s(21));
    // B6: zweiter Knopf „Alle Scripts“ neben „Weiter“ — die Suchzeile teilt sich
    // den Platz jetzt mit der globalen Suche (Trefferliste im eigenen Fenster).
    L.find = script_rect(right_x + s(52), find_y, std::max(s(50), right_w - s(264)), s(25));
    L.find_next = script_rect(right_x + right_w - s(206), find_y, s(100), s(25));
    L.find_all = script_rect(right_x + right_w - s(100), find_y, s(100), s(25));
    L.replace_label = script_rect(right_x, replace_y + s(3), s(70), s(21));
    L.replace = script_rect(right_x + s(72), replace_y, std::max(s(50), right_w - s(270)), s(25));
    L.replace_one = script_rect(right_x + right_w - s(190), replace_y, s(90), s(25));
    L.replace_all = script_rect(right_x + right_w - s(94), replace_y, s(86), s(25));

    const int status_y = height - s(94);
    L.status = script_rect(right_x, status_y, std::max(s(50), right_w - s(165)), s(21));
    L.cursor = script_rect(right_x + std::max(0, right_w - s(160)), status_y,
                           std::min(right_w, s(160)), s(21));

    const int button_y = height - s(65), bw = std::max(1, (right_w - s(18)) / 4);
    L.apply = script_rect(right_x, button_y, bw, s(32));
    L.check = script_rect(right_x + bw + s(6), button_y, bw, s(32));
    L.save = script_rect(right_x + 2 * (bw + s(6)), button_y, bw, s(32));
    L.reload = script_rect(right_x + 3 * (bw + s(6)), button_y, bw, s(32));
    return L;
}

// ---------------------------------------------------------------------------
//  B6: Trefferfenster der globalen Suche. Es scrollt nicht: die Liste wächst mit
//  dem Fenster, Kopf- und Knopfzeile bleiben stehen.
// ---------------------------------------------------------------------------
constexpr int SCRIPT_SEARCH_MIN_WIDTH = 560;
constexpr int SCRIPT_SEARCH_MIN_HEIGHT = 320;

struct ScriptSearchLayout {
    ScriptRect summary, match_case, list, jump, replace, close;
};

inline ScriptSearchLayout script_search_layout_compute(int client_width, int client_height, unsigned dpi) {
    ScriptSearchLayout L;
    const auto s = [dpi](int n) { return main_layout_scale(n, dpi); };
    const int width = std::max(1, client_width);
    const int height = std::max(1, client_height);
    const int margin = s(12);
    const int inner = std::max(1, width - 2 * margin);
    // Schalter „Groß/klein beachten“ rechts in der Kopfzeile. Er gilt für Suche
    // UND Ersetzen, damit Trefferliste und Ersetzungsplan nie auseinanderlaufen.
    const int case_w = std::min(s(190), inner);
    L.summary = script_rect(margin, s(10), std::max(1, inner - case_w - s(8)), s(21));
    L.match_case = script_rect(margin + inner - case_w, s(8), case_w, s(25));
    L.list = script_rect(margin, s(36), inner, std::max(s(40), height - s(90)));
    const int button_y = height - s(44);
    // „Springen“ links, „Alle ersetzen…“ und „Schließen“ rechts. Bei sehr
    // schmaler Fläche werden die Breiten geklemmt statt negativ.
    const int close_w = std::min(s(110), inner);
    const int replace_w = std::min(s(150), std::max(1, inner - close_w - s(8)));
    const int jump_w = std::max(1, std::min(s(160), inner - close_w - replace_w - s(16)));
    L.jump = script_rect(margin, button_y, jump_w, s(32));
    L.replace = script_rect(margin + inner - close_w - s(8) - replace_w, button_y, replace_w, s(32));
    L.close = script_rect(margin + inner - close_w, button_y, close_w, s(32));
    return L;
}

// Liegt ein Rechteck vollständig in der Clientfläche? (rand inklusive)
inline bool script_rect_fits(const ScriptRect& r, int width, int height) {
    return r.x >= 0 && r.y >= 0 && r.w >= 1 && r.h >= 1 &&
           r.right() <= width && r.bottom() <= height;
}

} // namespace rune::editor
