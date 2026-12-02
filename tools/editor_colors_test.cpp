// ============================================================================
//  B9: Editor-Farben (src/editor/editor_colors.h) und ihr Zusammenspiel mit
//  editor_settings.h.
//
//  Wichtigste Prüfung: die Standardwerte sind GENAU die bisherigen Konstanten
//  aus dem Rendercode. Ohne gespeicherte Änderung darf sich das Bild nicht
//  verändern.
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc src/editor/json.cpp tools/editor_colors_test.cpp -o colors_test
//    ./colors_test
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "editor/editor_colors.h"
#include "editor/editor_settings.h"
#include "editor/colors_layout.h"

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
}

static std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::string();
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// Namen der Plätze, wie sie im Rendercode stehen - der Vertrag unten prüft,
// dass jeder Platz auch wirklich benutzt wird.
static const char* slot_name(int i) {
    static const char* namen[EDITOR_COLOR_COUNT] = {
        "EditorColorNpc", "EditorColorNpcPath", "EditorColorSignPost", "EditorColorSignBoard",
        "EditorColorEvent", "EditorColorSelection", "EditorColorProjectStart",
        "EditorColorPlacePreview", "EditorColorBrushPaint", "EditorColorBrushErase",
        "EditorColorBrushHeight", "EditorColorBrushSink", "EditorColorBlocked",
        "EditorColorGrid"};
    return namen[i];
}

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    std::printf("== Standard = bisheriges Bild ==\n");
    check("alle 13 Farben haben die bisherigen Konstanten",
          [] {
              const EditorColors frisch;
              const std::uint32_t erwartet[EDITOR_COLOR_COUNT] = {
                  0xC49A6C, 0x45B7F3, 0x76502F, 0xD5AB69, 0xA96BE0, 0xFFE066, 0x38E0A0,
                  0xFFE27A, 0x66CCFF, 0xFF6060, 0xFF8830, 0x4FA3FF, 0xFF5A5A, 0x9FB3C8};
              for (int i = 0; i < EDITOR_COLOR_COUNT; ++i)
                  if (frisch.value[i] != erwartet[i]) return false;
              return EDITOR_COLOR_COUNT == 14 && !frisch.changed();
          }());
    check("jeder Platz hat Schlüssel und Anzeige",
          [] {
              const EditorColorSpec* specs = editor_color_specs();
              for (int i = 0; i < EDITOR_COLOR_COUNT; ++i)
                  if (!specs[i].key || !*specs[i].key || !specs[i].label || !*specs[i].label)
                      return false;
              return true;
          }());
    check("Schlüssel sind eindeutig",
          [] {
              const EditorColorSpec* specs = editor_color_specs();
              for (int i = 0; i < EDITOR_COLOR_COUNT; ++i)
                  for (int j = i + 1; j < EDITOR_COLOR_COUNT; ++j)
                      if (std::string(specs[i].key) == specs[j].key) return false;
              return true;
          }());
    check("Platzprüfung lässt nur gültige Indizes durch",
          editor_color_slot_valid(0) && editor_color_slot_valid(EDITOR_COLOR_COUNT - 1) &&
          !editor_color_slot_valid(-1) && !editor_color_slot_valid(EDITOR_COLOR_COUNT));

    std::printf("== Hex-Text ==\n");
    check("Hex lesen mit und ohne Raute, groß und klein",
          [] {
              std::uint32_t v = 0;
              return editor_color_parse_hex("#C49A6C", v) && v == 0xC49A6C &&
                     editor_color_parse_hex("c49a6c", v) && v == 0xC49A6C &&
                     editor_color_parse_hex("  #ffffff  ", v) && v == 0xFFFFFF &&
                     editor_color_parse_hex("000000", v) && v == 0;
          }());
    check("unbrauchbarer Hex-Text wird abgewiesen, nicht geraten",
          [] {
              std::uint32_t v = 0x123456;
              const bool a = !editor_color_parse_hex("", v);
              const bool b = !editor_color_parse_hex("#fff", v);
              const bool c = !editor_color_parse_hex("#GGGGGG", v);
              const bool d = !editor_color_parse_hex("#1234567", v);
              const bool e = !editor_color_parse_hex("12 34 56", v);
              const bool f = !editor_color_parse_hex("rgb(1,2,3)", v);
              return a && b && c && d && e && f && v == 0x123456;
          }());
    check("Hex schreiben ist immer #RRGGBB in Großbuchstaben",
          editor_color_hex(0xC49A6C) == "#C49A6C" &&
          editor_color_hex(0x00000A) == "#00000A" &&
          editor_color_hex(0xFFFFFF) == "#FFFFFF");
    check("Hin und zurück ergibt dieselbe Farbe",
          [] {
              for (std::uint32_t farbe : {0u, 0x123456u, 0xFFFFFFu, 0xA96BE0u}) {
                  std::uint32_t zurueck = 0;
                  if (!editor_color_parse_hex(editor_color_hex(farbe), zurueck)) return false;
                  if (zurueck != farbe) return false;
              }
              return true;
          }());
    check("COLORREF vertauscht Rot und Blau, zweimal ist Identität",
          editor_color_bgr(0x112233) == 0x332211 &&
          editor_color_from_bgr(editor_color_bgr(0xC49A6C)) == 0xC49A6C &&
          editor_color_bgr(0x00FF00) == 0x00FF00);

    std::printf("== Speichern und Laden ==\n");
    check("unveränderte Palette schreibt keinen Schlüssel",
          [] {
              const EditorSettings frisch;
              return editor_settings_to_json(frisch).find("colors") == nullptr;
          }());
    check("nur geänderte Farben werden geschrieben",
          [] {
              EditorColors farben;
              farben.value[EditorColorEvent] = 0x00FF00;
              const JsonValue gespeichert = editor_colors_to_json(farben);
              return gespeichert.obj.size() == 1 &&
                     gespeichert.find("event") != nullptr &&
                     gespeichert.find("event")->str == "#00FF00" &&
                     gespeichert.find("npc") == nullptr;
          }());
    check("Palette übersteht Speichern und Laden der Einstellungen",
          [] {
              EditorSettings einstellungen;
              einstellungen.colors.value[EditorColorNpc] = 0x102030;
              einstellungen.colors.value[EditorColorBlocked] = 0x000000;
              const EditorSettings back = editor_settings_parse(editor_settings_serialize(einstellungen));
              return back.colors.value[EditorColorNpc] == 0x102030 &&
                     back.colors.value[EditorColorBlocked] == 0x000000 &&
                     back.colors.value[EditorColorEvent] == 0xA96BE0 &&
                     back.colors.changed();
          }());
    check("alte Datei ohne colors bleibt beim Standard",
          [] {
              const EditorSettings back = editor_settings_parse(R"({"version":1,"last_project":"dorf"})");
              return !back.colors.changed() && back.last_project == "dorf";
          }());
    check("unbrauchbare Farbangaben fallen auf den Standard zurück",
          [] {
              const EditorSettings back = editor_settings_parse(
                  R"({"colors":{"npc":"kein Hex","event":16777216,"selection":"#010203"}})");
              return back.colors.value[EditorColorNpc] == 0xC49A6C &&
                     back.colors.value[EditorColorEvent] == 0xA96BE0 &&
                     back.colors.value[EditorColorSelection] == 0x010203;
          }());
    check("Zahlwert wird als 0xRRGGBB verstanden (Altdaten)",
          [] {
              const EditorSettings back = editor_settings_parse(R"({"colors":{"npc":12884588}})");
              return back.colors.value[EditorColorNpc] == 0xC49A6C;
          }());
    check("fremde Schlüssel in colors bleiben erhalten",
          [] {
              const EditorSettings back = editor_settings_parse(
                  R"({"colors":{"npc":"#000000","mein_feld":"bleibt"}})");
              const JsonValue gespeichert = editor_settings_to_json(back);
              const JsonValue* farben = gespeichert.find("colors");
              return farben && farben->find("mein_feld") &&
                     farben->find("mein_feld")->str == "bleibt";
          }());
    check("colors bleibt neben anderen Feldern erhalten",
          [] {
              const EditorSettings back = editor_settings_parse(
                  R"({"colors":{"event":"#00FF00"},"last_project":"dorf","mein_feld":7})");
              const JsonValue gespeichert = editor_settings_to_json(back);
              return back.colors.value[EditorColorEvent] == 0x00FF00 &&
                     gespeichert.find("last_project") && gespeichert.find("mein_feld");
          }());
    check("Kurzfassung nennt Zahl oder Standard",
          [] {
              EditorColors farben;
              if (editor_colors_summary(farben) != "Standardfarben") return false;
              farben.value[EditorColorNpc] = 0;
              farben.value[EditorColorEvent] = 0;
              return editor_colors_summary(farben) == "2 von 14 Farben geändert";
          }());
    check("Zurücksetzen aller Farben ergibt wieder den Standard",
          [] {
              EditorColors farben;
              farben.value[EditorColorNpc] = 0x111111;
              farben = EditorColors{};
              return !farben.changed() && editor_colors_to_json(farben).obj.empty();
          }());

    std::printf("== Dialogfläche ==\n");
    check("alle Controls passen in die Fläche",
          colors_control_fits(12 + 240, 32 + 300) &&      // Liste
          colors_control_fits(268 + 232, 32 + 60) &&      // Muster
          colors_control_fits(330 + 170, 100 + 24) &&     // Hex-Feld
          colors_control_fits(268 + 232, 200 + 28) &&     // Zurücksetzen
          colors_control_fits(268 + 232, 240 + 70) &&     // Status
          colors_control_fits(12 + 180, 346 + 28) &&      // Alle zurücksetzen
          colors_control_fits(390 + 118, 346 + 28) &&     // Schließen
          colors_control_fits(12 + 496, 382 + 30));       // Hinweis
    check("außerhalb und negative Kanten werden abgelehnt",
          !colors_control_fits(COLORS_CLIENT_WIDTH + 1, 10) &&
          !colors_control_fits(10, COLORS_CLIENT_HEIGHT + 1) &&
          !colors_control_fits(-1, 10));

    std::printf("== Vertrag gegen den Rendercode ==\n");
    const std::string source = read_text(root + "/src/editor/editor_main.cpp");
    check("editor_main.cpp wurde gelesen", source.size() > 100000);
    check("jeder Farbplatz wird beim Zeichnen benutzt",
          [&] {
              for (int i = 0; i < EDITOR_COLOR_COUNT; ++i) {
                  const std::string verwendung =
                      std::string("g.settings.colors.value[") + slot_name(i) + "]";
                  if (source.find(verwendung) == std::string::npos) {
                      std::printf("      unbenutzt: %s\n", slot_name(i));
                      return false;
                  }
              }
              return true;
          }());
    check("die alten Farbkonstanten sind aus dem Rendercode verschwunden",
          [&] {
              const char* alt[] = {"0xC49A6C", "0x45B7F3", "0x76502F", "0xD5AB69", "0xA96BE0",
                                   "0xFFE066", "0x38E0A0", "0xFFE27A", "0x66CCFF", "0xFF6060",
                                   "0xFF8830", "0x4FA3FF", "0xFF5A5A", "0x9FB3C8"};
              for (const char* konstante : alt)
                  if (source.find(konstante) != std::string::npos) {
                      std::printf("      noch fest verdrahtet: %s\n", konstante);
                      return false;
                  }
              return true;
          }());
    check("Farben-Dialog ist im Menü verdrahtet",
          source.find("case ID_MENU_COLORS:") != std::string::npos &&
          source.find("open_colors_dialog()") != std::string::npos);

    std::printf("EDITOR-FARBEN: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
