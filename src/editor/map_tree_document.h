#pragma once
// ============================================================================
//  B3: Das Kartenbaum-Dokument - Karten, Gruppen, Tiefen, Auswahl und Icons.
//
//  Reine Logik ohne Win32 (CI: tools/editor_workflow_test.cpp). Der Editor
//  hält genau eine Instanz davon; die Win32-Schicht zeichnet sie nur und
//  reicht Klicks weiter. So sind Mehrfachauswahl, Gruppen und Icons kopflos
//  prüfbar, obwohl der Baum selbst ein Windows-Steuerelement ist.
//
//  Zwei Sichten auf dieselben Daten:
//    * ZEILEN (rows + depth) sind der Baum, wie ihn der Benutzer sieht -
//      Karten und Gruppen gemischt, mit Einrücktiefe.
//    * KARTEN (files + names) sind die Dateiliste in Baumreihenfolge, ohne
//      Gruppen. Alle bestehenden Editorwege (Laden, Löschen, Kopieren)
//      arbeiten weiter mit Kartenindizes.
//  `sync_cards` hält beide deckungsgleich; der Editor löst die aktuelle Karte
//  danach über ihren Dateinamen neu auf.
//
//  Gespeichert wird das im Projekt (system.json), die Engine liest es nicht:
//    map_groups, map_order, map_tree, map_icons.
// ============================================================================

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "editor/map_tree.h"
#include "editor/map_tree_icons.h"
#include "editor/map_tree_rows.h"

namespace rune::editor {

struct MapTreeGroup {
    std::string id;
    std::string name;
};

struct MapTreeDocument {
    std::vector<std::string> files;   // Kartendateien in Baumreihenfolge
    std::vector<std::string> names;   // Anzeigenamen, deckungsgleich zu files
    std::vector<MapTreeGroup> groups;
    std::vector<MapTreeRow> rows;
    std::vector<int> depth;           // Einrücktiefe, deckungsgleich zu rows
    MapTreeSelection sel;
    std::vector<std::pair<std::string, int>> icons;   // Karten-ID -> Wunsch-Icon

    // ---- Zeilen <-> Karten -------------------------------------------------

    std::vector<std::string> card_ids() const {
        std::vector<std::string> ids;
        ids.reserve(files.size());
        for (const std::string& f : files)
            ids.push_back(f.size() > 5 ? f.substr(0, f.size() - 5) : f);
        return ids;
    }

    std::vector<std::string> group_ids() const {
        std::vector<std::string> ids;
        ids.reserve(groups.size());
        for (const MapTreeGroup& g : groups) ids.push_back(g.id);
        return ids;
    }

    std::string row_key(int row) const {
        if (row < 0 || row >= static_cast<int>(rows.size())) return std::string();
        return map_tree_row_key(rows[static_cast<std::size_t>(row)], card_ids(), group_ids());
    }

    int row_of_key(const std::string& key) const {
        return map_tree_row_of_key(rows, card_ids(), group_ids(), key);
    }

    // Kartenindex einer Zeile (-1 für Gruppen und ungültige Zeilen).
    int card_of_row(int row) const {
        if (row < 0 || row >= static_cast<int>(rows.size())) return -1;
        const MapTreeRow& r = rows[static_cast<std::size_t>(row)];
        return r.group ? -1 : r.ref;
    }

    // Zeile eines Kartenindex (-1, wenn die Karte nicht im Baum steht).
    int row_of_card(int card) const {
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (!rows[i].group && rows[i].ref == card) return static_cast<int>(i);
        return -1;
    }

    int row_depth(int row) const {
        return row >= 0 && row < static_cast<int>(depth.size()) ? depth[static_cast<std::size_t>(row)] : 0;
    }

    bool row_is_group(int row) const {
        return row >= 0 && row < static_cast<int>(rows.size()) && rows[static_cast<std::size_t>(row)].group;
    }

    std::string row_name(int row) const {
        if (row < 0 || row >= static_cast<int>(rows.size())) return std::string();
        const MapTreeRow& r = rows[static_cast<std::size_t>(row)];
        if (r.group) {
            if (r.ref < 0 || r.ref >= static_cast<int>(groups.size())) return std::string();
            return groups[static_cast<std::size_t>(r.ref)].name;
        }
        if (r.ref < 0 || r.ref >= static_cast<int>(names.size())) return std::string();
        return names[static_cast<std::size_t>(r.ref)];
    }

