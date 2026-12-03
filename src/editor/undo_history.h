#pragma once
// ============================================================================
//  B9: Sichtbarer Undo-Verlauf.
//
//  Bisher waren Undo/Redo zwei Stapel anonymer Karten-Schnappschüsse: Strg+Z
//  wirkte, aber niemand sah, WAS der nächste Schritt zurücknimmt. Dieser Kern
//  hält zu jedem Schnappschuss einen Klartext-Namen ("Boden gemalt") und
//  liefert die Zeilen für ein Verlaufs-Fenster.
//
//  Regeln wie bisher:
//    * push VOR der Änderung, Schnappschuss = Zustand davor.
//    * Höchstens UNDO_HISTORY_LIMIT Schritte; der älteste fällt heraus.
//    * Eine neue Änderung verwirft den Redo-Zweig.
//  Neu:
//    * Ein Schnappschuss, der dem obersten gleicht, erzeugt KEINEN Schritt -
//      ein Klick ohne Wirkung soll kein leeres Rückgängig hinterlassen.
//    * Der Verlauf ist als Liste lesbar (neuester Schritt zuerst) und ein
//    * Eintrag lässt sich direkt anspringen ("bis hierhin rückgängig").
//
//  Rein rechnerisch, ohne Win32 - kopflos geprüft in tools/undo_history_test.cpp.
// ============================================================================

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace rune::editor {

constexpr std::size_t UNDO_HISTORY_LIMIT = 50;

struct UndoEntry {
    std::string label;   // Klartext: was die Änderung war
    std::string text;    // Karten-JSON vor der Änderung
};

struct UndoHistory {
    std::vector<UndoEntry> undo;   // ältester zuerst, newest = back()
    std::vector<UndoEntry> redo;   // zuletzt Rückgängig-Gemachtes = back()
};

// Namen dürfen nicht leer sein: eine Zeile "Schritt 7" ohne Inhalt hilft nicht.
inline std::string undo_history_label(const std::string& label) {
    return label.empty() ? std::string("Kartenänderung") : label;
}

inline void undo_history_trim(std::vector<UndoEntry>& stack) {
    if (stack.size() > UNDO_HISTORY_LIMIT)
        stack.erase(stack.begin(), stack.begin() + static_cast<std::ptrdiff_t>(
                                       stack.size() - UNDO_HISTORY_LIMIT));
}

// Legt den Zustand VOR einer Änderung ab. false = kein neuer Schritt (leerer
// Name wird ersetzt, gleicher Stand wie oben wird übersprungen).
inline bool undo_history_push(UndoHistory& history, const std::string& label, std::string text) {
    if (text.empty()) return false;
    if (!history.undo.empty() && history.undo.back().text == text) return false;
    UndoEntry entry;
    entry.label = undo_history_label(label);
    entry.text = std::move(text);
    history.undo.push_back(std::move(entry));
    undo_history_trim(history.undo);
    history.redo.clear();
    return true;
}

// Nimmt den obersten Schritt zurück. `current` ist der Zustand JETZT (er wird
// zum Redo-Schritt); `out` bekommt den wiederherzustellenden Schnappschuss.
inline bool undo_history_undo(UndoHistory& history, const std::string& current,
                              std::string& out, std::string& label) {
    if (history.undo.empty() || current.empty()) return false;
    UndoEntry entry = std::move(history.undo.back());
    history.undo.pop_back();
    // `current` zuerst sichern: Aufrufer dürfen dieselbe Variable für
    // `current` und `out` verwenden (mehrfach rückgängig in einer Schleife).
    UndoEntry wieder;
    wieder.label = entry.label;
    wieder.text = current;
    history.redo.push_back(std::move(wieder));
    undo_history_trim(history.redo);
    label = entry.label;
    out = entry.text;
    return true;
}

inline bool undo_history_redo(UndoHistory& history, const std::string& current,
                              std::string& out, std::string& label) {
    if (history.redo.empty() || current.empty()) return false;
    UndoEntry entry = std::move(history.redo.back());
    history.redo.pop_back();
    UndoEntry zurueck;
    zurueck.label = entry.label;
    zurueck.text = current;   // vor dem Schreiben von `out` (siehe oben)
    history.undo.push_back(std::move(zurueck));
    undo_history_trim(history.undo);
    label = entry.label;
    out = entry.text;
    return true;
}

inline void undo_history_clear(UndoHistory& history) {
    history.undo.clear();
    history.redo.clear();
}

// Eine Zeile im Verlaufs-Fenster. `steps` zählt ab 1 vom aktuellen Stand aus;
// `is_redo` sagt, ob die Zeile durch Wiederholen erreicht wird.
struct UndoHistoryRow {
    std::string label;
    int steps = 0;
    bool is_redo = false;
};

// Neuester Undo-Schritt zuerst, danach die wiederholbaren Schritte (zuletzt
// Rückgängig-Gemachtes zuerst) - so steht oben, was Strg+Z als Nächstes tut.
inline std::vector<UndoHistoryRow> undo_history_rows(const UndoHistory& history) {
    std::vector<UndoHistoryRow> rows;
    rows.reserve(history.undo.size() + history.redo.size());
    for (std::size_t i = history.undo.size(); i > 0; --i) {
        UndoHistoryRow row;
        row.label = history.undo[i - 1].label;
        row.steps = static_cast<int>(history.undo.size() - i + 1);
        rows.push_back(std::move(row));
    }
    for (std::size_t i = history.redo.size(); i > 0; --i) {
        UndoHistoryRow row;
        row.label = history.redo[i - 1].label;
        row.steps = static_cast<int>(history.redo.size() - i + 1);
        row.is_redo = true;
        rows.push_back(std::move(row));
    }
    return rows;
}

inline std::string undo_history_row_text(const UndoHistoryRow& row) {
    const std::string nummer = std::to_string(row.steps);
    if (row.is_redo) return "  +" + nummer + "  " + row.label + "  (wiederholbar)";
    return "  -" + nummer + "  " + row.label;
}

// Wie viele Undo- bzw. Redo-Schritte eine Zeile entfernt ist. Genau eines von
// beiden ist positiv; eine ungültige Zeile liefert 0/0 (Aufrufer tut nichts).
struct UndoHistoryPlan {
    int undo = 0;
    int redo = 0;
};

inline UndoHistoryPlan undo_history_plan(const UndoHistory& history, int row_index) {
    UndoHistoryPlan plan;
    if (row_index < 0) return plan;
    // Zeilen stehen neueste zuerst: Zeile 0 ist ein Undo-Schritt, Zeile 1 zwei.
    const std::size_t index = static_cast<std::size_t>(row_index);
    if (index < history.undo.size()) {
        plan.undo = static_cast<int>(index) + 1;
        return plan;
    }
    const std::size_t redo_index = index - history.undo.size();
    if (redo_index < history.redo.size())
        plan.redo = static_cast<int>(redo_index) + 1;
    return plan;
}

inline std::string undo_history_summary(const UndoHistory& history) {
    if (history.undo.empty() && history.redo.empty()) return "Kein Verlauf";
    std::string text = std::to_string(history.undo.size()) + " Schritt(e) rückgängig";
    if (!history.redo.empty())
        text += ", " + std::to_string(history.redo.size()) + " wiederholbar";
    return text;
}

} // namespace rune::editor
