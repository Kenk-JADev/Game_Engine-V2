#pragma once
// ============================================================================
//  B9: Geführter Erststart.
//
//  Ein neuer Nutzer stand vor einem leeren Editor und musste wissen, dass er
//  zuerst ein Projekt, dann eine Karte, dann ein Event braucht - und dass F4
//  das Ergebnis startet. Dieser Kern beschreibt die vier Schritte, erkennt
//  aus dem echten Zustand, was schon erledigt ist, und sagt, wann das Fenster
//  von selbst aufgehen soll.
//
//  Bewusst zurückhaltend:
//    * Es öffnet sich nur, solange noch etwas offen ist UND der Nutzer es
//      nicht abgestellt hat.
//    * Erledigt heißt aus den Daten erkannt (Projekt da, Karte da, Event da),
//      nicht "der Nutzer hat den Knopf gedrückt".
//    * Der Playtest-Schritt wird gemerkt, weil er nicht aus Dateien ableitbar
//      ist (ein Lauf hinterlässt keine Karte).
//
//  Kopflos geprüft in tools/first_run_test.cpp.
// ============================================================================

#include <string>
#include <vector>

#include "editor/json.h"

namespace rune::editor {

enum FirstRunStep {
    FirstRunProject = 0,   // Projekt anlegen oder öffnen
    FirstRunMap,           // erste Karte
    FirstRunEvent,         // erstes Event oder NPC
    FirstRunPlaytest,      // einmal laufen lassen
    FIRST_RUN_STEPS
};

struct FirstRunStepSpec {
    const char* key;
    const char* title;
    const char* hint;
    const char* button;
};

inline const FirstRunStepSpec* first_run_specs() {
    static const FirstRunStepSpec werte[FIRST_RUN_STEPS] = {
        {"project", "Projekt anlegen",
         "Ein Projekt ist ein Ordner mit Karten und Daten. Lege einen an oder öffne einen vorhandenen.",
         "Projekt wählen..."},
        {"map", "Erste Karte",
         "Eine Karte ist ein Gelände mit Größe, Boden und Wetter. Ohne Karte startet kein Spiel.",
         "Neue Karte..."},
        {"event", "Erstes Event",
         "Events sind Schilder, NPCs und Abläufe. Setze eines, damit es etwas zu erleben gibt.",
         "Event-Editor (F6)"},
        {"playtest", "Einmal laufen lassen",
         "F4 speichert die Karte und startet das Spiel. Umschalt+F4 wählt Startpunkt und Optionen.",
         "Playtest starten (F4)"},
    };
    return werte;
}

// Was der Editor gerade wirklich hat. Alles aus Daten abgeleitet.
struct FirstRunFacts {
    bool has_project = false;
    int map_count = 0;
    int event_count = 0;   // Events + NPCs der aktuellen Karte
};

// Gemerkter Zustand (editor_settings.json, Schlüssel "first_run").
struct FirstRunState {
    bool dismissed = false;      // "Nicht mehr anzeigen"
    bool playtest_done = false;  // ein Playtest ist gelaufen

    bool changed() const { return dismissed || playtest_done; }
};

inline bool first_run_step_done(int step, const FirstRunState& state, const FirstRunFacts& facts) {
    switch (step) {
        case FirstRunProject:  return facts.has_project;
        case FirstRunMap:      return facts.has_project && facts.map_count > 0;
        case FirstRunEvent:    return facts.has_project && facts.map_count > 0 && facts.event_count > 0;
        case FirstRunPlaytest: return state.playtest_done;
        default: return false;
    }
}

inline int first_run_done_count(const FirstRunState& state, const FirstRunFacts& facts) {
    int n = 0;
    for (int i = 0; i < FIRST_RUN_STEPS; ++i) if (first_run_step_done(i, state, facts)) ++n;
    return n;
}

inline bool first_run_all_done(const FirstRunState& state, const FirstRunFacts& facts) {
    return first_run_done_count(state, facts) == FIRST_RUN_STEPS;
}

// Der nächste offene Schritt in Reihenfolge; -1 wenn alles erledigt ist.
inline int first_run_next_step(const FirstRunState& state, const FirstRunFacts& facts) {
    for (int i = 0; i < FIRST_RUN_STEPS; ++i)
        if (!first_run_step_done(i, state, facts)) return i;
    return -1;
}

// Von selbst öffnen nur, wenn noch etwas offen ist und nicht abgestellt wurde.
inline bool first_run_should_open(const FirstRunState& state, const FirstRunFacts& facts) {
    return !state.dismissed && !first_run_all_done(state, facts);
}

inline std::string first_run_step_line(int step, const FirstRunState& state,
                                       const FirstRunFacts& facts) {
    if (step < 0 || step >= FIRST_RUN_STEPS) return std::string();
    const FirstRunStepSpec& spec = first_run_specs()[step];
    const bool erledigt = first_run_step_done(step, state, facts);
    return std::string(erledigt ? "[x] " : "[ ] ") + std::to_string(step + 1) + ". " + spec.title;
}

inline std::string first_run_summary(const FirstRunState& state, const FirstRunFacts& facts) {
    const int erledigt = first_run_done_count(state, facts);
    if (erledigt == FIRST_RUN_STEPS) return "Alles erledigt - viel Spaß beim Bauen";
    return std::to_string(erledigt) + " von " + std::to_string(FIRST_RUN_STEPS) + " Schritten erledigt";
}

inline JsonValue first_run_to_json(const FirstRunState& state) {
    JsonValue root = JsonValue::make_obj();
    if (state.dismissed) root.set("dismissed", JsonValue::make_bool(true));
    if (state.playtest_done) root.set("playtest_done", JsonValue::make_bool(true));
    return root;
}

inline FirstRunState first_run_from_json(const JsonValue* root) {
    FirstRunState state;
    if (!root || !root->is_obj()) return state;
    const JsonValue* aus = root->find("dismissed");
    if (aus && aus->type_of() == JsonValue::Type::Bool) state.dismissed = aus->b;
    const JsonValue* lauf = root->find("playtest_done");
    if (lauf && lauf->type_of() == JsonValue::Type::Bool) state.playtest_done = lauf->b;
    return state;
}

} // namespace rune::editor
