// Etappe 49: kopfloser Test des Playtest-Wächters (src/editor/playtest_guard.h).
//   g++ -std=c++20 -O2 -Wall -Wextra -Werror -Isrc tools/playtest_guard_test.cpp -o playtest_guard_test
//   ./playtest_guard_test
// Prüft die reine Zustandslogik (Sperre, Doppelstart, Laufzeit-Anzeige), die
// auch das echte "Playtest läuft"-Fenster im Editor benutzt.
#include "editor/playtest_guard.h"

#include <cstdio>
#include <string>

using rune::editor::PlaytestGuard;
using rune::editor::playtest_elapsed_text;
using rune::editor::playtest_map_label;

static int checks = 0, failures = 0;
static bool check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
    return ok;
}

int main() {
    std::puts("== Playtest-Wächter: Sperre und Laufzeit ==");

    {
        PlaytestGuard guard;
        check("anfangs läuft kein Playtest", !guard.running());
        check("Editor ist anfangs frei", !guard.editor_locked());

        check("erster Start gelingt", guard.start());
        check("Playtest läuft jetzt", guard.running());
        check("Editor ist gesperrt, solange der Playtest läuft", guard.editor_locked());

        check("zweiter Start wird abgewiesen", !guard.start());
        check("Playtest läuft nach abgewiesenem Start weiter", guard.running());
        check("Editor bleibt gesperrt", guard.editor_locked());

        guard.finish();
        check("nach dem Ende läuft kein Playtest", !guard.running());
        check("Editor ist nach dem Ende wieder frei", !guard.editor_locked());

        check("erneuter Start nach dem Ende gelingt", guard.start());
        check("Playtest läuft erneut", guard.running());
        guard.finish();
        check("zweites Ende gibt den Editor frei", !guard.editor_locked());
    }

    {
        // Zwei unabhängige Läufe dürfen sich nicht gegenseitig sperren.
        PlaytestGuard a, b;
        check("Instanzen sind unabhängig", a.start() && b.start() && a.running() && b.running());
        a.finish();
        check("Ende von A lässt B laufen", !a.running() && b.running());
        b.finish();
    }

    check("0 Sekunden -> 0:00", playtest_elapsed_text(0) == "0:00");
    check("5 Sekunden -> 0:05", playtest_elapsed_text(5) == "0:05");
    check("59 Sekunden -> 0:59", playtest_elapsed_text(59) == "0:59");
    check("60 Sekunden -> 1:00", playtest_elapsed_text(60) == "1:00");
    check("65 Sekunden -> 1:05", playtest_elapsed_text(65) == "1:05");
    check("600 Sekunden -> 10:00", playtest_elapsed_text(600) == "10:00");
    check("3599 Sekunden -> 59:59", playtest_elapsed_text(3599) == "59:59");
    check("3600 Sekunden -> 60:00 (Minuten ohne Obergrenze)", playtest_elapsed_text(3600) == "60:00");
    check("negative Sekunden -> 0:00", playtest_elapsed_text(-3) == "0:00");

    check("leere Karten-ID -> Projekt-Startkarte", playtest_map_label("") == "Projekt-Startkarte");
    check("benannte Karte bleibt benannt", playtest_map_label("dorf") == "dorf");
    check("Unicode-Kartenname bleibt erhalten", playtest_map_label("Karte_日") == "Karte_日");

    std::printf("\nPLAYTEST-GUARD: %d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
