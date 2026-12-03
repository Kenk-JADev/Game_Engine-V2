// ============================================================================
//  B9: Kontexthilfe (src/editor/help_context.h) - F1 erklärt das Fenster, das
//  gerade vorne ist.
//
//  Wichtigster Vertrag: JEDE im Editor registrierte Fensterklasse hat einen
//  Abschnitt, außer den reinen Hilfsklassen (Scroll-Panel, Zeilenrand,
//  3D-Ansicht). Wer einen neuen Dialog baut, bekommt den Hinweis vom Test.
//
//  Zweiter Vertrag: die Zuordnung ist auch verdrahtet - F1 fragt das Fenster,
//  das Hilfe-Fenster hat drei Reiter, und der Menüeintrag existiert.
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc tools/help_context_test.cpp -o help_context_test
//    ./help_context_test <Repo-Wurzel>
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "editor/help_context.h"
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

// Alle Fensterklassen, die der Editor registriert (lpszClassName = L"...").
static std::vector<std::string> registered_classes(const std::string& text) {
    std::vector<std::string> klassen;
    const std::string muster = "lpszClassName = L\"";
    std::size_t pos = 0;
    while ((pos = text.find(muster, pos)) != std::string::npos) {
        const std::size_t start = pos + muster.size();
        const std::size_t ende = text.find('"', start);
        if (ende == std::string::npos) break;
        klassen.push_back(text.substr(start, ende - start));
        pos = ende;
    }
    return klassen;
}

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    const std::string editor = read_text(root + "/src/editor/editor_main.cpp");
    const std::string help_win = read_text(root + "/src/editor/help_dialog_win.h");
    const std::string shortcuts = read_text(root + "/src/editor/shortcut_catalog.h");
    const std::string help_text = read_text(root + "/src/editor/help_text.h");

    std::printf("== Katalog ==\n");
    check("Katalog ist gefüllt", help_context_count() >= 20);
    check("Platz 0 ist das Hauptfenster",
          std::string(help_context_specs()[0].window_class) == "RuneEditorMain");
    check("Schlüssel und Klassen sind eindeutig",
          [] {
              std::set<std::string> keys, klassen;
              for (const HelpContextSpec& s : help_context_specs())
                  if (!keys.insert(s.key).second || !klassen.insert(s.window_class).second)
                      return false;
              return true;
          }());
    check("jede Zeile hat Titel und Erklärung",
          [] {
              for (const HelpContextSpec& s : help_context_specs())
                  if (!s.title || !*s.title || !s.text || std::string(s.text).size() < 80)
                      return false;
              return true;
          }());
    check("Titel passen in die Liste (max. 40 Zeichen)",
          [] {
              for (const HelpContextSpec& s : help_context_specs())
                  if (std::string(s.title).size() > 40) {
                      std::printf("      zu lang: %s\n", s.title);
                      return false;
                  }
              return true;
          }());
    check("Erklärungen nutzen LF, nicht CRLF",
          [] {
              for (const HelpContextSpec& s : help_context_specs())
                  if (std::string(s.text).find('\r') != std::string::npos) return false;
              return true;
          }());
    check("Suche über Klasse und Schlüssel liefert denselben Platz",
          [] {
              for (int i = 0; i < help_context_count(); ++i) {
                  const HelpContextSpec& s = help_context_specs()[static_cast<size_t>(i)];
                  if (help_context_index_for_class(s.window_class) != i) return false;
                  if (help_context_index_for_key(s.key) != i) return false;
              }
              return true;
          }());
    check("unbekannte Klasse und unbekannter Schlüssel ergeben -1",
          help_context_index_for_class("GibtEsNicht") == -1 &&
          help_context_index_for_key("gibtsnicht") == -1 &&
          !help_context_index_valid(-1) &&
          !help_context_index_valid(help_context_count()));
    check("Seitentext nennt Titel und die anderen Reiter",
          [] {
              const std::string text = help_context_page_text(
                  help_context_index_for_key("database"));
              return text.find("Datenbank (F9)") != std::string::npos &&
                     text.find("Tastenkürzel") != std::string::npos &&
                     help_context_page_text(-1).empty();
          }());
    check("Hilfsklassen sind als solche benannt",
          help_context_is_helper_class("RuneEditorScrollPanel") &&
          help_context_is_helper_class("RuneEditorScriptGutter") &&
          help_context_is_helper_class("RuneEditorView") &&
          !help_context_is_helper_class("RuneEditorDbDlg"));

    std::printf("== Vertrag gegen die Quellen ==\n");
    check("Quellen gelesen", editor.size() > 100000 && help_win.size() > 3000);
    check("jede registrierte Fensterklasse hat einen Abschnitt",
          [&] {
              // Die Klassen stehen in editor_main.cpp und in den Fenster-Headern.
              const char* dateien[] = {
                  "editor_main.cpp", "colors_dialog_win.h", "first_run_dialog_win.h",
                  "help_dialog_win.h", "undo_history_win.h", "script_dialog_win.h",
                  "script_search_win.h", "script_backtrace_win.h", "playtest_dialog_win.h",
                  "placement_dialog.h", "graphic_browser_win.h", "event_asset_browser_win.h",
                  "event_command_dialog_win.h", "event_command_settings_win.h",
                  "main_panel_win.h"};
              for (const char* d : dateien) {
                  for (const std::string& klasse :
                       registered_classes(read_text(root + "/src/editor/" + d))) {
                      if (help_context_is_helper_class(klasse)) continue;
                      if (help_context_index_for_class(klasse) < 0) {
                          std::printf("      ohne Hilfe: %s (%s)\n", klasse.c_str(), d);
                          return false;
                      }
                  }
              }
              return true;
          }());
    check("kein Abschnitt zeigt auf eine Klasse, die es nicht gibt",
          [&] {
              std::set<std::string> vorhanden;
              const char* dateien[] = {
                  "editor_main.cpp", "colors_dialog_win.h", "first_run_dialog_win.h",
                  "help_dialog_win.h", "undo_history_win.h", "script_dialog_win.h",
                  "script_search_win.h", "script_backtrace_win.h", "playtest_dialog_win.h",
                  "placement_dialog.h", "graphic_browser_win.h", "event_asset_browser_win.h",
                  "event_command_dialog_win.h", "event_command_settings_win.h",
                  "main_panel_win.h"};
              for (const char* d : dateien)
                  for (const std::string& klasse :
                       registered_classes(read_text(root + "/src/editor/" + d)))
                      vorhanden.insert(klasse);
              for (const HelpContextSpec& s : help_context_specs())
                  if (!vorhanden.count(s.window_class)) {
                      std::printf("      erfunden: %s\n", s.window_class);
                      return false;
                  }
              return true;
          }());
    check("F1 fragt das Fenster, das vorne ist",
          editor.find("help_context_for_window(GetForegroundWindow())") != std::string::npos &&
          editor.find("if (index >= 0) open_help_context(index);") != std::string::npos);
    check("Umschalt+F1 bleibt die Kürzel-Übersicht",
          editor.find("PostMessageW(g.main, WM_COMMAND, ID_MENU_SHORTCUTS, 0);") !=
              std::string::npos);
    check("Hauptfenster bleibt beim allgemeinen Text",
          help_win.find("return index > 0 ? index : -1;") != std::string::npos);
    check("Menüeintrag ist definiert und behandelt",
          editor.find("ID_MENU_HELP_CONTEXT = 142") != std::string::npos &&
          editor.find("case ID_MENU_HELP_CONTEXT:") != std::string::npos &&
          editor.find("L\"Dialoge...\"") != std::string::npos);
    check("Hilfe-Fenster hat drei Reiter und die beiden Controls",
          HELP_PAGE_COUNT == 3 &&
          help_win.find("L\"Dialoge\" }") != std::string::npos &&
          help_win.find("for (int i = 0; i < HELP_PAGE_COUNT; ++i)") != std::string::npos &&
          help_win.find("IDHELP_CTX_LIST") != std::string::npos &&
          help_win.find("IDHELP_CTX_TEXT") != std::string::npos);
    check("modale Dialoge fragen F1 selbst ab",
          [&] {
              // Diese Fenster haben eine eigene Nachrichtenschleife; die
              // F-Tasten-Abfrage der Hauptschleife läuft dort nicht.
              struct Ziel { const char* datei; const char* aufruf; };
              const Ziel ziele[] = {
                  {"editor_main.cpp", "if (help_context_handle_f1(msg)) continue;"},
                  {"placement_dialog.h", "if (help_context_handle_f1(msg)) continue;"},
                  {"playtest_dialog_win.h", "if (help_context_handle_f1(m)) continue;"},
                  {"graphic_browser_win.h", "if (help_context_handle_f1(m)) continue;"},
                  {"event_asset_browser_win.h", "if (help_context_handle_f1(m)) continue;"}};
              for (const Ziel& z : ziele) {
                  const std::string text = read_text(root + "/src/editor/" + z.datei);
                  if (text.find(z.aufruf) == std::string::npos) {
                      std::printf("      fehlt: %s in %s\n", z.aufruf, z.datei);
                      return false;
                  }
              }
              return help_win.find("bool help_context_handle_f1(const MSG& msg)") !=
                     std::string::npos;
          }());
    check("Kürzel-Katalog und Bedienungtext nennen die Kontexthilfe",
          shortcuts.find("ID_MENU_HELP_CONTEXT") != std::string::npos &&
          help_text.find("F1 erklärt das Fenster") != std::string::npos);

    std::printf("== Fläche ==\n");
    check("Liste und Text passen in das Hilfe-Fenster",
          help_control_fits(HELP_CTX_LIST_X + HELP_CTX_LIST_W,
                            HELP_CTX_LIST_Y + HELP_CTX_LIST_H) &&
          help_control_fits(HELP_CTX_TEXT_X + HELP_CTX_TEXT_W,
                            HELP_CTX_TEXT_Y + HELP_CTX_TEXT_H));
    check("Liste und Text überlappen nicht",
          HELP_CTX_LIST_X + HELP_CTX_LIST_W <= HELP_CTX_TEXT_X);

    std::printf("== Fläche bei Größenänderung (P1 3.1) ==\n");
    check("Entwurf 720x520 entspricht den bisherigen Kanten",
          [] {
              const HelpLayout l = help_layout(HELP_CLIENT_WIDTH, HELP_CLIENT_HEIGHT);
              return l.tabs.x == 12 && l.tabs.y == 10 &&
                     l.tabs.w == 696 && l.tabs.h == 462 &&
                     l.usage.x == 20 && l.usage.y == 42 &&
                     l.usage.w == 676 && l.usage.h == 420 &&
                     l.search.x == 20 && l.search.y == 42 &&
                     l.search.w == 300 && l.search.h == 24 &&
                     l.count.x == 332 && l.count.y == 46 &&
                     l.count.w == 364 && l.count.h == 20 &&
                     l.list.x == 20 && l.list.y == 74 &&
                     l.list.w == 676 && l.list.h == 388 &&
                     l.ctx_list.x == HELP_CTX_LIST_X && l.ctx_list.y == HELP_CTX_LIST_Y &&
                     l.ctx_list.w == HELP_CTX_LIST_W && l.ctx_list.h == HELP_CTX_LIST_H &&
                     l.ctx_text.x == HELP_CTX_TEXT_X && l.ctx_text.y == HELP_CTX_TEXT_Y &&
                     l.ctx_text.w == HELP_CTX_TEXT_W && l.ctx_text.h == HELP_CTX_TEXT_H &&
                     l.hint.x == 12 && l.hint.y == 484 &&
                     l.hint.w == 560 && l.hint.h == 20 &&
                     l.close.x == 596 && l.close.y == 480 &&
                     l.close.w == 112 && l.close.h == 28;
          }());
    check("Mindestgröße: alle Controls passen hinein",
          help_layout_fits(help_layout(HELP_MIN_WIDTH, HELP_MIN_HEIGHT),
                           HELP_MIN_WIDTH, HELP_MIN_HEIGHT));
    check("kleinere Flächen werden auf die Mindestgröße begrenzt",
          help_layout_fits(help_layout(200, 100), HELP_MIN_WIDTH, HELP_MIN_HEIGHT) &&
          help_layout(200, 100).tabs.w ==
              help_layout(HELP_MIN_WIDTH, HELP_MIN_HEIGHT).tabs.w);
    check("große Fläche: alle Controls passen und wachsen mit",
          [] {
              const int w = 1600, h = 1000;
              const HelpLayout l = help_layout(w, h);
              return help_layout_fits(l, w, h) &&
                     l.ctx_text.w > HELP_CTX_TEXT_W &&
                     l.list.w > 676 &&
                     l.tabs.w == w - 2 * HELP_MARGIN &&
                     l.close.x + l.close.w == w - HELP_MARGIN &&
                     l.close.y + l.close.h == h - HELP_MARGIN;
          }());
    check("Suchzeile, Dialogspalten und Knopfreihe überlappen nicht",
          [] {
              const int groessen[][2] = {
                  {HELP_MIN_WIDTH, HELP_MIN_HEIGHT},
                  {HELP_CLIENT_WIDTH, HELP_CLIENT_HEIGHT},
                  {1600, 1000}};
              for (const auto& g : groessen) {
                  const HelpLayout l = help_layout(g[0], g[1]);
                  if (help_rects_overlap(l.search, l.count) ||
                      help_rects_overlap(l.ctx_list, l.ctx_text) ||
                      help_rects_overlap(l.hint, l.close) ||
                      help_rects_overlap(l.list, l.close) ||
                      help_rects_overlap(l.list, l.hint)) return false;
              }
              return true;
          }());
    check("Fenster rechnet bei WM_SIZE neu und setzt eine Untergrenze",
          help_win.find("case WM_SIZE:") != std::string::npos &&
          help_win.find("help_layout_apply(h)") != std::string::npos &&
          help_win.find("case WM_GETMINMAXINFO:") != std::string::npos &&
          help_win.find("HELP_MIN_WIDTH") != std::string::npos);

    std::printf("\nKONTEXTHILFE: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
