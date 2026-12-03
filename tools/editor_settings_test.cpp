// B1/B9: kopfloser Test der Editor-Einstellungen (src/editor/editor_settings.h)
// und der gespeicherten Aufteilung (src/editor/main_layout.h).
//   g++ -std=c++20 -O2 -Wall -Wextra -Werror -Wno-unused-parameter
//       -Wno-missing-field-initializers -Isrc src/editor/json.cpp
//       tools/editor_settings_test.cpp -o editor_settings_test
//   ./editor_settings_test
// Prüft Lesen/Schreiben, Toleranz gegen kaputte Dateien, Projektverlauf und
// die Wirkung der gespeicherten Breiten auf das Hauptfenster-Layout.
#include "editor/editor_settings.h"
#include "editor/main_layout.h"

#include <cstdio>
#include <string>

using namespace rune::editor;

static int checks = 0, failures = 0;
static bool check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
    return ok;
}

int main() {
    std::puts("== Standardwerte ==");
    {
        const EditorSettings s = editor_settings_defaults();
        check("Version gesetzt", s.version == EDITOR_SETTINGS_VERSION);
        check("Fensterplatz unbekannt", !s.window_placed);
        check("Spaltenbreiten automatisch", s.left_width == 0 && s.right_width == 0);
        check("Kartenbaumhöhe ist der Standard", s.map_height == 180);
        check("Inspektor sichtbar", s.inspector_visible);
        check("Werkzeug Setzen", s.tool == 1);
        check("Maßstab mittel", s.scale == 1);
        check("Raster 1 Meter", s.grid_step == 1.0);
        check("Zeichenform Stift", s.shape == 0);
        check("kein Projektverlauf", s.recent_projects.empty() && s.last_project.empty());
    }

    std::puts("== Schreiben und wieder Lesen ==");
    {
        EditorSettings s;
        s.window_placed = true;
        s.window_x = 120; s.window_y = 80; s.window_w = 1440; s.window_h = 900;
        s.maximized = true;
        s.left_width = 260; s.right_width = 300; s.map_height = 240;
        s.inspector_visible = false;
        s.layer = 2; s.tool = 5; s.scale = 2; s.shape = 2; s.grid_step = 0.5;
        editor_settings_note_project(s, "projekte/dorf");
        editor_settings_note_project(s, "projekte/wald");

        const std::string text = editor_settings_serialize(s);
        const EditorSettings neu = editor_settings_parse(text);
        check("Fensterplatz überlebt", neu.window_placed && neu.window_x == 120 &&
              neu.window_y == 80 && neu.window_w == 1440 && neu.window_h == 900);
        check("maximiert überlebt", neu.maximized);
        check("Spaltenbreiten überleben", neu.left_width == 260 && neu.right_width == 300);
        check("Kartenbaumhöhe überlebt", neu.map_height == 240);
        check("Inspektor-Auswahl überlebt", !neu.inspector_visible);
        check("Ebene/Werkzeug/Maßstab überleben",
              neu.layer == 2 && neu.tool == 5 && neu.scale == 2);
        check("Rasterschritt überlebt", neu.grid_step == 0.5);
        check("Zeichenform überlebt", neu.shape == 2);
        check("neuestes Projekt zuerst", neu.last_project == "projekte/wald");
        check("Verlauf behält beide", neu.recent_projects.size() == 2 &&
              neu.recent_projects[1] == "projekte/dorf");
        check("Datei ist gültiges JSON", json_parse(text).is_obj());
        check("Datei endet mit Zeilenumbruch", !text.empty() && text.back() == '\n');
    }

    std::puts("== Kaputte und fremde Dateien ==");
    {
        check("leere Datei ergibt Standard", editor_settings_parse("").map_height == 180);
        check("Text statt JSON ergibt Standard", editor_settings_parse("kein json").tool == 1);
        check("abgebrochenes JSON ergibt Standard",
              editor_settings_parse("{\"layout\":").left_width == 0);
        check("Array statt Objekt ergibt Standard", editor_settings_parse("[1,2,3]").scale == 1);
        check("fehlende Schlüssel ergeben Standard",
              editor_settings_parse("{}").inspector_visible);

        const EditorSettings hoch = editor_settings_parse(
            "{\"version\":99,\"layout\":{\"map_height\":600}}");
        check("neuere Version wird ignoriert", hoch.map_height == 180);

        const EditorSettings falsch = editor_settings_parse(
            "{\"layout\":{\"map_height\":\"hoch\",\"left_width\":true},"
            "\"view\":{\"tool\":42,\"scale\":-3,\"shape\":9,\"grid_step\":900}}");
        check("falscher Typ ergibt Standardhöhe", falsch.map_height == 180);
        check("falscher Typ ergibt automatische Breite", falsch.left_width == 0);
        check("Werkzeug wird geklemmt", falsch.tool == 5);
        check("Maßstab wird geklemmt", falsch.scale == 0);
        check("unbrauchbares Raster fällt auf 1 Meter", falsch.grid_step == 1.0);
        check("Zeichenform wird geklemmt", falsch.shape == 3);

        const EditorSettings klein = editor_settings_parse(
            "{\"layout\":{\"map_height\":5,\"left_width\":20,\"right_width\":30}}");
        check("Kartenbaumhöhe hat einen Mindestwert", klein.map_height == EDITOR_MAP_HEIGHT_MIN);
        check("Spaltenbreiten haben Mindestwerte",
              klein.left_width == EDITOR_LEFT_MIN && klein.right_width == EDITOR_RIGHT_MIN);

        const EditorSettings null = editor_settings_parse(
            "{\"layout\":{\"map_height\":0,\"left_width\":0,\"right_width\":0}}");
        check("0 bleibt automatisch", null.left_width == 0 && null.right_width == 0);
    }

    std::puts("== Unbekannte Schlüssel bleiben erhalten ==");
    {
        const EditorSettings s = editor_settings_parse(
            "{\"farben\":{\"hintergrund\":\"#101010\"},\"layout\":{\"map_height\":220}}");
        check("unbekannter Schlüssel gelesen", s.extra.size() == 1);
        const EditorSettings zurueck = editor_settings_parse(editor_settings_serialize(s));
        check("unbekannter Schlüssel geschrieben", zurueck.extra.size() == 1 &&
              zurueck.extra[0].first == "farben");
        check("bekannter Wert bleibt daneben", zurueck.map_height == 220);
    }

    std::puts("== Projektverlauf ==");
    {
        EditorSettings s;
        editor_settings_note_project(s, "projekte/dorf");
        editor_settings_note_project(s, "projekte/wald");
        editor_settings_note_project(s, "projekte/dorf/");
        check("gleicher Pfad erzeugt keinen Doppel-Eintrag", s.recent_projects.size() == 2);
        check("zuletzt geöffnetes steht vorn", s.last_project == "projekte/dorf/");
        editor_settings_note_project(s, "C:\\Projekte\\Dorf");
        check("Groß-/Kleinschreibung und Backslash gelten als gleich",
              s.recent_projects.size() == 3);
        editor_settings_note_project(s, "");
        check("leerer Pfad ändert nichts", s.recent_projects.size() == 3);

        EditorSettings viel;
        for (int i = 0; i < 20; ++i) {
            editor_settings_note_project(viel, "projekte/p" + std::to_string(i));
        }
        check("Verlauf ist begrenzt", static_cast<int>(viel.recent_projects.size()) ==
              EDITOR_RECENT_MAX);
        check("neuestes bleibt vorn", viel.last_project == "projekte/p19");
        check("ältestes fällt heraus", viel.recent_projects.back() == "projekte/p12");
    }

    std::puts("== Projektname aus dem Verlaufspfad ==");
    {
        check("Backslash-Pfad", editor_settings_project_name("projekte\\dorf") == "dorf");
        check("Slash-Pfad", editor_settings_project_name("projekte/dorf") == "dorf");
        check("abschließender Trenner fällt weg",
              editor_settings_project_name("projekte\\dorf\\") == "dorf");
        check("nackter Name bleibt", editor_settings_project_name("dorf") == "dorf");
        check("leerer Pfad bleibt leer", editor_settings_project_name("").empty());
        check("gemischte Trenner", editor_settings_project_name("C:/Rune/projekte\\wald") == "wald");
    }

    std::puts("== Fensterplatz auf diesem Bildschirm ==");
    {
        EditorSettings s;
        check("ohne Platz keine Wiederherstellung", !editor_settings_window_usable(s, 1920, 1080));
        s.window_placed = true;
        s.window_x = 100; s.window_y = 60; s.window_w = 1280; s.window_h = 800;
        check("Platz auf dem Bildschirm ist brauchbar", editor_settings_window_usable(s, 1920, 1080));
        s.window_x = 4000;
        check("Fenster neben dem Monitor wird verworfen",
              !editor_settings_window_usable(s, 1920, 1080));
        s.window_x = -3000;
        check("Fenster weit links wird verworfen", !editor_settings_window_usable(s, 1920, 1080));
        s.window_x = 100; s.window_w = 300;
        check("zu kleines Fenster wird verworfen", !editor_settings_window_usable(s, 1920, 1080));
        s.window_w = 1280;
        check("ohne Bildschirmangabe keine Wiederherstellung",
              !editor_settings_window_usable(s, 0, 0));
    }

    std::puts("== Gespeicherte Aufteilung im Hauptfenster ==");
    {
        const MainWindowLayout automatisch = main_window_layout(1440, 880, 28, 24, 180, 96);
        const MainWindowLayout alt = main_window_layout(1440, 880, 28, 24, 180, 96, 0, 0, true);
        check("alte Fassung bleibt unverändert",
              automatisch.viewport.x == alt.viewport.x &&
              automatisch.inspector.w == alt.inspector.w);

        const MainWindowLayout breit = main_window_layout(1440, 880, 28, 24, 180, 96, 320, 400, true);
        check("gespeicherte linke Breite gilt", breit.palette.w == 320);
        check("gespeicherte rechte Breite gilt", breit.inspector.w == 400);
        check("Viewport nimmt den Rest", breit.viewport.w == 1440 - 320 - 400);
        check("Spalten überlappen nicht",
              breit.viewport.x + breit.viewport.w == breit.inspector.x);

        const MainWindowLayout ohne = main_window_layout(1440, 880, 28, 24, 180, 96, 320, 400, false);
        check("Inspektor ist ausgeblendet", ohne.inspector.w == 0);
        check("Viewport bekommt die Breite", ohne.viewport.w == 1440 - 320);

        const MainWindowLayout eng = main_window_layout(700, 600, 28, 24, 180, 96, 500, 500, true);
        check("zu breite Wunschspalten werden gekappt",
              eng.viewport.w >= 140 && eng.viewport.x + eng.viewport.w <= 700);
        const MainWindowLayout eng_ohne = main_window_layout(700, 600, 28, 24, 180, 96, 900, 0, false);
        check("ausgeblendeter Inspektor bleibt auf schmalem Schirm aus",
              eng_ohne.inspector.w == 0 && eng_ohne.viewport.w > 0);

        const MainWindowLayout dpi = main_window_layout(2880, 1760, 56, 48, 180, 192, 320, 400, true);
        check("gespeicherte Breiten sind 96-dpi-Einheiten",
              dpi.palette.w == 640 && dpi.inspector.w == 800);

        const MainWindowLayout hoehe = main_window_layout(1440, 880, 28, 24, 300, 96, 320, 400, true);
        check("gespeicherte Kartenbaumhöhe gilt", hoehe.map_height == 300);
        check("Palette und Baum füllen die Spalte",
              hoehe.palette.h + hoehe.splitter.h + hoehe.map_height == hoehe.viewport.h);
    }

    std::puts("== Dateiname ==");
    check("Einstellungen liegen neben dem Editor",
          std::string(editor_settings_filename()) == "editor_settings.json");

    std::printf("\n%d Prüfungen, %d Fehler\n", checks, failures);
    if (failures == 0) {
        std::puts("EDITOR-EINSTELLUNGEN-TEST OK (0 Fehler)");
        return 0;
    }
    std::puts("EDITOR-EINSTELLUNGEN-TEST FEHLGESCHLAGEN");
    return 1;
}