    // ---- Aufbau ------------------------------------------------------------

    // Zeilen aus gespeicherter Reihenfolge und Tiefen bauen. `order` mischt
    // Karten- und Gruppen-IDs; unbekannte Einträge fallen weg, neue Karten
    // hängen hinten an. Die Tiefen werden normalisiert (kein Knoten ohne
    // Elternteil). Die Auswahl wird auf gültige Zeilen geklemmt.
    void rebuild(const std::vector<std::string>& order,
                 const std::vector<std::pair<std::string, int>>& tiefen) {
        rows = map_tree_rows_from_order(card_ids(), group_ids(), order);
        depth.assign(rows.size(), 0);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const std::string key = map_tree_row_key(rows[i], card_ids(), group_ids());
            for (const auto& paar : tiefen) {
                if (paar.first != key) continue;
                depth[i] = map_tree_depth_from(static_cast<double>(paar.second), true);
                break;
            }
        }
        map_tree_normalize(depth);
        map_tree_selection_clamp(sel, static_cast<int>(rows.size()));
        sync_cards();
    }

    // Dateiliste und Namen in Baumreihenfolge bringen. Die Gruppenzeilen
    // fallen heraus; die Reihenfolge der Karten folgt dem Baum.
    void sync_cards() {
        const std::vector<int> reihenfolge = map_tree_card_order(rows);
        std::vector<std::string> neue_files;
        std::vector<std::string> neue_names;
        neue_files.reserve(reihenfolge.size());
        neue_names.reserve(reihenfolge.size());
        for (int ref : reihenfolge) {
            if (ref < 0 || ref >= static_cast<int>(files.size())) continue;
            neue_files.push_back(files[static_cast<std::size_t>(ref)]);
            neue_names.push_back(ref < static_cast<int>(names.size())
                                    ? names[static_cast<std::size_t>(ref)] : std::string());
        }
        files = std::move(neue_files);
        names = std::move(neue_names);
        // Die Zeilen zeigen jetzt auf die neue Dateilisten-Reihenfolge.
        int karte = 0;
        for (MapTreeRow& r : rows)
            if (!r.group) r.ref = karte++;
    }

    // ---- Gruppen -----------------------------------------------------------

    // Neue Gruppe anlegen (leerer Name wird abgelehnt). Sie landet direkt
    // hinter `nach_zeile` auf derselben Tiefe, ohne Ziel auf oberster Ebene.
    // Rückgabe ist der Zeilenindex der neuen Gruppe, -1 bei Fehler.
    int add_group(const std::string& name, int nach_zeile) {
        if (name.empty()) return -1;
        const std::string id = map_group_free_id(group_ids());
        if (id.empty()) return -1;
        groups.push_back(MapTreeGroup{ id, name });
        MapTreeRow zeile{ true, static_cast<int>(groups.size()) - 1 };
        int pos = static_cast<int>(rows.size());
        int tiefe = 0;
        if (nach_zeile >= 0 && nach_zeile < static_cast<int>(rows.size())) {
            pos = nach_zeile + 1;
            tiefe = row_depth(nach_zeile);
        }
        rows.insert(rows.begin() + pos, zeile);
        depth.insert(depth.begin() + pos, tiefe);
        map_tree_normalize(depth);
        // Auswahl und Kartenindizes folgen der neuen Zeilenliste.
        std::vector<int> neu;
        for (int row : sel.rows) neu.push_back(row >= pos ? row + 1 : row);
        sel.rows = std::move(neu);
        if (sel.anchor >= pos) ++sel.anchor;
        sync_cards();
        return pos;
    }

    bool rename_group(int row, const std::string& name) {
        if (!row_is_group(row) || name.empty()) return false;
        const int ref = rows[static_cast<std::size_t>(row)].ref;
        if (ref < 0 || ref >= static_cast<int>(groups.size())) return false;
        groups[static_cast<std::size_t>(ref)].name = name;
        return true;
    }

