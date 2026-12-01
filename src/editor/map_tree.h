#pragma once
// ============================================================================
//  Z8: Kartenbaum-Hierarchie wie im RPG Maker XP - Einrücktiefen je Karte.
//
//  Reine Rechnung ohne Win32, damit CI sie portabel prüfen kann
//  (`tools/editor_workflow_test.cpp`). Der Editor speichert die Tiefen als
//  "map_tree": { "<karten-id>": tiefe } und die Reihenfolge als
//  "map_order": [ "<karten-id>", ... ] in der system.json des Projekts. Beim
//  Drag&Drop-Umhängen wandern Dateiliste, Namen und Tiefen gemeinsam (gleiches
//  Block-Remove/Insert), damit Namen und Tiefen nie auseinanderlaufen; der
//  Editor löst die aktuelle Karte danach über den Dateinamen neu auf. Die
//  Engine liest beide Schlüssel nicht.
//
//  Invariante (Normalisierung): die erste Karte steht auf Stufe 0 und keine
//  Karte tiefer als eine Stufe unter ihrer Vorgängerin - sonst gäbe es Knoten
//  ohne Elternteil.
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

inline constexpr int MAP_TREE_MAX_DEPTH = 8;

// Einrücktiefe aus einem JSON-Wert: nur echte Zahlen > 0, geklemmt auf 0..MAX.
inline int map_tree_depth_from(double wert, bool ist_zahl) {
    if (!ist_zahl || !(wert > 0.0)) return 0;
    return static_cast<int>(std::min(wert, static_cast<double>(MAP_TREE_MAX_DEPTH)));
}

// Tiefen normalisieren (siehe Invariante oben).
inline void map_tree_normalize(std::vector<int>& tiefen) {
    int vorgaenger = 0;
    for (std::size_t i = 0; i < tiefen.size(); ++i) {
        const int grenze = i == 0 ? 0 : vorgaenger + 1;
        tiefen[i] = std::clamp(tiefen[i], 0, grenze);
        vorgaenger = tiefen[i];
    }
}

// B3: Größe des Teilbaum-Blocks ab `von` (Knoten + zusammenhängender Block
// tieferer Stufen). 0 bei ungültigem Index. Dieselbe Rechnung benutzt der
// Editor, um Dateiliste/Namen/Tiefen mit demselben Block umzusortieren.
inline int map_tree_block_size(const std::vector<int>& tiefen, int von) {
    const int n = static_cast<int>(tiefen.size());
    if (von < 0 || von >= n) return 0;
    const int wurzel = tiefen[static_cast<std::size_t>(von)];
    int ende = von + 1;
    while (ende < n && tiefen[static_cast<std::size_t>(ende)] > wurzel) ++ende;
    return ende - von;
}

// B3: Generisches Block-Remove/Insert. Schneidet [von, von+block) aus und fügt
// es bei `nach` wieder ein (Einfügeindex in der Liste NACH dem Entfernen,
// 0..n-block). Auf Dateiliste, Namen und Tiefen mit DEMSELBEN von/block/nach
// angewandt, bleiben die drei Listen deckungsgleich. false bei ungültigen
// Indizes; `nach == von` lässt die Reihenfolge unverändert (gibt true zurück).
template <class T>
inline bool map_tree_reorder(std::vector<T>& liste, int von, int block, int nach) {
    const int n = static_cast<int>(liste.size());
    if (von < 0 || block <= 0 || von + block > n) return false;
    if (nach < 0 || nach > n - block) return false;
    if (nach == von) return true;
    std::vector<T> teil(liste.begin() + von, liste.begin() + von + block);
    liste.erase(liste.begin() + von, liste.begin() + von + block);
    liste.insert(liste.begin() + nach, teil.begin(), teil.end());
    return true;
}

