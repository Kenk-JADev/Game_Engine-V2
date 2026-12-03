#pragma once
// Etappe 37: Icon- und Fettwahl für den XP-Kartenbaum. Reine Logik ohne Win32.
// B3: dazu Gruppen (Ordner) und ein frei wählbares Karten-Icon.

#include <cstddef>
#include <vector>

namespace rune::editor {

enum MapTreeIcon : int {
    MapIconRoot = 0,
    MapIconBranch = 1,
    MapIconLeaf = 2,
    MapIconStart = 3,
    MapIconGroup = 4,        // B3: Ordner im Kartenbaum
    MapIconGroupOpen = 5,    // B3: aufgeklappter Ordner
    MapIconDungeon = 6,      // B3: frei wählbare Karten-Icons
    MapIconTown = 7,
    MapIconWorld = 8,
    MapIconCount = 9,
};

inline bool map_tree_has_children(const std::vector<int>& depths, std::size_t i) {
    return i + 1 < depths.size() && depths[i + 1] > depths[i];
}

inline int map_tree_icon(int depth, bool has_children, bool is_start) {
    (void)depth; // die Baumstruktur kommt aus den Tiefen, das Icon aus dem Zustand
    if (is_start) return MapIconStart;
    return has_children ? MapIconBranch : MapIconLeaf;
}

// B3: Ist ein gespeichertes Karten-Icon gültig? Nur die frei wählbaren Icons
// sind erlaubt - Start/Ordner/Wurzel berechnet der Baum selbst, sie dürfen
// nicht als Dauerzustand in den Projektdaten stehen.
inline bool map_tree_icon_valid(int icon) {
    return icon == MapIconLeaf || icon == MapIconBranch || icon == MapIconDungeon ||
           icon == MapIconTown || icon == MapIconWorld;
}

// B3: Gespeichertes Wunsch-Icon anwenden. Die Startkarte behält ihr Stern-Icon
// (der Projektstart muss immer erkennbar bleiben), ein Ordner sein Ordner-Icon.
// Ohne gültigen Wunsch bleibt die bisherige Rechnung aus map_tree_icon.
inline int map_tree_icon_for(int depth, bool has_children, bool is_start, bool is_group,
                             bool expanded, int wished) {
    if (is_group) return expanded ? MapIconGroupOpen : MapIconGroup;
    if (is_start) return MapIconStart;
    if (map_tree_icon_valid(wished)) return wished;
    return map_tree_icon(depth, has_children, is_start);
}

// B3: Namen der wählbaren Karten-Icons in Menü-Reihenfolge. Der Editor zeigt
// sie im Kontextmenü; die Reihenfolge ist Teil der Oberfläche.
inline const std::vector<int>& map_tree_icon_choices() {
    static const std::vector<int> wahl = { MapIconLeaf, MapIconBranch, MapIconDungeon,
                                           MapIconTown, MapIconWorld };
    return wahl;
}

} // namespace rune::editor
