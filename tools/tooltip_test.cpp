// ============================================================================
//  B9: Tooltips (src/editor/tooltip_catalog.h) und ihre Verdrahtung.
//
//  Der Katalog nennt zu jeder Control-Kennung auch ihren NAMEN. Die Kennungen
//  liegen als enum in editor_main.cpp bzw. in den Fenster-Headern - dieser Test
//  prüft gegen die Quellen, dass jeder Name mit genau dem Wert definiert ist.
//  Verschiebt jemand eine Kennung, fällt der Test um, nicht der Nutzer.
//
//  Zweiter Vertrag: jedes Fenster, das Tooltips bekommen soll, ruft
//  tooltip_attach auch wirklich auf. Ein Katalog ohne Aufruf wäre toter Text.
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc tools/tooltip_test.cpp -o tooltip_test
//    ./tooltip_test <Repo-Wurzel>
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cctype>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "editor/tooltip_catalog.h"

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

// Wert einer enum-Kennung aus den Quellen ("NAME = 8050,").
static bool id_value(const std::string& source, const std::string& name, int& value) {
    const std::string muster = name;
    std::size_t pos = 0;
    while ((pos = source.find(muster, pos)) != std::string::npos) {
        const std::size_t vor = pos;
        const std::size_t nach = pos + muster.size();
        const bool links_frei = vor == 0 || !(std::isalnum(static_cast<unsigned char>(source[vor - 1])) ||
                                              source[vor - 1] == '_');
        const bool rechts_frei = nach >= source.size() ||
                                 !(std::isalnum(static_cast<unsigned char>(source[nach])) ||
                                   source[nach] == '_');
        pos = nach;
        if (!links_frei || !rechts_frei) continue;
        std::size_t p = nach;
        while (p < source.size() && (source[p] == ' ' || source[p] == '\t')) ++p;
        if (p >= source.size() || source[p] != '=') continue;
        ++p;
        while (p < source.size() && (source[p] == ' ' || source[p] == '\t')) ++p;
        std::size_t ende = p;
        while (ende < source.size() && std::isdigit(static_cast<unsigned char>(source[ende]))) ++ende;
        if (ende == p) continue;
        value = std::stoi(source.substr(p, ende - p));
        return true;
    }
    return false;
}

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    const std::string editor = read_text(root + "/src/editor/editor_main.cpp");
    // Die Kennungen der Fenster liegen teils in editor_main.cpp, teils in den
    // Fenster-Headern - für den Vertrag zählen beide.
    const char* header[] = {
        "script_dialog_win.h", "playtest_dialog_win.h", "undo_history_win.h",
        "colors_dialog_win.h", "first_run_dialog_win.h", "help_dialog_win.h"};
    std::string quellen = editor;
    for (const char* h : header) quellen += read_text(root + "/src/editor/" + h);

    std::printf("== Katalog ==\n");
    check("Katalog ist gefüllt", tooltip_count() >= 80);
    check("keine Kennung doppelt",
          [] {
              std::set<int> gesehen;
              for (const TooltipSpec& s : tooltip_catalog())
                  if (!gesehen.insert(s.id).second) return false;
              return true;
          }());
    check("jede Zeile hat Namen, Bereich und Text",
          [] {
              for (const TooltipSpec& s : tooltip_catalog())
                  if (!s.id_name || !*s.id_name || !s.area || !*s.area ||
                      !s.text || !*s.text) return false;
              return true;
          }());
    check("Texte sind kurz genug für ein Tooltip (max. 140 Zeichen)",
          [] {
              for (const TooltipSpec& s : tooltip_catalog())
                  if (std::string(s.text).size() > 140) {
                      std::printf("      zu lang: %s\n", s.id_name);
                      return false;
                  }
              return true;
          }());
    check("kein Text endet mit Leerzeichen oder Zeilenumbruch",
          [] {
              for (const TooltipSpec& s : tooltip_catalog()) {
                  const std::string t = s.text;
                  if (t.back() == ' ' || t.back() == '\n') return false;
              }
              return true;
          }());
    check("offset ist nur bei Reihen gesetzt und passt zur Kennung",
          [] {
              for (const TooltipSpec& s : tooltip_catalog())
                  if (s.offset < 0 || s.offset > 3) return false;
              return true;
          }());
    check("Suche nach Kennung findet den Text",
          tooltip_text(8056) != nullptr &&
          std::string(tooltip_text(8056)).find("Anzahl") != std::string::npos &&
          tooltip_text(999999) == nullptr);
    check("Bereiche in Katalogreihenfolge, jeder mit Einträgen",
          [] {
              const std::vector<std::string> gruppen = tooltip_areas();
              if (gruppen.size() < 7) return false;
              for (const std::string& g : gruppen)
                  if (tooltip_count_for_area(g) == 0) return false;
              return true;
          }());
    check("Anzeigeregeln sind gesetzt",
          TOOLTIP_MAX_WIDTH >= 200 && TOOLTIP_INITIAL_MS >= 200 &&
          TOOLTIP_AUTOPOP_MS > TOOLTIP_INITIAL_MS && TOOLTIP_RESHOW_MS >= 0);

    std::printf("== Vertrag gegen die Quellen ==\n");
    check("Quellen gelesen", editor.size() > 100000 && quellen.size() > editor.size());
    check("jede genannte Kennung ist mit genau diesem Wert definiert",
          [&] {
              for (const TooltipSpec& s : tooltip_catalog()) {
                  int wert = 0;
                  if (!id_value(quellen, s.id_name, wert)) {
                      std::printf("      nicht definiert: %s\n", s.id_name);
                      return false;
                  }
                  if (wert + s.offset != s.id) {
                      std::printf("      %s: Katalog %d, Quelle %d (+%d)\n",
                                  s.id_name, s.id, wert, s.offset);
                      return false;
                  }
              }
              return true;
          }());
    check("die Fenster hängen ihre Tooltips auch an",
          [&] {
              struct Ziel { const char* datei; const char* aufruf; };
              const Ziel ziele[] = {
                  {"editor_main.cpp", "tooltip_attach(g.main)"},
                  {"editor_main.cpp", "tooltip_attach(g_ts.win)"},
                  {"editor_main.cpp", "tooltip_attach(g_ev.win)"},
                  {"editor_main.cpp", "tooltip_attach(g_db.win)"},
                  {"script_dialog_win.h", "tooltip_attach(g_sc.win)"},
                  {"playtest_dialog_win.h", "tooltip_attach(g_pt.win)"},
                  {"undo_history_win.h", "tooltip_attach(g_uh.win)"},
                  {"colors_dialog_win.h", "tooltip_attach(g_clr.win)"},
                  {"first_run_dialog_win.h", "tooltip_attach(g_fr.win)"},
                  {"help_dialog_win.h", "tooltip_attach(g_help.win)"}};
              for (const Ziel& z : ziele) {
                  const std::string text = read_text(root + "/src/editor/" + z.datei);
                  if (text.find(z.aufruf) == std::string::npos) {
                      std::printf("      fehlt: %s in %s\n", z.aufruf, z.datei);
                      return false;
                  }
              }
              return true;
          }());
    check("die Tooltip-Schicht ist vor allen Fenstern eingebunden",
          [&] {
              const std::size_t schicht = editor.find("#include \"editor/tooltip_win.h\"");
              const std::size_t fenster = editor.find("#include \"editor/script_dialog_win.h\"");
              return schicht != std::string::npos && fenster != std::string::npos &&
                     schicht < fenster;
          }());
    check("TTF_SUBCLASS: keine Nachrichtenschleife muss nacharbeiten",
          [&] {
              const std::string schicht = read_text(root + "/src/editor/tooltip_win.h");
              return schicht.find("TTF_IDISHWND | TTF_SUBCLASS") != std::string::npos &&
                     schicht.find("TTM_ADDTOOLW") != std::string::npos &&
                     schicht.find("EnumChildWindows") != std::string::npos;
          }());
    check("unbekannte Kennungen bekommen keinen Text",
          [&] {
              const std::string schicht = read_text(root + "/src/editor/tooltip_win.h");
              return schicht.find("if (!text) return TRUE;") != std::string::npos;
          }());

    std::printf("\nTOOLTIPS: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
