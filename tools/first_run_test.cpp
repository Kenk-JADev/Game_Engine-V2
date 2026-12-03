// ============================================================================
//  B9: Geführter Erststart (src/editor/first_run.h) und Einstellungen.
//
//  Kopflos:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc src/editor/json.cpp tools/first_run_test.cpp -o first_run_test
//    ./first_run_test
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cstdio>
#include <string>

#include "editor/first_run.h"
#include "editor/editor_settings.h"
#include "editor/first_run_layout.h"

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
}

static FirstRunFacts facts(bool projekt, int karten, int events) {
    FirstRunFacts f;
    f.has_project = projekt;
    f.map_count = karten;
    f.event_count = events;
    return f;
}

int main() {
    std::printf("== Schritte und Erkennung ==\n");
    check("vier Schritte, jeder mit Titel, Hinweis und Knopf",
          [] {
              if (FIRST_RUN_STEPS != 4) return false;
              const FirstRunStepSpec* specs = first_run_specs();
              for (int i = 0; i < FIRST_RUN_STEPS; ++i)
                  if (!specs[i].key || !*specs[i].key || !specs[i].title || !*specs[i].title ||
                      !specs[i].hint || !*specs[i].hint || !specs[i].button || !*specs[i].button)
                      return false;
              return true;
          }());
    check("leerer Editor: nichts erledigt, Projekt ist der nächste Schritt",
          [] {
              const FirstRunState stand;
              const FirstRunFacts leer = facts(false, 0, 0);
              return first_run_done_count(stand, leer) == 0 &&
                     first_run_next_step(stand, leer) == FirstRunProject &&
                     !first_run_all_done(stand, leer);
          }());
    check("Karte ohne Projekt zählt nicht (Daten aus einem Fremdzustand)",
          [] {
              const FirstRunState stand;
              const FirstRunFacts f = facts(false, 3, 2);
              return !first_run_step_done(FirstRunMap, stand, f) &&
                     !first_run_step_done(FirstRunEvent, stand, f) &&
                     first_run_next_step(stand, f) == FirstRunProject;
          }());
    check("Event ohne Karte zählt nicht",
          [] {
              const FirstRunState stand;
              const FirstRunFacts f = facts(true, 0, 5);
              return first_run_step_done(FirstRunProject, stand, f) &&
                     !first_run_step_done(FirstRunMap, stand, f) &&
                     !first_run_step_done(FirstRunEvent, stand, f) &&
                     first_run_next_step(stand, f) == FirstRunMap;
          }());
    check("Projekt + Karte + Event: nur der Playtest fehlt",
          [] {
              FirstRunState stand;
              const FirstRunFacts f = facts(true, 2, 1);
              const bool offen = first_run_done_count(stand, f) == 3 &&
                                 first_run_next_step(stand, f) == FirstRunPlaytest;
              stand.playtest_done = true;
              return offen && first_run_all_done(stand, f) &&
                     first_run_next_step(stand, f) == -1;
          }());
    check("Playtest gilt auch ohne Karte (er lief ja)",
          [] {
              FirstRunState stand;
              stand.playtest_done = true;
              return first_run_step_done(FirstRunPlaytest, stand, facts(false, 0, 0)) &&
                     first_run_done_count(stand, facts(false, 0, 0)) == 1;
          }());
    check("ungültiger Schritt ist weder erledigt noch benannt",
          [] {
              const FirstRunState stand;
              const FirstRunFacts f = facts(true, 1, 1);
              return !first_run_step_done(-1, stand, f) &&
                     !first_run_step_done(FIRST_RUN_STEPS, stand, f) &&
                     first_run_step_line(-1, stand, f).empty() &&
                     first_run_step_line(FIRST_RUN_STEPS, stand, f).empty();
          }());

    std::printf("== Wann öffnet sich das Fenster? ==\n");
    check("beim leeren Editor öffnet es sich",
          first_run_should_open(FirstRunState{}, facts(false, 0, 0)));
    check("abgestellt öffnet es sich nicht",
          [] {
              FirstRunState stand;
              stand.dismissed = true;
              return !first_run_should_open(stand, facts(false, 0, 0));
          }());
    check("alles erledigt öffnet es sich nicht",
          [] {
              FirstRunState stand;
              stand.playtest_done = true;
              return !first_run_should_open(stand, facts(true, 1, 1));
          }());
    check("abgestellt und erledigt bleibt zu",
          [] {
              FirstRunState stand;
              stand.dismissed = true;
              stand.playtest_done = true;
              return !first_run_should_open(stand, facts(true, 1, 1));
          }());

    std::printf("== Anzeige ==\n");
    check("Zeilen zeigen erledigt und offen unterscheidbar",
          [] {
              FirstRunState stand;
              const FirstRunFacts f = facts(true, 1, 0);
              return first_run_step_line(FirstRunProject, stand, f) == "[x] 1. Projekt anlegen" &&
                     first_run_step_line(FirstRunEvent, stand, f) == "[ ] 3. Erstes Event";
          }());
    check("Zusammenfassung zählt und nennt den Abschluss",
          [] {
              FirstRunState stand;
              const FirstRunFacts f = facts(true, 1, 1);
              if (first_run_summary(stand, f) != "3 von 4 Schritten erledigt") return false;
              stand.playtest_done = true;
              return first_run_summary(stand, f) == "Alles erledigt - viel Spaß beim Bauen";
          }());

    std::printf("== Merken in den Einstellungen ==\n");
    check("frischer Zustand schreibt keinen Schlüssel",
          [] {
              const EditorSettings frisch;
              return editor_settings_to_json(frisch).find("first_run") == nullptr &&
                     !frisch.first_run.changed();
          }());
    check("Playtest und Abstellen überstehen Speichern und Laden",
          [] {
              EditorSettings einstellungen;
              einstellungen.first_run.playtest_done = true;
              einstellungen.first_run.dismissed = true;
              const EditorSettings back = editor_settings_parse(editor_settings_serialize(einstellungen));
              return back.first_run.playtest_done && back.first_run.dismissed;
          }());
    check("nur ein gesetztes Feld wird geschrieben",
          [] {
              FirstRunState stand;
              stand.playtest_done = true;
              const JsonValue gespeichert = first_run_to_json(stand);
              return gespeichert.obj.size() == 1 && gespeichert.find("playtest_done") != nullptr &&
                     gespeichert.find("dismissed") == nullptr;
          }());
    check("alte Datei ohne first_run bleibt beim frischen Zustand",
          [] {
              const EditorSettings back = editor_settings_parse(R"({"version":1,"last_project":"dorf"})");
              return !back.first_run.dismissed && !back.first_run.playtest_done &&
                     back.last_project == "dorf";
          }());
    check("unbrauchbare Angaben ergeben den frischen Zustand",
          [] {
              const EditorSettings back = editor_settings_parse(
                  R"({"first_run":{"dismissed":"ja","playtest_done":1}})");
              return !back.first_run.dismissed && !back.first_run.playtest_done;
          }());
    check("first_run bleibt neben colors und anderen Feldern erhalten",
          [] {
              const EditorSettings back = editor_settings_parse(
                  R"({"first_run":{"playtest_done":true},"colors":{"event":"#00FF00"},"last_project":"dorf"})");
              const JsonValue gespeichert = editor_settings_to_json(back);
              return back.first_run.playtest_done && gespeichert.find("colors") &&
                     gespeichert.find("first_run") && gespeichert.find("last_project");
          }());

    std::printf("== Fensterfläche ==\n");
    check("alle vier Schrittzeilen samt Knopf passen in die Fläche",
          [] {
              for (int i = 0; i < FIRST_RUN_STEPS; ++i) {
                  const int y = FIRST_RUN_ROW_TOP + i * FIRST_RUN_ROW_STEP;
                  if (!first_run_control_fits(FIRST_RUN_MARGIN + 470,
                                              y + FIRST_RUN_TITLE_HEIGHT)) return false;
                  if (!first_run_control_fits(28 + 454,
                                              y + FIRST_RUN_HINT_TOP + FIRST_RUN_HINT_HEIGHT))
                      return false;
                  if (!first_run_control_fits(232 + 250,
                                              y + FIRST_RUN_BUTTON_TOP + FIRST_RUN_BUTTON_HEIGHT))
                      return false;
              }
              return true;
          }());
    check("Status, Knopfreihe und Häkchen passen in die Fläche",
          first_run_control_fits(12 + 470,
                                 FIRST_RUN_STATUS_TOP + FIRST_RUN_STATUS_HEIGHT) &&
          first_run_control_fits(232 + 130,
                                 FIRST_RUN_ACTIONS_TOP + FIRST_RUN_ACTION_HEIGHT) &&
          first_run_control_fits(372 + 110,
                                 FIRST_RUN_ACTIONS_TOP + FIRST_RUN_ACTION_HEIGHT) &&
          first_run_control_fits(12 + 300,
                                 FIRST_RUN_CHECK_TOP + FIRST_RUN_CHECK_HEIGHT));
    check("außerhalb und negative Kanten werden abgelehnt",
          !first_run_control_fits(FIRST_RUN_CLIENT_WIDTH + 1, 10) &&
          !first_run_control_fits(10, FIRST_RUN_CLIENT_HEIGHT + 1) &&
          !first_run_control_fits(-1, 10));

    std::printf("ERSTSTART: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
