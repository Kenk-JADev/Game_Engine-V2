#pragma once
// ============================================================================
//  B8: sichtbare MapCheck-Regeln für den Probleme-Dialog (F10).
//
//  Der F10-Scan (`issues_scan_map`/`issues_scan_commands` in editor_main.cpp)
//  prüft die Karte nach festen Regeln; dieselben Regeln spiegelt das kopflose
//  `game/engine/mapcheck.rb`. Damit im Editor nachlesbar ist, WAS geprüft wird,
//  steht hier ein portabler Katalog der Regelbereiche samt typischer Schwere.
//  Der Probleme-Dialog zeigt ihn über den Knopf „Regeln anzeigen".
//
//  Reine Daten + Formatierung ohne Win32, damit CI sie kopflos prüfen kann
//  (`tools/issue_rules_test.cpp`). Der Katalog beschreibt die Regeln, er
//  implementiert sie nicht — die Prüfung bleibt beim Scan.
// ============================================================================

#include <string>
#include <vector>

namespace rune::editor {

// Schweregrade wie im Scan (issue_report): 1 = Warnung, 2 = Fehler.
struct IssueRule {
    const char* bereich;   // Regelbereich (Gruppierung)
    const char* text;      // was geprüft wird
    int schwere;           // typische Schwere (1 Warnung, 2 Fehler)
};

// Katalog der F10-Regeln in Scan-Reihenfolge. Beschreibt die Prüfungen von
// issues_scan_map / issues_scan_commands (Objekte, Block-Zonen, Erreichbarkeit,
// Zufallskämpfe, Gelände, Atmosphäre, Events, Befehle).
inline const std::vector<IssueRule>& issue_rules() {
    static const std::vector<IssueRule> regeln = {
        {"Objekte", "Jeder Eintrag muss ein Objekt sein", 2},
        {"Objekte", "Pflichtfeld 'type' muss gesetzt sein", 2},
        {"Objekte", "Prefab-Typ muss bekannt sein", 1},
        {"Objekte", "Material-Override ('tex') muss geladen sein", 1},
        {"Objekte", "Position/Drehung gültig, nicht mehrfach oder extrem", 1},
        {"Block-Zonen", "'blocked' muss eine Liste aus Objekten sein", 2},
        {"Block-Zonen", "x/z/w/h müssen Zahlen sein", 2},
        {"Block-Zonen", "Breite/Höhe muss größer als 0 sein", 1},
        {"Erreichbarkeit", "Startpunkt darf nicht in einer Block-Zone liegen", 1},
        {"Erreichbarkeit", "Events dürfen nicht in einer Block-Zone stehen", 1},
        {"Erreichbarkeit", "NPCs dürfen nicht in einer Block-Zone stehen", 1},
        {"Erreichbarkeit", "NPC-Wegpunkte dürfen nicht in einer Block-Zone liegen", 1},
        {"Zufallskämpfe", "'encounters' muss eine gültige Liste sein (Truppen/Regionen)", 2},
        {"Gelände", "Gelände-Vorschau muss baubar sein und Grenzen einhalten", 1},
        {"Atmosphäre", "Himmel/Nebel/Wetter müssen gültig sein", 1},
        {"Events", "Jedes Event muss ein Objekt sein", 2},
        {"Events", "Trigger muss bekannt sein (action/touch/auto/parallel)", 1},
        {"Events", "Jede Seite muss ein Objekt sein", 2},
        {"Events", "'commands' muss vorhanden und eine Liste sein", 2},
        {"Events", "Bedingungen kennen nur switch/variable", 1},
        {"Befehle", "Befehlstyp muss bekannt sein", 2},
        {"Befehle", "Zweige (then/else/options/branches/lines) müssen vollständig sein", 2},
        {"Befehle", "Pflichtfelder und Werte müssen gültig sein", 1},
    };
    return regeln;
}

// B8 „alle beheben"-Hinweise: je Bereich ein knapper Hinweis, wie sich die
// Funde beheben lassen (welcher Dialog/welches Feld). Beschreibt den Weg zur
// Korrektur, führt sie nicht selbst aus.
struct IssueAreaHint {
    const char* bereich;
    const char* hinweis;
};

inline const std::vector<IssueAreaHint>& issue_area_hints() {
    static const std::vector<IssueAreaHint> hinweise = {
        {"Objekte", "Prefab-Typ in F5 wählen, Material in F3 laden, Position/Drehung im Inspektor korrigieren."},
        {"Block-Zonen", "Block-Zonen im Karten-JSON prüfen: x/z/w/h als Zahlen, Breite/Höhe größer als 0."},
        {"Erreichbarkeit", "Startpunkt, Events, NPCs und Wegpunkte im Verschieben-Modus aus Block-Zonen herauslegen."},
        {"Zufallskämpfe", "Truppen und Regionen in F2 (Zufallskämpfe) gegen die Datenbank prüfen."},
        {"Gelände", "Gelände-Parameter in F7 prüfen: Größe, Auflösung und Amplitude innerhalb der Grenzen."},
        {"Atmosphäre", "Himmel, Nebel und Wetter in F2 prüfen: gültige Werte und Farbnamen."},
        {"Events", "Trigger (action/touch/auto/parallel) und Seiten in F6 prüfen; 'commands' als Liste anlegen."},
        {"Befehle", "Befehlstyp und Pflichtfelder in F6 prüfen; Zweige (then/else/options/branches/lines) vervollständigen."},
    };
    return hinweise;
}

// Lesbarer Text für den Dialog: nach Bereichen gruppiert, je Regel eine Zeile
// mit Schwere-Marker, danach ein Hinweis je Bereich, wie sich Funde beheben
// lassen. Leerzeichen/Umbrüche sind fest (UTF-8, ohne Win32).
inline std::string issue_rules_text() {
    std::string out = "Diese Regeln prüft der Probleme-Scan (F10):\n\n";
    std::string last;
    for (const IssueRule& r : issue_rules()) {
        if (r.bereich != last) {
            if (!last.empty()) out += "\n";
            out += r.bereich;
            out += ":\n";
            last = r.bereich;
        }
        out += "  - ";
        out += r.text;
        out += (r.schwere >= 2 ? "  [Fehler]\n" : "  [Warnung]\n");
    }
    out += "\nSo beheben Sie die Funde:\n\n";
    for (const IssueAreaHint& h : issue_area_hints()) {
        out += h.bereich;
        out += ": ";
        out += h.hinweis;
        out += "\n";
    }
    return out;
}

} // namespace rune::editor
