#pragma once
// ============================================================================
//  B3: Kartenbaum-Zeilen, Gruppen (Ordner) und Mehrfachauswahl.
//
//  Reine Logik ohne Win32, damit CI sie portabel prüfen kann
//  (`tools/editor_workflow_test.cpp`). Der Kartenbaum besteht aus ZEILEN:
//  jede Zeile ist entweder eine Karte oder eine Gruppe. Die Tiefen liegen
//  parallel dazu in einem std::vector<int>, sodass die bestehenden
//  Baum-Algorithmen aus map_tree.h (Blockgröße, Umhängen, Ein-/Ausrücken)
//  unverändert darauf rechnen.
//
//  Gruppen sind reine Ordner: sie haben keine Kartendatei. Gespeichert wird
//  das im Projekt (system.json), die Engine liest keinen dieser Schlüssel:
//    "map_groups": [ { "id": "g1", "name": "Welt 1" }, ... ]
//    "map_order":  [ "gruppe:g1", "welt01", ... ]
//    "map_tree":   { "gruppe:g1": 0, "welt01": 1, ... }
//    "map_icons":  { "welt01": 2, ... }
//
//  Mehrfachauswahl: der Win32-TreeView markiert von sich aus nur eine Zeile.
//  Die Auswahl wird deshalb hier geführt (Zeilenindizes + Anker für Shift) und
//  der Editor malt sie über TVIS_SELECTED. Für Löschen/Verschieben zählt nur
//  die OBERSTE ausgewählte Zeile eines Teilbaums - sonst würde ein Kind
//  doppelt entfernt oder zweimal verschoben.
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "editor/map_tree.h"

namespace rune::editor {

// Eine Zeile: Karte (group=false, ref = Index in map_files) oder Gruppe
// (group=true, ref = Index in map_groups).
struct MapTreeRow {
    bool group = false;
    int ref = -1;

    friend bool operator==(const MapTreeRow& a, const MapTreeRow& b) {
        return a.group == b.group && a.ref == b.ref;
    }
};

// Gruppen-IDs teilen sich map_order/map_tree mit den Karten-IDs. Das Präfix
// hält sie auseinander, auch wenn eine Karte zufällig "g1" heißt.
inline constexpr const char* MAP_GROUP_PREFIX = "gruppe:";

inline std::string map_group_key(const std::string& id) { return MAP_GROUP_PREFIX + id; }

inline bool map_group_is_key(const std::string& key) {
    const std::string prefix = MAP_GROUP_PREFIX;
    return key.size() > prefix.size() && key.compare(0, prefix.size(), prefix) == 0;
}

inline std::string map_group_id(const std::string& key) {
    return map_group_is_key(key) ? key.substr(std::string(MAP_GROUP_PREFIX).size()) : std::string();
}

// Freie Gruppen-ID: g1, g2, ... (erste freie Nummer).
inline std::string map_group_free_id(const std::vector<std::string>& vorhanden) {
    for (int n = 1; n < 100000; ++n) {
        const std::string want = "g" + std::to_string(n);
        if (std::find(vorhanden.begin(), vorhanden.end(), want) == vorhanden.end()) return want;
    }
    return std::string();
}

// ---------------------------------------------------------------------------
//  Auswahl
// ---------------------------------------------------------------------------

struct MapTreeSelection {
    std::vector<int> rows;   // aufsteigend, ohne Dubletten
    int anchor = -1;         // Bezugspunkt für Shift-Klick

