#pragma once
// ============================================================================
//  B1/B9: Benutzereinstellungen des Editors (portabel, ohne Win32).
//
//  XP merkt sich Fenstergröße, Aufteilung und die zuletzt geöffneten Projekte.
//  Rune3D tat das bisher nicht: nach jedem Neustart stand die Standard-
//  aufteilung. Dieser Header hält die reine Daten-/Prüflogik, damit sie
//  kopflos testbar ist; Lesen/Schreiben der Datei und das Anwenden auf das
//  Fenster liegen in editor_main.cpp.
//
//  Grundsätze:
//   * Alle Längen sind logische Pixel bei 96 dpi. Die DPI-Skalierung macht
//     main_window_layout - sonst wächst das Layout mit jedem Bildschirmwechsel.
//   * Eine kaputte oder fremde Datei wirft den Editor nicht um: jeder Wert
//     wird einzeln geprüft, Unbrauchbares fällt auf den Standard zurück.
//   * Unbekannte Schlüssel bleiben beim Laden erhalten (write behält sie),
//     damit eine neuere Version nichts kaputt macht.
// ============================================================================

#include "editor/json.h"
#include "editor/editor_colors.h"
#include "editor/first_run.h"
#include "editor/playtest_options.h"

#include <algorithm>
#include <string>
#include <vector>

namespace rune::editor {

constexpr int EDITOR_SETTINGS_VERSION = 1;
constexpr int EDITOR_RECENT_MAX = 8;

// Grenzen der Aufteilung (logische Pixel). 0 heißt "automatisch" - dann
// rechnet main_window_layout die Prozentregel wie bisher.
constexpr int EDITOR_LEFT_MIN = 160;
constexpr int EDITOR_LEFT_MAX = 520;
constexpr int EDITOR_RIGHT_MIN = 200;
constexpr int EDITOR_RIGHT_MAX = 620;
constexpr int EDITOR_MAP_HEIGHT_MIN = 60;
constexpr int EDITOR_MAP_HEIGHT_MAX = 1200;
constexpr int EDITOR_WINDOW_MIN_W = 640;
constexpr int EDITOR_WINDOW_MIN_H = 420;

struct EditorSettings {
    int version = EDITOR_SETTINGS_VERSION;

    // Fensterplatz. Ohne gültigen gespeicherten Platz nimmt der Editor die
    // Windows-Standardposition (CW_USEDEFAULT).
    bool window_placed = false;
    int window_x = 0, window_y = 0;
    int window_w = 1280, window_h = 800;
    bool maximized = false;

    // Aufteilung der drei Spalten und der linken Spalte in sich.
    int left_width = 0;          // 0 = Prozentregel
    int right_width = 0;         // 0 = Prozentregel
    int map_height = 180;        // Kartenbaumhöhe (MAIN_DEFAULT_MAP_HEIGHT)
    bool inspector_visible = true;

    // Werkzeug/Ansicht wie XP: Ebene, Werkzeug, Maßstab, Rasterschritt.
    int layer = 0;               // 0 Gelände, 1 Objekte, 2 Events
    int tool = 1;                // 1 Setzen, 2 Auswahl, 3 Verschieben, 4 Boden, 5 Höhe
    int scale = 1;               // Maßstab-Menü: 0 nah, 1 mittel, 2 weit
    int shape = 0;               // B2: 0 Stift, 1 Rechteck, 2 Ellipse, 3 Füllen
    double grid_step = 1.0;

    // B8: Playtest-Optionen (F4). Ohne Änderung bleibt der Start wie bisher.
    PlaytestOptions playtest;

    // B9: Farben der 3D-Marker. Ohne Änderung gelten die bisherigen Konstanten.
    EditorColors colors;

    // B9: geführter Erststart (nur schreiben, wenn etwas gemerkt wurde).
    FirstRunState first_run;

