// ============================================================================
//  B9: Tastenkürzel-Übersicht (src/editor/shortcut_catalog.h) und Hilfetext.
//
//  Zwei Aufgaben:
//   1. Der Katalog selbst: wohlgeformt, ohne doppelte Kürzel im selben
//      Kontext, Suche und Übersichtstext brauchbar.
//   2. VERTRAG gegen editor_main.cpp: jede genannte Menü-Kennung muss dort
//      definiert UND behandelt sein, und jede F-Taste, die der Editor
//      auswertet, muss im Katalog stehen. Sonst zeigt die Hilfe etwas, das es
//      nicht gibt - oder verschweigt eine neue Taste.
//
//  Kopflos, ohne Win32:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc tools/shortcut_catalog_test.cpp -o shortcut_catalog_test
//    ./shortcut_catalog_test [repo-pfad]
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "editor/shortcut_catalog.h"
#include "editor/help_text.h"
#include "editor/help_layout.h"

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

static bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

// Längste Zeile in Zeichen (UTF-8-Folgebytes zählen nicht mit).
static std::size_t longest_line(const std::string& text) {
    std::size_t longest = 0, current = 0;
    for (unsigned char c : text) {
        if (c == '\n') { if (current > longest) longest = current; current = 0; continue; }
        if ((c & 0xC0) != 0x80) ++current;
    }
    return current > longest ? current : longest;
}

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    const std::string source = read_text(root + "/src/editor/editor_main.cpp");

    std::printf("== Katalog wohlgeformt ==\n");
    check("Katalog ist nicht leer und hat Gruppen",
          shortcut_catalog().size() >= 30 && shortcut_groups().size() >= 5);
    check("kein leeres Feld",
          [] {
              for (const ShortcutEntry& e : shortcut_catalog()) {
                  if (!e.keys || !*e.keys || !e.action || !*e.action ||
                      !e.group || !*e.group || !e.context || !*e.context || !e.command)
                      return false;
              }
              return true;
          }());
    check("kein Kürzel doppelt im selben Kontext",
          [] {
              const auto& k = shortcut_catalog();
              for (std::size_t i = 0; i < k.size(); ++i)
                  for (std::size_t j = i + 1; j < k.size(); ++j)
                      if (std::string(k[i].keys) == k[j].keys &&
                          std::string(k[i].context) == k[j].context) return false;
              return true;
          }());
    check("Gruppen stehen zusammenhängend (Reihenfolge der Übersicht)",
          [] {
              std::vector<std::string> gesehen;
              std::string letzte;
              for (const ShortcutEntry& e : shortcut_catalog()) {
                  if (e.group == letzte) continue;
                  for (const std::string& g : gesehen) if (g == e.group) return false;
                  gesehen.emplace_back(e.group);
                  letzte = e.group;
              }
              return true;
          }());

    std::printf("== Vertrag gegen editor_main.cpp ==\n");
    check("editor_main.cpp wurde gelesen", source.size() > 100000);
    check("jede genannte Menü-Kennung ist definiert",
          [&] {
              for (const ShortcutEntry& e : shortcut_catalog()) {
                  const std::string name = e.command;
                  if (name.empty()) continue;
                  if (!contains(source, name + " ") && !contains(source, name + "=")) {
                      std::printf("      fehlt: %s\n", name.c_str());
                      return false;
                  }
              }
              return true;
          }());
    check("jede genannte Menü-Kennung wird behandelt",
          [&] {
              for (const ShortcutEntry& e : shortcut_catalog()) {
                  const std::string name = e.command;
                  if (name.empty()) continue;
                  if (!contains(source, "case " + name + ":")) {
                      std::printf("      nicht behandelt: %s\n", name.c_str());
                      return false;
                  }
              }
              return true;
          }());
    check("jede ausgewertete F-Taste steht im Katalog",
          [&] {
              // Der Editor wertet F1..F11 in handle_shortcuts aus, F12 beim
              // Screenshot. Jede dieser Tasten muss dokumentiert sein.
              for (int nr = 1; nr <= 12; ++nr) {
                  const std::string taste = "VK_F" + std::to_string(nr);
                  // F1..F11 stehen in einer Tabelle und werden über
                  // "case VK_Fn:" verteilt, F12 direkt abgefragt. Beide
                  // Formen zählen - sonst prüft der Vertrag fast nichts.
                  if (!contains(source, "case " + taste + ":") &&
                      !contains(source, "GetAsyncKeyState(" + taste + ")")) continue;
                  const std::string kuerzel = "F" + std::to_string(nr);
                  bool da = false;
                  for (const ShortcutEntry& e : shortcut_catalog()) {
                      const std::string keys = e.keys;
                      if (keys == kuerzel || keys == "Umschalt+" + kuerzel) { da = true; break; }
                  }
                  if (!da) {
                      std::printf("      nicht dokumentiert: %s\n", kuerzel.c_str());
                      return false;
                  }
              }
              return true;
          }());
    check("die Umschalt-Varianten aus B8/B9 sind verdrahtet",
          contains(source, "ID_MENU_PLAYTEST_OPTIONS") &&
          contains(source, "ID_MENU_SHORTCUTS") &&
          contains(source, "ID_MENU_UNDO_HISTORY") &&
          contains(source, "GetKeyState(VK_SHIFT)"));

    std::printf("== Suche und Übersicht ==\n");
    check("leere Suche findet alle", shortcut_count() == shortcut_catalog().size());
    check("Suche ignoriert Groß/Klein und trifft Kürzel, Wirkung und Kontext",
          shortcut_count("strg") > 5 && shortcut_count("STRG") == shortcut_count("strg") &&
          shortcut_count("malen") >= 2 && shortcut_count("F11") >= 4 &&
          shortcut_count("3d-ansicht") >= 5);
    check("Suche ohne Treffer ist leer und wird erklärt",
          shortcut_count("gibtsnicht") == 0 &&
          shortcut_overview_text("gibtsnicht") == "Kein Kürzel passt zur Suche.\n");
    check("Übersicht enthält jede Gruppe und jedes Kürzel",
          [] {
              const std::string text = shortcut_overview_text();
              for (const std::string& g : shortcut_groups()) if (!contains(text, g)) return false;
              for (const ShortcutEntry& e : shortcut_catalog())
                  if (!contains(text, e.keys) || !contains(text, e.action)) return false;
              return true;
          }());
    check("gefilterte Übersicht zeigt nur Treffer",
          [] {
              const std::string text = shortcut_overview_text("Playtest");
              return contains(text, "F4") && !contains(text, "Sound-Test");
          }());
    check("Kontext erscheint nur, wenn er vom Editor abweicht",
          [] {
              for (const ShortcutEntry& e : shortcut_catalog()) {
                  const std::string zeile = shortcut_row_text(e);
                  const bool abweichend = std::string(e.context) != "Editor";
                  if (abweichend != contains(zeile, "[")) return false;
              }
              return true;
          }());
    check("Kürzel-Spalte ist ausgerichtet (Wirkung ab Spalte 18)",
          [] {
              for (const ShortcutEntry& e : shortcut_catalog()) {
                  const std::string zeile = shortcut_row_text(e);
                  const std::string keys = e.keys;
                  const std::string action = e.action;
                  // Kurze Kürzel werden auf 18 Stellen aufgefüllt, lange
                  // bekommen zwei Leerzeichen - die Wirkung beginnt also
                  // immer an einer berechenbaren Stelle.
                  const std::size_t ab = keys.size() < 18 ? 18 : keys.size() + 2;
                  if (zeile.compare(0, keys.size(), keys) != 0) return false;
                  if (zeile.compare(ab, action.size(), action) != 0) return false;
                  for (std::size_t i = keys.size(); i < ab; ++i)
                      if (zeile[i] != ' ') return false;
              }
              return true;
          }());

    std::printf("== Hilfetext ==\n");
    const std::string hilfe = help_usage_text();
    check("Hilfetext ist gefüllt und nennt die wichtigsten Kürzel",
          hilfe.size() > 1500 && contains(hilfe, "Strg+Z") && contains(hilfe, "Strg+Y") &&
          contains(hilfe, "W/A/S/D") && contains(hilfe, "Mausrad"));
    check("Hilfetext nennt die neuen Fenster (B8/B9)",
          contains(hilfe, "Umschalt+F4") && contains(hilfe, "Strg+Umschalt+H") &&
          contains(hilfe, "Tastenkürzel"));
    check("Hilfetext behauptet nicht mehr 'ohne Titelbildschirm'",
          !contains(hilfe, "ohne Titelbildschirm"));
    check("keine Zeile zu breit für das Hilfe-Fenster",
          longest_line(hilfe) <= 88 && longest_line(shortcut_overview_text()) <= 110);
    check("Hilfetext endet ohne Leerzeile und hat echte Umbrüche",
          !hilfe.empty() && hilfe.back() != '\n' && contains(hilfe, "\n\n"));

    std::printf("KÜRZEL-KATALOG: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