    bool empty() const { return rows.empty(); }
    std::size_t size() const { return rows.size(); }
    bool has(int row) const { return std::find(rows.begin(), rows.end(), row) != rows.end(); }
};

inline void map_tree_selection_sort(MapTreeSelection& sel) {
    std::sort(sel.rows.begin(), sel.rows.end());
    sel.rows.erase(std::unique(sel.rows.begin(), sel.rows.end()), sel.rows.end());
}

// Ein Klick auf `row`. Ohne Zusatztaste ersetzt er die Auswahl, mit Strg
// schaltet er die Zeile um, mit Shift nimmt er den Bereich ab dem Anker.
// `count` ist die Zeilenzahl; ein Klick ins Leere (row < 0) leert die Auswahl.
inline void map_tree_select_click(MapTreeSelection& sel, int row, bool ctrl, bool shift, int count) {
    if (row < 0 || row >= count) {
        sel.rows.clear();
        sel.anchor = -1;
        return;
    }
    if (shift && sel.anchor >= 0 && sel.anchor < count) {
        const int von = std::min(sel.anchor, row);
        const int bis = std::max(sel.anchor, row);
        if (!ctrl) sel.rows.clear();
        for (int i = von; i <= bis; ++i) sel.rows.push_back(i);
        map_tree_selection_sort(sel);
        return;   // Anker bleibt, wie in jeder Baumliste
    }
    if (ctrl) {
        const auto it = std::find(sel.rows.begin(), sel.rows.end(), row);
        if (it != sel.rows.end()) sel.rows.erase(it);
        else sel.rows.push_back(row);
        map_tree_selection_sort(sel);
        sel.anchor = row;
        return;
    }
    sel.rows.assign(1, row);
    sel.anchor = row;
}

// Nach einem Neu-Aufbau dürfen keine Zeilenindizes mehr in der Auswahl
// stehen, die es nicht mehr gibt.
inline void map_tree_selection_clamp(MapTreeSelection& sel, int count) {
    std::vector<int> behalten;
    for (int row : sel.rows)
        if (row >= 0 && row < count) behalten.push_back(row);
    sel.rows = std::move(behalten);
    if (sel.anchor >= count) sel.anchor = -1;
}

// Liegt `row` im Teilbaum von `root` (echtes Kind, nicht die Wurzel selbst)?
inline bool map_tree_in_subtree(const std::vector<int>& tiefen, int root, int row) {
    const int n = static_cast<int>(tiefen.size());
    if (root < 0 || root >= n || row <= root || row >= n) return false;
    return row < root + map_tree_block_size(tiefen, root);
}

// Die WURZELN der Auswahl: ausgewählte Zeilen, deren Vorfahr nicht selbst
// ausgewählt ist. Nur diese werden gelöscht oder verschoben - ein mitgewähltes
// Kind wandert mit seinem Eltern-Teilbaum und zählt nicht noch einmal.
inline std::vector<int> map_tree_selection_roots(const std::vector<int>& tiefen,
                                                 const MapTreeSelection& sel) {
    std::vector<int> sorted = sel.rows;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    std::vector<int> roots;
    for (int row : sorted) {
        if (row < 0 || row >= static_cast<int>(tiefen.size())) continue;
        bool gedeckt = false;
        for (int root : roots) {
            if (map_tree_in_subtree(tiefen, root, row)) { gedeckt = true; break; }
        }
        if (!gedeckt) roots.push_back(row);
    }
    return roots;
}

// Alle Zeilen, die die Auswahl wirklich betrifft (Wurzeln + ihre Teilbäume),
// aufsteigend. Das ist die Menge, die beim Löschen verschwindet.
inline std::vector<int> map_tree_selection_covered(const std::vector<int>& tiefen,
                                                   const MapTreeSelection& sel) {
    std::vector<int> alle;
    for (int root : map_tree_selection_roots(tiefen, sel)) {
        const int block = map_tree_block_size(tiefen, root);
        for (int i = root; i < root + block; ++i) alle.push_back(i);
    }
    std::sort(alle.begin(), alle.end());
    alle.erase(std::unique(alle.begin(), alle.end()), alle.end());
    return alle;
}

// Löschen mehrerer Teilbäume. Die Blöcke werden von hinten nach vorne
// entfernt, damit die vorderen Indizes gültig bleiben. `zeilen` und `tiefen`
// müssen gleich lang sein; die Auswahl wird danach geleert. Rückgabe ist die
// Zahl entfernter Zeilen (0 = nichts ausgewählt / ungültig).
template <class T>
inline int map_tree_delete_selection(std::vector<T>& zeilen, std::vector<int>& tiefen,
                                     MapTreeSelection& sel) {
    if (zeilen.size() != tiefen.size()) return 0;
    std::vector<int> roots = map_tree_selection_roots(tiefen, sel);
    if (roots.empty()) return 0;
    std::sort(roots.begin(), roots.end(), std::greater<int>());
    int entfernt = 0;
    for (int root : roots) {
        const int block = map_tree_block_size(tiefen, root);
        if (block <= 0) continue;
        zeilen.erase(zeilen.begin() + root, zeilen.begin() + root + block);
        tiefen.erase(tiefen.begin() + root, tiefen.begin() + root + block);
        entfernt += block;
    }
    sel.rows.clear();
    sel.anchor = -1;
    map_tree_normalize(tiefen);
    return entfernt;
}

// Mehrere Teilbäume unter eine Zielzeile hängen - dieselbe Geste wie das
// Drag&Drop einer einzelnen Karte (`map_tree_move`), nur für eine Auswahl.
// `ziel` ist der Zeilenindex in der AUSGANGSliste; die Blöcke landen direkt
// hinter der Zielzeile mit Tiefe = Ziel+1, genau wie beim Einzel-Drag.
// `ziel < 0` hängt auf oberster Ebene ans Ende. Die Reihenfolge der Auswahl
// bleibt erhalten und alle ausgewählten Wurzeln werden Geschwister auf der
// Zieltiefe (jede mit ihrem eigenen Teilbaum darunter). false bei leerer
// Auswahl, wenn das Ziel selbst in der Auswahl liegt oder bei einem Noop.
// `als_kind` wählt die Geste: true = Kind der Zielzeile (direkt hinter ihr,
// Tiefe Ziel+1, das Drag&Drop-Verhalten), false = Geschwister HINTER dem ganzen
// Ziel-Teilbaum auf gleicher Tiefe (das brauchen Einfügen und "Neue Karte").
template <class T>
inline bool map_tree_move_selection(std::vector<T>& zeilen, std::vector<int>& tiefen,
                                    const MapTreeSelection& sel, int ziel, bool als_kind = true) {
    if (zeilen.size() != tiefen.size()) return false;
    const int n = static_cast<int>(tiefen.size());
    const std::vector<int> roots = map_tree_selection_roots(tiefen, sel);
    if (roots.empty()) return false;
    if (ziel >= n) return false;

    const std::vector<int> covered = map_tree_selection_covered(tiefen, sel);
    auto ist_gedeckt = [&covered](int row) {
        return std::find(covered.begin(), covered.end(), row) != covered.end();
    };
    if (ziel >= 0 && ist_gedeckt(ziel)) return false;   // Ziel wandert selbst mit

    // Als Geschwister landet der Wurf hinter dem GANZEN Ziel-Teilbaum, sonst
    // direkt hinter der Zielzeile.
    const int letzte = als_kind ? ziel : ziel + map_tree_block_size(tiefen, ziel) - 1;
    const int bis = ziel < 0 ? -1 : std::min(letzte, n - 1);
    // Einfügeindex in der Liste NACH dem Entfernen: Zahl der bleibenden Zeilen
    // bis einschließlich des Ziels. ziel < 0 bedeutet "ans Ende".
    int nach = 0;
    if (bis < 0) {
        nach = n - static_cast<int>(covered.size());
    } else {
        for (int i = 0; i <= bis; ++i)
            if (!ist_gedeckt(i)) ++nach;
    }
    const int ziel_tiefe = ziel < 0 ? -1 : tiefen[static_cast<std::size_t>(ziel)];
    const int neue_tiefe = ziel < 0 ? 0
                                    : std::min(ziel_tiefe + (als_kind ? 1 : 0), MAP_TREE_MAX_DEPTH);

    // Blöcke einsammeln (in Auswahlreihenfolge). Jede Wurzel bekommt ihre
    // EIGENE Verschiebung, damit alle auf der Zieltiefe landen - sonst bliebe
    // ein vorher tiefer hängender Baum nach dem Wurf weiter eingerückt.
    std::vector<T> block_zeilen;
    std::vector<int> block_tiefen;
    for (int root : roots) {
        const int block = map_tree_block_size(tiefen, root);
        const int delta = neue_tiefe - tiefen[static_cast<std::size_t>(root)];
        for (int i = root; i < root + block; ++i) {
            block_zeilen.push_back(zeilen[static_cast<std::size_t>(i)]);
            block_tiefen.push_back(std::clamp(tiefen[static_cast<std::size_t>(i)] + delta,
                                              0, MAP_TREE_MAX_DEPTH));
        }
    }
    // Rest ohne die verschobenen Zeilen, in ursprünglicher Reihenfolge.
    std::vector<T> neue_zeilen;
    std::vector<int> neue_tiefen;
    neue_zeilen.reserve(static_cast<std::size_t>(n));
    neue_tiefen.reserve(static_cast<std::size_t>(n));
    std::size_t covered_pos = 0;
    for (int i = 0; i < n; ++i) {
        if (covered_pos < covered.size() && covered[covered_pos] == i) { ++covered_pos; continue; }
        neue_zeilen.push_back(zeilen[static_cast<std::size_t>(i)]);
        neue_tiefen.push_back(tiefen[static_cast<std::size_t>(i)]);
    }
    neue_zeilen.insert(neue_zeilen.begin() + nach, block_zeilen.begin(), block_zeilen.end());
    neue_tiefen.insert(neue_tiefen.begin() + nach, block_tiefen.begin(), block_tiefen.end());
    map_tree_normalize(neue_tiefen);
    if (neue_zeilen == zeilen && neue_tiefen == tiefen) return false;   // echter Noop
    zeilen = std::move(neue_zeilen);
    tiefen = std::move(neue_tiefen);
    return true;
}

// Ein-/Ausrücken mehrerer Teilbäume. Jeder Wurzel-Teilbaum wandert um delta;
// mitgewählte Kinder zählen nicht doppelt. false, wenn keine Bewegung möglich
// ist (erste Zeile einrücken, Stufe 0 ausrücken, Stufe MAX einrücken).
inline bool map_tree_shift_selection(std::vector<int>& tiefen, const MapTreeSelection& sel, int delta) {
    if (delta == 0) return false;
    const std::vector<int> roots = map_tree_selection_roots(tiefen, sel);
    if (roots.empty()) return false;
    const std::vector<int> vorher = tiefen;
    bool bewegt = false;
    for (int root : roots)
        if (map_tree_shift(tiefen, root, delta)) bewegt = true;
    if (!bewegt) { tiefen = vorher; return false; }
    map_tree_normalize(tiefen);
    return tiefen != vorher;
}

// Auswahl nach dem Löschen/Verschieben auf dieselben ZEILEN-INHALTE
// zurückführen (Indizes haben sich verschoben). Verschwundene Zeilen fallen weg.
template <class T>
inline void map_tree_selection_remap(MapTreeSelection& sel, const std::vector<T>& vorher,
                                     const std::vector<T>& nachher) {
    std::vector<int> neu;
    for (int row : sel.rows) {
        if (row < 0 || row >= static_cast<int>(vorher.size())) continue;
        const auto it = std::find(nachher.begin(), nachher.end(), vorher[static_cast<std::size_t>(row)]);
        if (it != nachher.end()) neu.push_back(static_cast<int>(it - nachher.begin()));
    }
    sel.rows = std::move(neu);
    map_tree_selection_sort(sel);
    map_tree_selection_clamp(sel, static_cast<int>(nachher.size()));
}

// ---------------------------------------------------------------------------
//  Zeilen <-> Karten/Gruppen
// ---------------------------------------------------------------------------

// Zeilen aus gespeicherter Reihenfolge bauen. `karten` stehen in
// Dateilisten-Reihenfolge, `gruppen` in Speicherreihenfolge; `order` mischt
// beide über ihre Schlüssel (Karten-ID bzw. map_group_key). Einträge aus
// `order` kommen zuerst (nur vorhandene, jeder höchstens einmal), danach alle
// übrigen Karten und dann alle übrigen Gruppen - neue Karten erscheinen also
// am Ende, nicht mitten im Baum.
inline std::vector<MapTreeRow> map_tree_rows_from_order(const std::vector<std::string>& karten,
                                                        const std::vector<std::string>& gruppen,
                                                        const std::vector<std::string>& order) {
    std::vector<bool> karte_da(karten.size(), false);
    std::vector<bool> gruppe_da(gruppen.size(), false);
    std::vector<MapTreeRow> zeilen;
    zeilen.reserve(karten.size() + gruppen.size());
    for (const std::string& key : order) {
        if (map_group_is_key(key)) {
            const std::string id = map_group_id(key);
            for (std::size_t i = 0; i < gruppen.size(); ++i) {
                if (gruppe_da[i] || gruppen[i] != id) continue;
                gruppe_da[i] = true;
                zeilen.push_back(MapTreeRow{ true, static_cast<int>(i) });
                break;
            }
        } else {
            for (std::size_t i = 0; i < karten.size(); ++i) {
                if (karte_da[i] || karten[i] != key) continue;
                karte_da[i] = true;
                zeilen.push_back(MapTreeRow{ false, static_cast<int>(i) });
                break;
            }
        }
    }
    for (std::size_t i = 0; i < karten.size(); ++i)
        if (!karte_da[i]) zeilen.push_back(MapTreeRow{ false, static_cast<int>(i) });
    for (std::size_t i = 0; i < gruppen.size(); ++i)
        if (!gruppe_da[i]) zeilen.push_back(MapTreeRow{ true, static_cast<int>(i) });
    return zeilen;
}

// Schlüssel einer Zeile für map_order/map_tree/map_icons.
inline std::string map_tree_row_key(const MapTreeRow& row, const std::vector<std::string>& karten,
                                    const std::vector<std::string>& gruppen) {
    const std::vector<std::string>& quelle = row.group ? gruppen : karten;
    if (row.ref < 0 || row.ref >= static_cast<int>(quelle.size())) return std::string();
    const std::string& id = quelle[static_cast<std::size_t>(row.ref)];
    return row.group ? map_group_key(id) : id;
}

// Zeile zu einem Schlüssel finden (-1 = nicht im Baum).
inline int map_tree_row_of_key(const std::vector<MapTreeRow>& zeilen,
                               const std::vector<std::string>& karten,
                               const std::vector<std::string>& gruppen, const std::string& key) {
    for (std::size_t i = 0; i < zeilen.size(); ++i)
        if (map_tree_row_key(zeilen[i], karten, gruppen) == key) return static_cast<int>(i);
    return -1;
}

// Karten-IDs in Baumreihenfolge (nur Karten, Gruppen fallen heraus). Der
// Editor wendet das auf Dateiliste und Namen an, damit beide deckungsgleich
// bleiben und die Objektliste weiter über Kartenindizes arbeitet.
inline std::vector<int> map_tree_card_order(const std::vector<MapTreeRow>& zeilen) {
    std::vector<int> reihenfolge;
    for (const MapTreeRow& row : zeilen)
        if (!row.group) reihenfolge.push_back(row.ref);
    return reihenfolge;
}

} // namespace rune::editor