    // Gruppe auflösen: der Ordner verschwindet, seine Kinder rücken eine Stufe
    // aus und bleiben an ihrer Stelle. Karten werden NIE gelöscht.
    bool dissolve_group(int row) {
        if (!row_is_group(row)) return false;
        const int tiefe = row_depth(row);
        const int block = map_tree_block_size(depth, row);
        const int ref = rows[static_cast<std::size_t>(row)].ref;
        rows.erase(rows.begin() + row);
        depth.erase(depth.begin() + row);
        for (int i = row; i < row + block - 1; ++i)
            depth[static_cast<std::size_t>(i)] = std::max(0, depth[static_cast<std::size_t>(i)] - 1);
        // Gruppenliste aufräumen und die Zeilenverweise nachziehen.
        if (ref >= 0 && ref < static_cast<int>(groups.size()))
            groups.erase(groups.begin() + ref);
        for (MapTreeRow& r : rows)
            if (r.group && r.ref > ref) --r.ref;
        (void)tiefe;
        sel.rows.clear();
        sel.anchor = -1;
        map_tree_normalize(depth);
        sync_cards();
        return true;
    }

    // ---- Icons -------------------------------------------------------------

    int icon_of(const std::string& card_id) const {
        for (const auto& paar : icons)
            if (paar.first == card_id) return paar.second;
        return -1;
    }

    // Wunsch-Icon einer Karte setzen. Ein ungültiges Icon (oder -1) entfernt
    // den Eintrag, dann rechnet der Baum wieder selbst.
    bool set_icon(int row, int icon) {
        const int card = card_of_row(row);
        if (card < 0 || card >= static_cast<int>(files.size())) return false;
        const std::string id = card_ids()[static_cast<std::size_t>(card)];
        const auto it = std::find_if(icons.begin(), icons.end(),
                                     [&id](const std::pair<std::string, int>& p) { return p.first == id; });
        if (!map_tree_icon_valid(icon)) {
            if (it == icons.end()) return false;
            icons.erase(it);
            return true;
        }
        if (it != icons.end()) {
            if (it->second == icon) return false;
            it->second = icon;
            return true;
        }
        icons.emplace_back(id, icon);
        return true;
    }

    // Icon einer Zeile für die Bildliste. `start_row` ist die Zeile der
    // Projekt-Startkarte (-1 = keine), `expanded` der Aufklappzustand.
    int row_icon(int row, int start_row, bool expanded) const {
        if (row < 0 || row >= static_cast<int>(rows.size())) return MapIconLeaf;
        const bool gruppe = rows[static_cast<std::size_t>(row)].group;
        const bool kinder = map_tree_has_children(depth, static_cast<std::size_t>(row));
        const int card = card_of_row(row);
        const int wunsch = card >= 0 && card < static_cast<int>(files.size())
                             ? icon_of(card_ids()[static_cast<std::size_t>(card)]) : -1;
        return map_tree_icon_for(row_depth(row), kinder, row == start_row, gruppe, expanded, wunsch);
    }

    // ---- Mehrfachauswahl ---------------------------------------------------

    void click(int row, bool ctrl, bool shift) {
        map_tree_select_click(sel, row, ctrl, shift, static_cast<int>(rows.size()));
    }

    std::vector<int> selection_roots() const { return map_tree_selection_roots(depth, sel); }
    std::vector<int> selection_covered() const { return map_tree_selection_covered(depth, sel); }

    // Karten, die eine Auswahl-Löschung treffen würde (in Baumreihenfolge).
    std::vector<int> selection_cards() const {
        std::vector<int> karten;
        for (int row : selection_covered()) {
            const int card = card_of_row(row);
            if (card >= 0) karten.push_back(card);
        }
        return karten;
    }

