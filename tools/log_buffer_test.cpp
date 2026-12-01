// B8: kopfloser Test des Log-Ringpuffers für die Editor-Logansicht.
// Prüft Kapazitätsgrenze (älteste fallen heraus), Schwere-Filter, Reihenfolge,
// Klemmen der Schwere und clear(). Reine Header-Logik, kein Win32 nötig.
#include "core/log_buffer.h"

#include <cstdio>
#include <string>
#include <vector>

using rune::core::LogBuffer;

static int g_fail = 0;
static void check(bool ok, const char* was) {
    if (!ok) { std::printf("FAIL: %s\n", was); ++g_fail; }
}

int main() {
    // Kapazitätsgrenze: älteste Zeilen fallen heraus.
    {
        LogBuffer b(3);
        b.push(0, "a"); b.push(0, "b"); b.push(0, "c"); b.push(0, "d");
        check(b.size() == 3, "Kapazität begrenzt auf 3");
        std::vector<std::string> z = b.zeilen();
        check(z.size() == 3 && z[0] == "b" && z[2] == "d", "älteste Zeile herausgefallen");
    }
    // Schwere-Filter: alle / Warnungen+Fehler / nur Fehler.
    {
        LogBuffer b(10);
        b.push(0, "info"); b.push(1, "warn"); b.push(2, "err");
        check(b.zeilen(0).size() == 3, "Filter alle = 3");
        check(b.zeilen(1).size() == 2, "Filter Warnung+ = 2");
        check(b.zeilen(2).size() == 1 && b.zeilen(2)[0] == "err", "Filter nur Fehler = 1");
    }
    // Reihenfolge bleibt Eingangsreihenfolge (älteste zuerst).
    {
        LogBuffer b(10);
        b.push(0, "erste"); b.push(1, "zweite"); b.push(2, "dritte");
        std::vector<std::string> z = b.zeilen();
        check(z[0] == "erste" && z[1] == "zweite" && z[2] == "dritte", "Eingangsreihenfolge");
    }
    // Schwere wird auf 0..2 geklemmt.
    {
        LogBuffer b(10);
        b.push(-5, "neg"); b.push(9, "pos");
        check(b.zeilen(0).size() == 2, "geklemmte Schwere zählt als alle");
        check(b.zeilen(2).size() == 1 && b.zeilen(2)[0] == "pos", "9 -> ERROR");
        check(b.zeilen(1).size() == 1, "-5 -> INFO, nicht in Warnung+");
    }
    // clear() leert den Puffer.
    {
        LogBuffer b(10);
        b.push(0, "x"); b.push(2, "y");
        b.clear();
        check(b.size() == 0 && b.zeilen().empty(), "clear leert");
    }
    // Kapazität 0 wird auf 1 angehoben (kein leerer/ungültiger Puffer).
    {
        LogBuffer b(0);
        b.push(0, "a"); b.push(0, "b");
        check(b.size() == 1 && b.zeilen()[0] == "b", "Kapazität 0 -> 1");
    }

    if (g_fail == 0) std::printf("LOG-BUFFER-TEST OK\n");
    else std::printf("LOG-BUFFER-TEST: %d Fehler\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}
