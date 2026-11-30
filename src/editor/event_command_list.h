#pragma once
// ============================================================================
//  B4: portable Befehlslisten-Operationen für den Event-Editor (F6).
//
//  Suchen/Filter, Mehrfachauswahl und Umsortieren (Drag) arbeiten auf einer
//  einzelnen Befehlsliste (JsonValue-Array), die der Aufrufer über den Pfad
//  aufgelöst hat. Lesen verändert nichts; die Schreiboperationen mutieren die
//  übergebene Liste und melden, ob sich etwas geändert hat (ein Undo-Schritt
//  beim Aufrufer). Ohne Win32; kopflos geprüft in tools/json_test.cpp.
// ============================================================================

#include "editor/json.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

// ASCII-Groß-/Kleinschreibung falten; UTF-8-Folgebytes bleiben unverändert
// (Umlaute werden nur bytegleich gefunden, nicht über Groß/Klein hinweg).
inline char event_cmd_fold(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// Teilstring-Suche ohne Beachtung der ASCII-Groß-/Kleinschreibung. Eine leere
// Anfrage passt immer (Filter aus).
inline bool event_command_label_matches(const std::string& label, const std::string& query) {
    if (query.empty()) return true;
    if (query.size() > label.size()) return false;
    for (size_t i = 0; i + query.size() <= label.size(); ++i) {
        size_t j = 0;
        while (j < query.size() && event_cmd_fold(label[i + j]) == event_cmd_fold(query[j])) ++j;
        if (j == query.size()) return true;
    }
    return false;
}

// Filtert Zeilenbeschriftungen und liefert die passenden Zeilenindizes in
// ursprünglicher Reihenfolge. Leere Anfrage -> alle Zeilen.
inline std::vector<size_t> event_command_filter_rows(const std::vector<std::string>& labels,
                                                     const std::string& query) {
    std::vector<size_t> rows;
    rows.reserve(labels.size());
    for (size_t i = 0; i < labels.size(); ++i)
        if (event_command_label_matches(labels[i], query)) rows.push_back(i);
    return rows;
}

// Auswahl normalisieren: ungültige Indizes verwerfen, sortieren, Duplikate
// entfernen. Ergebnis ist aufsteigend und eindeutig.
inline std::vector<size_t> event_command_selection_normalize(std::vector<size_t> indices, size_t size) {
    std::vector<size_t> out;
    out.reserve(indices.size());
    for (size_t idx : indices) if (idx < size) out.push_back(idx);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// Mehrfachauswahl löschen. Die Indizes werden normalisiert und absteigend
// entfernt, damit sie gültig bleiben. Leere/ungültige Auswahl -> false.
inline bool event_command_remove_selected(JsonValue& list, const std::vector<size_t>& indices) {
    if (!list.is_arr()) return false;
    const std::vector<size_t> sel = event_command_selection_normalize(indices, list.arr.size());
    if (sel.empty()) return false;
    for (auto it = sel.rbegin(); it != sel.rend(); ++it)
        list.arr.erase(list.arr.begin() + static_cast<std::ptrdiff_t>(*it));
    return true;
}

// Mehrfachauswahl per Drag vor `target` verschieben (Original-Koordinate
// 0..Listengröße). Die relative Reihenfolge der Auswahl bleibt erhalten.
// Ein No-Op (zusammenhängender Block, der schon am Ziel steht) liefert false.
inline bool event_command_move_selected(JsonValue& list, const std::vector<size_t>& indices, size_t target) {
    if (!list.is_arr()) return false;
    const size_t size = list.arr.size();
    const std::vector<size_t> sel = event_command_selection_normalize(indices, size);
    if (sel.empty() || target > size) return false;

    // Block in aufsteigender Reihenfolge extrahieren.
    std::vector<JsonValue> block;
    block.reserve(sel.size());
    for (size_t idx : sel) block.push_back(list.arr[idx]);

    // Einfügeposition im reduzierten Array: Ziel minus Auswahl davor.
    size_t before = 0;
    for (size_t idx : sel) if (idx < target) ++before;
    const size_t insert_pos = target - before;

    // No-Op: zusammenhängender Block, der bereits vor insert_pos steht.
    bool contiguous = true;
    for (size_t i = 1; i < sel.size(); ++i)
        if (sel[i] != sel[i - 1] + 1) { contiguous = false; break; }
    if (contiguous && insert_pos == sel[0]) return false;

    for (auto it = sel.rbegin(); it != sel.rend(); ++it)
        list.arr.erase(list.arr.begin() + static_cast<std::ptrdiff_t>(*it));
    list.arr.insert(list.arr.begin() + static_cast<std::ptrdiff_t>(insert_pos), block.begin(), block.end());
    return true;
}

} // namespace rune::editor