// B3: Einen Teilbaum (Knoten + zusammenhängender Block tieferer Stufen) an
// eine neue Position verschieben und auf eine neue Tiefe setzen — das Herz
// des Drag&Drop-Umhängens. `von` ist der Wurzel-Index des Blocks, `nach` der
// Einfügeindex in der Liste NACH dem Entfernen des Blocks (0..n-Blockgröße),
// `neue_tiefe` die Tiefe der Wurzel am Ziel (der ganze Block wandert um die
// Differenz mit). Danach wird normalisiert. Rückgabe false bei ungültigen
// Indizes oder einem echten Noop (gleiche Position UND gleiche Tiefe).
inline bool map_tree_move(std::vector<int>& tiefen, int von, int nach, int neue_tiefe) {
    const int n = static_cast<int>(tiefen.size());
    const int block = map_tree_block_size(tiefen, von);
    if (block == 0) return false;
    if (nach < 0 || nach > n - block) return false;
    const int wurzel = tiefen[static_cast<std::size_t>(von)];
    if (nach == von && neue_tiefe == wurzel) return false;
    const int delta = neue_tiefe - wurzel;
    for (int i = von; i < von + block; ++i)
        tiefen[static_cast<std::size_t>(i)] =
            std::clamp(tiefen[static_cast<std::size_t>(i)] + delta, 0, MAP_TREE_MAX_DEPTH);
    map_tree_reorder(tiefen, von, block, nach);
    map_tree_normalize(tiefen);
    return true;
}

// B3: Permutation aus gespeicherter Reihenfolge (`map_order`). `ids` stehen in
// Dateilisten-Reihenfolge, `order` ist die gewünschte Reihenfolge der Karten-IDs.
// Ergebnis sind Indizes in die Dateiliste: zuerst die IDs aus `order` (in deren
// Reihenfolge, nur vorhandene, jede höchstens einmal), dann alle übrigen in
// Dateilisten-Reihenfolge (neue Karten ans Ende). Ohne `order` bleibt die
// Dateilisten-Reihenfolge erhalten. Der Editor wendet die Permutation auf
// Dateiliste UND Namen an, damit beide deckungsgleich bleiben.
inline std::vector<int> map_tree_order_permutation(const std::vector<std::string>& ids,
                                                   const std::vector<std::string>& order) {
    const int n = static_cast<int>(ids.size());
    std::vector<bool> used(static_cast<std::size_t>(n), false);
    std::vector<int> perm;
    perm.reserve(static_cast<std::size_t>(n));
    for (const std::string& want : order) {
        for (int i = 0; i < n; ++i) {
            if (used[static_cast<std::size_t>(i)]) continue;
            if (ids[static_cast<std::size_t>(i)] == want) {
                perm.push_back(i);
                used[static_cast<std::size_t>(i)] = true;
                break;
            }
        }
    }
    for (int i = 0; i < n; ++i)
        if (!used[static_cast<std::size_t>(i)]) perm.push_back(i);
    return perm;
}

// Einrücken (+1) oder Ausrücken (-1) für einen Knoten. Der Teilbaum (der
// zusammenhängende Block tieferer Stufen) wandert mit, damit die Invariante
// erhalten bleibt. Rückgabe false, wenn die Bewegung nicht möglich ist:
// die erste Karte kann nicht einrücken (kein Elternteil), Stufe 0 nicht
// weiter ausrücken, Stufe MAX nicht weiter einrücken.
inline bool map_tree_shift(std::vector<int>& tiefen, int index, int delta) {
    if (delta == 0 || index < 0 || index >= static_cast<int>(tiefen.size())) return false;
    const std::size_t pos = static_cast<std::size_t>(index);
    if (delta > 0 && (index == 0 || tiefen[pos] >= MAP_TREE_MAX_DEPTH)) return false;
    if (delta < 0 && tiefen[pos] == 0) return false;
    const int wurzel = tiefen[pos];
    for (std::size_t i = pos; i < tiefen.size(); ++i) {
        if (i != pos && tiefen[i] <= wurzel) break;   // Teilbaum endet hier
        tiefen[i] = std::clamp(tiefen[i] + delta, 0, MAP_TREE_MAX_DEPTH);
    }
    return true;
}

} // namespace rune::editor