    // Zeilen löschen (Gruppen verschwinden, Karten werden vom Aufrufer auf
    // der Platte entfernt). Rückgabe sind die betroffenen Kartenindizes in
    // der ALTEN Dateiliste; danach zeigen files/names nur noch auf Überlebende.
    std::vector<int> delete_selection() {
        std::vector<int> karten = selection_cards();
        if (karten.empty() && selection_covered().empty()) return {};
        const std::vector<std::string> alte_files = files;
        std::vector<std::string> betroffene;
        for (int card : karten)
            if (card >= 0 && card < static_cast<int>(alte_files.size()))
                betroffene.push_back(alte_files[static_cast<std::size_t>(card)]);
        // Gruppen der betroffenen Zeilen einsammeln, bevor die Zeilen weg sind.
        std::vector<int> betroffene_gruppen;
        for (int row : selection_covered())
            if (row_is_group(row)) betroffene_gruppen.push_back(rows[static_cast<std::size_t>(row)].ref);
        map_tree_delete_selection(rows, depth, sel);
        // Dateien/Namen der gelöschten Karten entfernen.
        std::vector<std::string> neue_files;
        std::vector<std::string> neue_names;
        for (std::size_t i = 0; i < alte_files.size(); ++i) {
            if (std::find(betroffene.begin(), betroffene.end(), alte_files[i]) != betroffene.end()) continue;
            neue_files.push_back(alte_files[i]);
            neue_names.push_back(i < names.size() ? names[i] : std::string());
        }
        files = std::move(neue_files);
        names = std::move(neue_names);
        // Gruppenliste aufräumen, Zeilenverweise nachziehen.
        std::sort(betroffene_gruppen.begin(), betroffene_gruppen.end(), std::greater<int>());
        for (int ref : betroffene_gruppen) {
            if (ref < 0 || ref >= static_cast<int>(groups.size())) continue;
            groups.erase(groups.begin() + ref);
            for (MapTreeRow& r : rows)
                if (r.group && r.ref > ref) --r.ref;
        }
        // Kartenverweise auf die neue Dateiliste umbiegen.
        for (MapTreeRow& r : rows) {
            if (r.group) continue;
            r.ref = -1;   // wird gleich über die Baumreihenfolge neu gesetzt
        }
        int karte = 0;
        for (MapTreeRow& r : rows)
            if (!r.group) r.ref = karte++;
        map_tree_selection_clamp(sel, static_cast<int>(rows.size()));
        return karten;
    }

    // Auswahl unter eine Zielzeile hängen (Mehrfach-Drag). Die Kartenliste
    // folgt dem Baum; die Auswahl bleibt auf denselben Zeileninhalten.
    // `als_kind = false` setzt sie stattdessen als Geschwister hinter den
    // Ziel-Teilbaum (Einfügen, "Neue Karte als Unterkarte").
    bool move_selection(int ziel, bool als_kind = true) {
        const std::vector<MapTreeRow> vorher = rows;
        if (!map_tree_move_selection(rows, depth, sel, ziel, als_kind)) return false;
        map_tree_selection_remap(sel, vorher, rows);
        sync_cards();
        return true;
    }

    // Eine einzelne Karte hinter `ziel` einhängen - die Einzel-Geste für
    // Neue Karte/Einfügen, die keine Mehrfachauswahl braucht.
    bool move_card(int card, int ziel, bool als_kind) {
        const int row = row_of_card(card);
        if (row < 0) return false;
        MapTreeSelection eine;
        eine.rows = { row };
        const std::vector<MapTreeRow> vorher = rows;
        if (!map_tree_move_selection(rows, depth, eine, ziel, als_kind)) return false;
        map_tree_selection_remap(sel, vorher, rows);
        sync_cards();
        return true;
    }

    bool shift_selection(int delta) {
        return map_tree_shift_selection(depth, sel, delta);
    }

    // ---- Speichern ---------------------------------------------------------

    // Reihenfolge und Tiefen für system.json (map_order / map_tree).
    std::vector<std::string> order() const {
        std::vector<std::string> keys;
        keys.reserve(rows.size());
        const std::vector<std::string> karten = card_ids();
        const std::vector<std::string> gruppen = group_ids();
        for (const MapTreeRow& r : rows) keys.push_back(map_tree_row_key(r, karten, gruppen));
        return keys;
    }

    std::vector<std::pair<std::string, int>> depths() const {
        std::vector<std::pair<std::string, int>> paare;
        const std::vector<std::string> keys = order();
        for (std::size_t i = 0; i < keys.size() && i < depth.size(); ++i)
            paare.emplace_back(keys[i], depth[i]);
        return paare;
    }

    // Nur Karten-Icons speichern, deren Karte es noch gibt - gelöschte Karten
    // sollen keine Karteileichen in den Projektdaten hinterlassen.
    std::vector<std::pair<std::string, int>> live_icons() const {
        const std::vector<std::string> ids = card_ids();
        std::vector<std::pair<std::string, int>> live;
        for (const auto& paar : icons) {
            if (!map_tree_icon_valid(paar.second)) continue;
            if (std::find(ids.begin(), ids.end(), paar.first) == ids.end()) continue;
            live.push_back(paar);
        }
        return live;
    }
};

} // namespace rune::editor
