// ============================================================================
//  B9: Sichtbarer Undo-Verlauf (src/editor/undo_history.h).
//
//  Kopflos, ohne Win32:
//    g++ -std=c++20 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//        -Isrc tools/undo_history_test.cpp -o undo_history_test
//    ./undo_history_test
//  Exit-Code 0 = alles grün.
// ============================================================================

#include <cstdio>
#include <string>
#include <vector>

#include "editor/undo_history.h"
#include "editor/help_layout.h"

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
}

// Kleiner Helfer: füllt einen Verlauf mit n benannten Schritten.
static UndoHistory gefuellt(int n) {
    UndoHistory h;
    for (int i = 1; i <= n; ++i)
        undo_history_push(h, "Schritt " + std::to_string(i), "{\"n\":" + std::to_string(i) + "}");
    return h;
}

int main() {
    std::printf("== Schritte ablegen ==\n");
    check("ein neuer Stand erzeugt einen Schritt mit Namen",
          [] {
              UndoHistory h;
              const bool neu = undo_history_push(h, "Boden gemalt", "{\"a\":1}");
              return neu && h.undo.size() == 1 && h.undo[0].label == "Boden gemalt" &&
                     h.undo[0].text == "{\"a\":1}";
          }());
    check("ein leerer Name wird durch 'Kartenänderung' ersetzt",
          [] {
              UndoHistory h;
              undo_history_push(h, "", "{\"a\":1}");
              return h.undo.size() == 1 && h.undo[0].label == "Kartenänderung";
          }());
    check("derselbe Stand wie oben erzeugt keinen Schritt",
          [] {
              UndoHistory h;
              undo_history_push(h, "Boden gemalt", "{\"a\":1}");
              const bool neu = undo_history_push(h, "Boden gemalt", "{\"a\":1}");
              return !neu && h.undo.size() == 1;
          }());
    check("ein leerer Schnappschuss erzeugt keinen Schritt",
          [] {
              UndoHistory h;
              return !undo_history_push(h, "Boden gemalt", "") && h.undo.empty();
          }());
    check("höchstens 50 Schritte, der älteste fällt heraus",
          [] {
              UndoHistory h = gefuellt(60);
              return h.undo.size() == UNDO_HISTORY_LIMIT &&
                     h.undo.front().label == "Schritt 11" &&
                     h.undo.back().label == "Schritt 60";
          }());

    std::printf("== Rückgängig und Wiederholen ==\n");
    check("rückgängig liefert den Schnappschuss und den Namen",
          [] {
              UndoHistory h;
              undo_history_push(h, "Objekt gesetzt", "{\"vorher\":1}");
              std::string text, label;
              const bool ok = undo_history_undo(h, "{\"jetzt\":2}", text, label);
              return ok && text == "{\"vorher\":1}" && label == "Objekt gesetzt" &&
                     h.undo.empty() && h.redo.size() == 1 &&
                     h.redo[0].text == "{\"jetzt\":2}" && h.redo[0].label == "Objekt gesetzt";
          }());
    check("wiederholen stellt den jetzigen Stand zurück",
          [] {
              UndoHistory h;
              undo_history_push(h, "Objekt gesetzt", "{\"vorher\":1}");
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":2}", text, label);
              const bool ok = undo_history_redo(h, "{\"vorher\":1}", text, label);
              return ok && text == "{\"jetzt\":2}" && label == "Objekt gesetzt" &&
                     h.redo.empty() && h.undo.size() == 1 &&
                     h.undo[0].text == "{\"vorher\":1}";
          }());
    check("eine neue Änderung verwirft den Redo-Zweig",
          [] {
              UndoHistory h = gefuellt(3);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":9}", text, label);
              undo_history_push(h, "Neue Änderung", "{\"anders\":1}");
              return h.redo.empty() && h.undo.size() == 3 &&
                     h.undo.back().label == "Neue Änderung";
          }());
    check("leerer Verlauf: rückgängig und wiederholen schlagen fehl",
          [] {
              UndoHistory h;
              std::string text, label;
              return !undo_history_undo(h, "{\"jetzt\":1}", text, label) &&
                     !undo_history_redo(h, "{\"jetzt\":1}", text, label);
          }());
    check("ohne aktuellen Stand wird nichts zurückgenommen",
          [] {
              UndoHistory h = gefuellt(2);
              std::string text, label;
              return !undo_history_undo(h, "", text, label) && h.undo.size() == 2;
          }());
    check("clear räumt beide Zweige (Kartenwechsel)",
          [] {
              UndoHistory h = gefuellt(3);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":9}", text, label);
              undo_history_clear(h);
              return h.undo.empty() && h.redo.empty();
          }());
    check("mehrfach rückgängig geht in der richtigen Reihenfolge",
          [] {
              UndoHistory h = gefuellt(3);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":4}", text, label);
              const bool erste = label == "Schritt 3" && text == "{\"n\":3}";
              undo_history_undo(h, text, text, label);
              return erste && label == "Schritt 2";
          }());

    check("current und out dürfen dieselbe Variable sein (Schleife)",
          [] {
              UndoHistory h = gefuellt(3);
              std::string stand = "{\"jetzt\":4}", label;
              undo_history_undo(h, stand, stand, label);
              const bool erste = stand == "{\"n\":3}" && label == "Schritt 3";
              undo_history_undo(h, stand, stand, label);
              // Der Redo-Zweig muss den jeweiligen Zwischenstand halten,
              // nicht den zuletzt geschriebenen.
              return erste && stand == "{\"n\":2}" && h.redo.size() == 2 &&
                     h.redo[0].text == "{\"jetzt\":4}" && h.redo[1].text == "{\"n\":3}";
          }());
    check("auch wiederholen verträgt dieselbe Variable",
          [] {
              UndoHistory h = gefuellt(2);
              std::string stand = "{\"jetzt\":3}", label;
              undo_history_undo(h, stand, stand, label);
              undo_history_undo(h, stand, stand, label);
              undo_history_redo(h, stand, stand, label);
              return stand == "{\"n\":2}" && h.undo.size() == 1 && h.redo.size() == 1 &&
                     h.undo.back().text == "{\"n\":1}";
          }());

    std::printf("== Sichtbarer Verlauf ==\n");
    check("Zeilen stehen neueste zuerst, mit Schrittzahl ab 1",
          [] {
              const UndoHistory h = gefuellt(3);
              const std::vector<UndoHistoryRow> rows = undo_history_rows(h);
              return rows.size() == 3 && rows[0].label == "Schritt 3" && rows[0].steps == 1 &&
                     !rows[0].is_redo && rows[2].label == "Schritt 1" && rows[2].steps == 3;
          }());
    check("wiederholbare Schritte stehen danach, zuletzt zurückgenommener zuerst",
          [] {
              UndoHistory h = gefuellt(3);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":4}", text, label);
              undo_history_undo(h, text, text, label);
              const std::vector<UndoHistoryRow> rows = undo_history_rows(h);
              return rows.size() == 3 && rows[0].label == "Schritt 1" && !rows[0].is_redo &&
                     rows[1].is_redo && rows[1].steps == 1 && rows[1].label == "Schritt 2" &&
                     rows[2].is_redo && rows[2].steps == 2 && rows[2].label == "Schritt 3";
          }());
    check("Zeilentext nennt Richtung, Nummer und Namen",
          [] {
              UndoHistoryRow hin;
              hin.label = "Boden gemalt"; hin.steps = 2;
              UndoHistoryRow zurueck;
              zurueck.label = "Event angelegt"; zurueck.steps = 1; zurueck.is_redo = true;
              return undo_history_row_text(hin) == "  -2  Boden gemalt" &&
                     undo_history_row_text(zurueck) == "  +1  Event angelegt  (wiederholbar)";
          }());
    check("Plan: Zeile 0 ist ein Undo-Schritt, Zeile 2 sind drei",
          [] {
              const UndoHistory h = gefuellt(3);
              return undo_history_plan(h, 0).undo == 1 && undo_history_plan(h, 0).redo == 0 &&
                     undo_history_plan(h, 2).undo == 3 && undo_history_plan(h, 2).redo == 0;
          }());
    check("Plan: eine Redo-Zeile zählt Wiederholungen, nicht Rückgängig",
          [] {
              UndoHistory h = gefuellt(3);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":4}", text, label);
              undo_history_undo(h, text, text, label);
              // Zeile 0 = verbleibender Undo-Schritt, Zeilen 1/2 = Redo.
              const UndoHistoryPlan a = undo_history_plan(h, 1);
              const UndoHistoryPlan b = undo_history_plan(h, 2);
              return a.undo == 0 && a.redo == 1 && b.undo == 0 && b.redo == 2;
          }());
    check("Plan: ungültige Zeilen tun nichts",
          [] {
              const UndoHistory h = gefuellt(2);
              const UndoHistoryPlan a = undo_history_plan(h, -1);
              const UndoHistoryPlan b = undo_history_plan(h, 2);
              const UndoHistoryPlan c = undo_history_plan(h, 99);
              return a.undo == 0 && a.redo == 0 && b.undo == 0 && b.redo == 0 &&
                     c.undo == 0 && c.redo == 0;
          }());
    check("Plan passt zu den Zeilen (jede Zeile erreichbar)",
          [] {
              UndoHistory h = gefuellt(4);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":5}", text, label);
              const std::vector<UndoHistoryRow> rows = undo_history_rows(h);
              for (std::size_t i = 0; i < rows.size(); ++i) {
                  const UndoHistoryPlan plan = undo_history_plan(h, static_cast<int>(i));
                  const int erwartet = rows[i].steps;
                  if (rows[i].is_redo) {
                      if (plan.redo != erwartet || plan.undo != 0) return false;
                  } else if (plan.undo != erwartet || plan.redo != 0) return false;
              }
              return true;
          }());
    check("Springen auf eine Zeile landet genau dort",
          [] {
              UndoHistory h = gefuellt(4);
              const UndoHistoryPlan plan = undo_history_plan(h, 2);   // 3 Schritte
              std::string jetzt = "{\"jetzt\":5}";
              for (int i = 0; i < plan.undo; ++i) {
                  std::string text, label;
                  if (!undo_history_undo(h, jetzt, text, label)) return false;
                  jetzt = text;
              }
              return jetzt == "{\"n\":2}" && h.undo.size() == 1 && h.redo.size() == 3;
          }());
    check("Zusammenfassung nennt beide Richtungen",
          [] {
              UndoHistory h = gefuellt(2);
              std::string text, label;
              undo_history_undo(h, "{\"jetzt\":3}", text, label);
              return undo_history_summary(h) == "1 Schritt(e) rückgängig, 1 wiederholbar" &&
                     undo_history_summary(UndoHistory{}) == "Kein Verlauf";
          }());

    std::printf("== Fensterflächen (B9) ==\n");
    check("Hilfe: alle Controls passen in die Fläche",
          help_control_fits(12 + 696, 10 + 462) &&      // Reiter
          help_control_fits(20 + 676, 42 + 420) &&      // Bedienungstext
          help_control_fits(20 + 300, 42 + 24) &&       // Suchfeld
          help_control_fits(332 + 364, 46 + 20) &&      // Trefferzahl
          help_control_fits(20 + 676, 74 + 388) &&      // Kürzelliste
          help_control_fits(12 + 560, 484 + 20) &&      // Hinweis
          help_control_fits(596 + 112, 480 + 28));      // Schließen
    check("Verlauf: alle Controls passen in die Fläche",
          undo_history_control_fits(12 + 436, 10 + 20) &&
          undo_history_control_fits(12 + 436, 36 + 300) &&
          undo_history_control_fits(12 + 200, 346 + 28) &&
          undo_history_control_fits(220 + 110, 346 + 28) &&
          undo_history_control_fits(338 + 110, 346 + 28) &&
          undo_history_control_fits(12 + 436, 380 + 38));
    check("außerhalb und negative Kanten werden abgelehnt",
          !help_control_fits(HELP_CLIENT_WIDTH + 1, 10) &&
          !help_control_fits(10, HELP_CLIENT_HEIGHT + 1) &&
          !undo_history_control_fits(UNDO_HISTORY_CLIENT_WIDTH + 1, 10) &&
          !undo_history_control_fits(-1, 10));

    std::printf("UNDO-VERLAUF: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
