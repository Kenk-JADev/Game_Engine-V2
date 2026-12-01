// B8: kopfloser Test des sichtbaren MapCheck-Regelkatalogs (F10 „Regeln anzeigen").
// Prüft, dass der Katalog wohlgeformt ist, die wichtigsten Scan-Bereiche
// abdeckt und einen lesbaren, gruppierten Text liefert. Reine Header-Logik.
#include "editor/issue_rules.h"

#include <cstdio>
#include <set>
#include <string>
#include <vector>

using rune::editor::IssueRule;
using rune::editor::IssueAreaHint;
using rune::editor::issue_rules;
using rune::editor::issue_rules_text;
using rune::editor::issue_area_hints;

static int g_fail = 0;
static void check(bool ok, const char* was) {
    if (!ok) { std::printf("FAIL: %s\n", was); ++g_fail; }
}

int main() {
    const std::vector<IssueRule>& regeln = issue_rules();
    check(!regeln.empty(), "Katalog ist nicht leer");

    // Jede Regel ist wohlgeformt: Bereich/Text gesetzt, Schwere 1 oder 2.
    bool wohlgeformt = true;
    for (const IssueRule& r : regeln) {
        if (!r.bereich || !r.text || r.bereich[0] == '\0' || r.text[0] == '\0')
            wohlgeformt = false;
        if (r.schwere != 1 && r.schwere != 2) wohlgeformt = false;
    }
    check(wohlgeformt, "jede Regel hat Bereich/Text und Schwere 1 oder 2");

    // Die wichtigsten Scan-Bereiche sind abgedeckt.
    std::set<std::string> bereiche;
    for (const IssueRule& r : regeln) bereiche.insert(r.bereich);
    for (const char* pflicht : {"Objekte", "Block-Zonen", "Erreichbarkeit",
                                "Zufallskämpfe", "Gelände", "Atmosphäre",
                                "Events", "Befehle"}) {
        check(bereiche.count(pflicht) == 1, pflicht);
    }

    // Bereiche sind zusammenhängend gruppiert (kein Wechsel zurück zu einem
    // bereits verlassenen Bereich) — sonst wäre die Textausgabe unruhig.
    std::set<std::string> gesehen;
    std::string last;
    bool gruppiert = true;
    for (const IssueRule& r : regeln) {
        if (r.bereich != last) {
            if (gesehen.count(r.bereich)) gruppiert = false;
            gesehen.insert(r.bereich);
            last = r.bereich;
        }
    }
    check(gruppiert, "Bereiche sind zusammenhängend gruppiert");

    // Der Text ist lesbar: enthält jeden Bereich und beide Schwere-Marker.
    const std::string text = issue_rules_text();
    check(!text.empty(), "Text ist nicht leer");
    for (const std::string& b : bereiche)
        check(text.find(b + ":") != std::string::npos, "Text nennt jeden Bereich");
    check(text.find("[Fehler]") != std::string::npos, "Text enthält Fehler-Marker");
    check(text.find("[Warnung]") != std::string::npos, "Text enthält Warnungs-Marker");
    check(text.find("F10") != std::string::npos, "Text verweist auf F10");

    // Mindestumfang: wenigstens eine Fehler- und eine Warnungs-Regel.
    bool hat_fehler = false, hat_warnung = false;
    for (const IssueRule& r : regeln) {
        if (r.schwere == 2) hat_fehler = true;
        if (r.schwere == 1) hat_warnung = true;
    }
    check(hat_fehler && hat_warnung, "Katalog hat Fehler- und Warnungs-Regeln");

    // B8 „alle beheben"-Hinweise: je Bereich ein nicht-leerer Hinweis, und
    // jeder Regelbereich hat einen passenden Hinweis (volle Abdeckung).
    const std::vector<IssueAreaHint>& hinweise = issue_area_hints();
    check(!hinweise.empty(), "Hinweise sind nicht leer");
    std::set<std::string> hint_bereiche;
    bool hinweise_ok = true;
    for (const IssueAreaHint& h : hinweise) {
        if (!h.bereich || !h.hinweis || h.bereich[0] == '\0' || h.hinweis[0] == '\0')
            hinweise_ok = false;
        hint_bereiche.insert(h.bereich);
    }
    check(hinweise_ok, "jeder Hinweis hat Bereich und Text");
    bool alle_abgedeckt = true;
    for (const std::string& b : bereiche)
        if (!hint_bereiche.count(b)) alle_abgedeckt = false;
    check(alle_abgedeckt, "jeder Regelbereich hat einen Beheben-Hinweis");
    check(text.find("So beheben Sie die Funde") != std::string::npos,
          "Text enthält den Beheben-Abschnitt");
    for (const IssueAreaHint& h : hinweise)
        check(text.find(h.hinweis) != std::string::npos, "Text nennt jeden Hinweis");

    if (g_fail == 0) std::printf("ISSUE-RULES-TEST OK (%zu Regeln, %zu Hinweise)\n",
                                 regeln.size(), hinweise.size());
    else std::printf("ISSUE-RULES-TEST: %d Fehler\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}
