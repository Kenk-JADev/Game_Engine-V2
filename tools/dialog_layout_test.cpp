// ============================================================================
//  B9/P1 3.2: Gemeinsame Dialogmaße (src/editor/dialog_layout.h) und der
//  Vertrag der B8/B9-Fenster:
//
//    * CreateWindowExW bekommt Außenmaße (Clientmaß + Rahmen aus
//      AdjustWindowRectExForDpi), nicht das nackte Clientmaß.
//    * Jedes Fenster behandelt WM_DPICHANGED: Font, Kinder und Tooltip folgen.
//    * Eine einheitliche Knopfhöhe (DIALOG_BUTTON_HEIGHT) für alle fünf
//      Dialoge; der Erststart ist nicht mehr niedriger als die übrigen.
//
//  Die Rechnung selbst ist portabel und wird hier direkt geprüft; die Quellen
//  prüfen, dass die Win32-Schicht sie auch benutzt.
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc tools/dialog_layout_test.cpp -o dialog_layout_test
//    ./dialog_layout_test <Repo-Wurzel>
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "editor/colors_layout.h"
#include "editor/dialog_layout.h"
#include "editor/first_run.h"
#include "editor/first_run_layout.h"
#include "editor/help_layout.h"
#include "editor/playtest_layout.h"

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