    // Projektverlauf (neuestes zuerst).
    std::string last_project;
    std::vector<std::string> recent_projects;

    // Beim Laden mitgelesene, unbekannte Schlüssel - bleiben beim Schreiben.
    std::vector<std::pair<std::string, JsonValue>> extra;
    std::vector<std::pair<std::string, JsonValue>> colors_extra;   // B9
};

inline EditorSettings editor_settings_defaults() { return EditorSettings{}; }

// Pfade vergleichen: Windows kennt keine Groß-/Kleinschreibung, und ein
// abschließender Trenner darf keinen zweiten Eintrag erzeugen.
inline std::string editor_settings_path_key(const std::string& path) {
    std::string out;
    out.reserve(path.size());
    for (char c : path) {
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        out += c;
    }
    while (out.size() > 1 && out.back() == '/') out.pop_back();
    return out;
}

// Projektname aus einem Verlaufspfad: "projekte\\dorf" -> "dorf". Der Editor
// wählt Projekte über ihren Ordnernamen, der Verlauf speichert den Pfad.
inline std::string editor_settings_project_name(const std::string& path) {
    std::string out = path;
    while (!out.empty() && (out.back() == '/' || out.back() == '\\')) out.pop_back();
    const auto trenner = out.find_last_of("/\\");
    if (trenner != std::string::npos) out = out.substr(trenner + 1);
    return out;
}

// Projekt nach vorn holen (doppelte Einträge fallen weg), Verlauf begrenzen.
// Ein leerer Pfad ändert nichts.
inline void editor_settings_note_project(EditorSettings& s, const std::string& path) {
    if (path.empty()) return;
    const std::string key = editor_settings_path_key(path);
    std::vector<std::string> neu;
    neu.push_back(path);
    for (const auto& alt : s.recent_projects) {
        if (editor_settings_path_key(alt) == key) continue;
        if (alt.empty()) continue;
        neu.push_back(alt);
        if (static_cast<int>(neu.size()) >= EDITOR_RECENT_MAX) break;
    }
    s.recent_projects = std::move(neu);
    s.last_project = s.recent_projects.front();
}

// Ist der gespeicherte Fensterplatz auf diesem Bildschirm noch benutzbar?
// Ein Fenster, das nach dem Abstecken des zweiten Monitors außerhalb liegt,
// würde sonst unsichtbar starten.
inline bool editor_settings_window_usable(const EditorSettings& s, int screen_w,
                                          int screen_h) {
    if (!s.window_placed) return false;
    if (s.window_w < EDITOR_WINDOW_MIN_W || s.window_h < EDITOR_WINDOW_MIN_H) return false;
    if (screen_w <= 0 || screen_h <= 0) return false;
    // Mindestens ein Streifen muss auf dem Bildschirm liegen, damit der
    // Titelbalken greifbar bleibt.
    const int sicht = 120;
    if (s.window_x + sicht > screen_w || s.window_y + sicht > screen_h) return false;
    if (s.window_x + s.window_w < sicht || s.window_y + s.window_h < sicht) return false;
    return true;
}

inline int editor_settings_int(const JsonValue& obj, const std::string& key, int fallback,
                               int minimum, int maximum) {
    const JsonValue* v = obj.find(key);
    if (!v || !v->is_num()) return fallback;
    const double d = v->number();
    if (d < static_cast<double>(minimum)) return minimum;
    if (d > static_cast<double>(maximum)) return maximum;
    return static_cast<int>(d);
}

inline bool editor_settings_bool(const JsonValue& obj, const std::string& key, bool fallback) {
    const JsonValue* v = obj.find(key);
    if (!v || v->type_of() != JsonValue::Type::Bool) return fallback;
    return v->b;
}

inline std::string editor_settings_str(const JsonValue& obj, const std::string& key,
                                       const std::string& fallback) {
    const JsonValue* v = obj.find(key);
    if (!v || !v->is_str()) return fallback;
    return v->str;
}

// Tolerant: jeder Wert einzeln. Eine Datei aus einer neueren Version wird
// ignoriert (Standard), damit ein altes Programm keine fremde Aufteilung rät.
inline EditorSettings editor_settings_from_json(const JsonValue& root) {
    EditorSettings s;
    if (!root.is_obj()) return s;
    const int version = editor_settings_int(root, "version", EDITOR_SETTINGS_VERSION, 0, 1000);
    if (version > EDITOR_SETTINGS_VERSION) return s;
    s.version = EDITOR_SETTINGS_VERSION;

    const JsonValue* win = root.find("window");
    if (win && win->is_obj()) {
        s.window_placed = editor_settings_bool(*win, "placed", false);
        s.window_x = editor_settings_int(*win, "x", 0, -65536, 65536);
        s.window_y = editor_settings_int(*win, "y", 0, -65536, 65536);
        s.window_w = editor_settings_int(*win, "w", s.window_w, EDITOR_WINDOW_MIN_W, 32768);
        s.window_h = editor_settings_int(*win, "h", s.window_h, EDITOR_WINDOW_MIN_H, 32768);
        s.maximized = editor_settings_bool(*win, "maximized", false);
        if (s.window_w < EDITOR_WINDOW_MIN_W || s.window_h < EDITOR_WINDOW_MIN_H) {
            s.window_placed = false;
        }
    }

    const JsonValue* lay = root.find("layout");
    if (lay && lay->is_obj()) {
        // 0 bleibt 0 ("automatisch"); alles andere wird in den Rahmen geklemmt.
        const int links = editor_settings_int(*lay, "left_width", 0, 0, EDITOR_LEFT_MAX);
        const int rechts = editor_settings_int(*lay, "right_width", 0, 0, EDITOR_RIGHT_MAX);
        s.left_width = links == 0 ? 0 : std::max(EDITOR_LEFT_MIN, links);
        s.right_width = rechts == 0 ? 0 : std::max(EDITOR_RIGHT_MIN, rechts);
        s.map_height = editor_settings_int(*lay, "map_height", s.map_height,
                                           EDITOR_MAP_HEIGHT_MIN, EDITOR_MAP_HEIGHT_MAX);
        s.inspector_visible = editor_settings_bool(*lay, "inspector_visible", true);
    }

    const JsonValue* view = root.find("view");
    if (view && view->is_obj()) {
        s.layer = editor_settings_int(*view, "layer", 0, 0, 2);
        s.tool = editor_settings_int(*view, "tool", 1, 1, 5);
        s.scale = editor_settings_int(*view, "scale", 1, 0, 2);
        s.shape = editor_settings_int(*view, "shape", 0, 0, 3);
        const JsonValue* g = view->find("grid_step");
        if (g && g->is_num()) {
            const double d = g->number();
            s.grid_step = (d >= 0.1 && d <= 16.0) ? d : 1.0;
        }
    }

    const JsonValue* recent = root.find("recent_projects");
    if (recent && recent->is_arr()) {
        for (const auto& eintrag : recent->arr) {
            if (!eintrag.is_str() || eintrag.str.empty()) continue;
            editor_settings_note_project(s, eintrag.str);
        }
    }
    // last_project gewinnt, wenn es gesetzt ist (es ist der neueste Stand).
    const std::string last = editor_settings_str(root, "last_project", "");
    if (!last.empty()) editor_settings_note_project(s, last);

    // B8: Playtest-Optionen. Unbrauchbare Angaben ergeben die Vorgabe.
    s.playtest = playtest_options_from_json(root.find("playtest"));

    // B9: Farben. Unbrauchbare Werte ergeben die Vorgabe, fremde Schlüssel
    // innerhalb von "colors" bleiben erhalten.
    s.colors = editor_colors_from_json(root.find("colors"), &s.colors_extra);

    // B9: geführter Erststart.
    s.first_run = first_run_from_json(root.find("first_run"));

    // Unbekannte Schlüssel mitschreiben, damit nichts verloren geht.
    for (const auto& kv : root.obj) {
        const std::string& k = kv.first;
        if (k == "version" || k == "window" || k == "layout" || k == "view" ||
            k == "recent_projects" || k == "last_project" || k == "playtest" ||
            k == "colors" || k == "first_run") {
            continue;
        }
        s.extra.push_back(kv);
    }
    return s;
}

// Kaputte Datei = Standard. Der Editor startet immer.
inline EditorSettings editor_settings_parse(const std::string& text) {
    try {
        return editor_settings_from_json(json_parse(text));
    } catch (const std::exception&) {
        return editor_settings_defaults();
    }
}

inline JsonValue editor_settings_to_json(const EditorSettings& s) {
    JsonValue root = JsonValue::make_obj();
    for (const auto& kv : s.extra) root.set(kv.first, kv.second);
    root.set("version", JsonValue::make_num(EDITOR_SETTINGS_VERSION, true));

    JsonValue win = JsonValue::make_obj();
    win.set("placed", JsonValue::make_bool(s.window_placed));
    win.set("x", JsonValue::make_num(s.window_x, true));
    win.set("y", JsonValue::make_num(s.window_y, true));
    win.set("w", JsonValue::make_num(s.window_w, true));
    win.set("h", JsonValue::make_num(s.window_h, true));
    win.set("maximized", JsonValue::make_bool(s.maximized));
    root.set("window", std::move(win));

    JsonValue lay = JsonValue::make_obj();
    lay.set("left_width", JsonValue::make_num(s.left_width, true));
    lay.set("right_width", JsonValue::make_num(s.right_width, true));
    lay.set("map_height", JsonValue::make_num(s.map_height, true));
    lay.set("inspector_visible", JsonValue::make_bool(s.inspector_visible));
    root.set("layout", std::move(lay));

    JsonValue view = JsonValue::make_obj();
    view.set("layer", JsonValue::make_num(s.layer, true));
    view.set("tool", JsonValue::make_num(s.tool, true));
    view.set("scale", JsonValue::make_num(s.scale, true));
    view.set("shape", JsonValue::make_num(s.shape, true));
    view.set("grid_step", JsonValue::make_num(s.grid_step));
    root.set("view", std::move(view));

    // B8: nur schreiben, wenn wirklich etwas verstellt ist - eine alte
    // Einstellungsdatei bleibt dann unverändert.
    if (s.playtest.changed()) root.set("playtest", playtest_options_to_json(s.playtest));
    // B9: Farben nur schreiben, wenn etwas geändert ist (oder fremde Schlüssel
    // darin erhalten werden müssen) - alte Dateien bleiben sonst bytegleich.
    if (s.colors.changed() || !s.colors_extra.empty()) {
        JsonValue farben = editor_colors_to_json(s.colors);
        for (const auto& kv : s.colors_extra) farben.set(kv.first, kv.second);
        root.set("colors", std::move(farben));
    }
    if (s.first_run.changed()) root.set("first_run", first_run_to_json(s.first_run));

    root.set("last_project", JsonValue::make_str(s.last_project));
    JsonValue recent = JsonValue::make_arr();
    for (const auto& p : s.recent_projects) recent.arr.push_back(JsonValue::make_str(p));
    root.set("recent_projects", std::move(recent));
    return root;
}

inline std::string editor_settings_serialize(const EditorSettings& s) {
    return json_write(editor_settings_to_json(s));
}

// Dateiname der Einstellungen. Sie liegen in der Engine-Wurzel (neben
// RuneEditor.exe), nicht im Projekt - die Aufteilung ist eine Benutzer-,
// keine Projekteigenschaft.
inline const char* editor_settings_filename() { return "editor_settings.json"; }

} // namespace rune::editor