int main(int argc, char** argv) {
    const std::string root = argc > 1 ? argv[1] : ".";

    std::printf("== Gemeinsame Maße ==\n");
    check("eine Knopfhöhe für alle Dialoge",
          DIALOG_BUTTON_HEIGHT == 28 &&
          HELP_BUTTON_HEIGHT == DIALOG_BUTTON_HEIGHT &&
          FIRST_RUN_BUTTON_HEIGHT == DIALOG_BUTTON_HEIGHT &&
          FIRST_RUN_ACTION_HEIGHT == DIALOG_BUTTON_HEIGHT);
    check("96 DPI bleibt unverändert (Entwurfsmaße)",
          dialog_scale(12, 96) == 12 &&
          dialog_scale(28, 96) == 28 &&
          dialog_rescale(720, 96, 96) == 720);
    check("Skalierung folgt der DPI (125/150/200 %)",
          dialog_scale(28, 120) == 35 &&
          dialog_scale(28, 144) == 42 &&
          dialog_scale(28, 192) == 56);
    check("Rückskalierung ist verlustfrei bei gleicher DPI",
          dialog_rescale(dialog_scale(720, 144), 144, 96) == 720 &&
          dialog_rescale(dialog_scale(520, 192), 192, 96) == 520);
    check("ungültige DPI-Werte fallen auf 96 zurück",
          dialog_scale(28, 0) == 28 &&
          dialog_rescale(28, 0, 0) == 28);

    std::printf("== Außenmaß aus Clientmaß ==\n");
    check("Rahmen und Titel kommen hinzu",
          dialog_outer_size(720, 520, 16, 39).width == 736 &&
          dialog_outer_size(720, 520, 16, 39).height == 559);
    check("negative Rahmenzugaben vergrößern das Fenster nicht",
          dialog_outer_size(460, 424, -20, -10).width == 460 &&
          dialog_outer_size(460, 424, -20, -10).height == 424);
    check("negative Clientmaße werden auf 0 begrenzt",
          dialog_outer_size(-5, -7, 16, 39).width == 16 &&
          dialog_outer_size(-5, -7, 16, 39).height == 39);
    check("Außenmaß ist nie kleiner als das Clientmaß",
          [&] {
              const int clients[][2] = {
                  {HELP_CLIENT_WIDTH, HELP_CLIENT_HEIGHT},
                  {UNDO_HISTORY_CLIENT_WIDTH, UNDO_HISTORY_CLIENT_HEIGHT},
                  {COLORS_CLIENT_WIDTH, COLORS_CLIENT_HEIGHT},
                  {FIRST_RUN_CLIENT_WIDTH, FIRST_RUN_CLIENT_HEIGHT},
                  {PLAYTEST_CLIENT_WIDTH, PLAYTEST_CLIENT_HEIGHT}};
              for (const auto& c : clients) {
                  const DialogOuterSize s = dialog_outer_size(c[0], c[1], 16, 39);
                  if (s.width < c[0] || s.height < c[1]) return false;
              }
              return true;
          }());

    std::printf("== Erststart: Zeilen mit der neuen Knopfhöhe ==\n");
    check("alle vier Schrittzeilen passen samt Knopf",
          [] {
              for (int i = 0; i < FIRST_RUN_STEPS; ++i) {
                  const int y = FIRST_RUN_ROW_TOP + i * FIRST_RUN_ROW_STEP;
                  if (!first_run_control_fits(FIRST_RUN_MARGIN + 470, y + FIRST_RUN_TITLE_HEIGHT))
                      return false;
                  if (!first_run_control_fits(28 + 454, y + FIRST_RUN_HINT_TOP + FIRST_RUN_HINT_HEIGHT))
                      return false;
                  if (!first_run_control_fits(232 + 250, y + FIRST_RUN_BUTTON_TOP + FIRST_RUN_BUTTON_HEIGHT))
                      return false;
              }
              return true;
          }());
    check("Knopf und nächste Zeile überlappen nicht",
          FIRST_RUN_BUTTON_TOP + FIRST_RUN_BUTTON_HEIGHT <= FIRST_RUN_ROW_STEP);
    check("Status, Knopfreihe und Häkchen passen in die Fläche",
          first_run_control_fits(12 + 470, FIRST_RUN_STATUS_TOP + FIRST_RUN_STATUS_HEIGHT) &&
          first_run_control_fits(232 + 130, FIRST_RUN_ACTIONS_TOP + FIRST_RUN_ACTION_HEIGHT) &&
          first_run_control_fits(372 + 110, FIRST_RUN_ACTIONS_TOP + FIRST_RUN_ACTION_HEIGHT) &&
          first_run_control_fits(12 + 300, FIRST_RUN_CHECK_TOP + FIRST_RUN_CHECK_HEIGHT));
    check("Status und Knopfreihe überlappen nicht",
          FIRST_RUN_STATUS_TOP + FIRST_RUN_STATUS_HEIGHT <= FIRST_RUN_ACTIONS_TOP &&
          FIRST_RUN_ACTIONS_TOP + FIRST_RUN_ACTION_HEIGHT <= FIRST_RUN_CHECK_TOP);

    std::printf("== Vertrag gegen die Fensterquellen ==\n");
    struct Ziel {
        const char* datei;
        const char* dpi_aufruf;
        const char* attach_aufruf;
        const char* knopfhoehe;
    };
    const Ziel ziele[] = {
        {"help_dialog_win.h", "dialog_set_fonts(h, next, g_help.font)",
         "tooltip_attach(g_help.win, g_help.dpi)", "HELP_BUTTON_HEIGHT"},
        {"undo_history_win.h", "dialog_dpi_changed(h, wp, lp, g_uh.dpi, g_uh.font)",
         "tooltip_attach(g_uh.win, g_uh.dpi)", "DIALOG_BUTTON_HEIGHT"},
        {"colors_dialog_win.h", "dialog_dpi_changed(h, wp, lp, g_clr.dpi, g_clr.font)",
         "tooltip_attach(g_clr.win, g_clr.dpi)", "DIALOG_BUTTON_HEIGHT"},
        {"first_run_dialog_win.h", "dialog_dpi_changed(h, wp, lp, g_fr.dpi, g_fr.font)",
         "tooltip_attach(g_fr.win, g_fr.dpi)", "FIRST_RUN_BUTTON_HEIGHT"},
        {"playtest_dialog_win.h", "dialog_dpi_changed(h, wp, lp, g_pt.dpi, g_pt.font)",
         "tooltip_attach(g_pt.win, g_pt.dpi)", "DIALOG_BUTTON_HEIGHT"},
    };
    check("jede Quelle wurde gelesen",
          [&] {
              for (const Ziel& z : ziele)
                  if (read_text(root + "/src/editor/" + z.datei).size() < 1000) {
                      std::printf("      fehlt oder zu klein: %s\n", z.datei);
                      return false;
                  }
              return true;
          }());
    check("jedes Fenster behandelt WM_DPICHANGED",
          [&] {
              for (const Ziel& z : ziele) {
                  const std::string text = read_text(root + "/src/editor/" + z.datei);
                  if (text.find("case WM_DPICHANGED:") == std::string::npos ||
                      text.find(z.dpi_aufruf) == std::string::npos ||
                      text.find("tooltip_update_dpi(") == std::string::npos) {
                      std::printf("      ohne DPI-Behandlung: %s\n", z.datei);
                      return false;
                  }
              }
              return true;
          }());
    check("jedes Fenster erzeugt Clientmaß -> Außenmaß",
          [&] {
              for (const Ziel& z : ziele) {
                  const std::string text = read_text(root + "/src/editor/" + z.datei);
                  const std::size_t outer = text.find("dialog_client_to_outer(");
                  const std::size_t create = text.find("CreateWindowExW(WS_EX_DLGMODALFRAME");
                  if (outer == std::string::npos || create == std::string::npos ||
                      outer > create) {
                      std::printf("      Clientmaß als Außenmaß: %s\n", z.datei);
                      return false;
                  }
              }
              return true;
          }());
    check("jedes Fenster nutzt die gemeinsame Knopfhöhe",
          [&] {
              for (const Ziel& z : ziele) {
                  const std::string text = read_text(root + "/src/editor/" + z.datei);
                  if (text.find(z.knopfhoehe) == std::string::npos) {
                      std::printf("      ohne gemeinsame Knopfhöhe: %s\n", z.datei);
                      return false;
                  }
              }
              return true;
          }());
    check("Tooltip-Breite folgt der DPI",
          [&] {
              const std::string text = read_text(root + "/src/editor/tooltip_win.h");
              return text.find("TTM_SETMAXTIPWIDTH") != std::string::npos &&
                     text.find("tooltip_apply_dpi") != std::string::npos &&
                     text.find("tooltip_update_dpi") != std::string::npos &&
                     text.find("dialog_scale(TOOLTIP_MAX_WIDTH, dpi)") != std::string::npos;
          }());
    check("Win32-Schicht nutzt AdjustWindowRectExForDpi",
          [&] {
              const std::string text = read_text(root + "/src/editor/dialog_win.h");
              return text.find("AdjustWindowRectExForDpi") != std::string::npos &&
                     text.find("dialog_outer_size(") != std::string::npos &&
                     text.find("dialog_rescale_children(") != std::string::npos;
          }());
    check("Listenzeilen folgen dem Fontwechsel",
          [&] {
              const std::string text = read_text(root + "/src/editor/dialog_win.h");
              return text.find("GetTextMetricsW") != std::string::npos &&
                     text.find("LB_SETITEMHEIGHT") != std::string::npos;
          }());
    check("auch Sound- und Projekt-Dialog rechnen Außenmaße",
          [&] {
              const std::string editor = read_text(root + "/src/editor/editor_main.cpp");
              return editor.find("dialog_client_to_outer(snd_style") != std::string::npos &&
                     editor.find("dialog_client_to_outer(prj_style") != std::string::npos;
          }());
    check("dialog_layout.h ist auf Dateiebene eingebunden",
          [&] {
              const std::string editor = read_text(root + "/src/editor/editor_main.cpp");
              const std::size_t layout = editor.find("#include \"editor/dialog_layout.h\"");
              const std::size_t fenster = editor.find("#include \"editor/dialog_win.h\"");
              return layout != std::string::npos && fenster != std::string::npos &&
                     layout < fenster;
          }());

    std::printf("\nDIALOG-MASSE: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
