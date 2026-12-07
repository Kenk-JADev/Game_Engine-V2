// Portabel: Kartenmarker, Projektstart, Kartenbaum-Tiefen und verlustfreie
// RGSS-Scriptdokumente.
#include "editor/event_rules.h"
#include "editor/map_interaction.h"
#include "editor/map_props_form.h"
#include "editor/map_tree.h"
#include "editor/map_tree_document.h"
#include "editor/map_tree_icons.h"
#include "editor/map_tree_rows.h"
#include "editor/script_document.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok && std::getenv("GITHUB_ACTIONS"))
        std::printf("::error title=Editor-Arbeitsablauf::%s\n", name);
}

int main() {
    const JsonValue map = json_parse(R"({"events":[{"name":"Gespräch","x":1,"z":2,"commands":[{"cmd":"text"}]},{"x":4,"z":5,"visual":"schild","rot":1}],"npcs":[{"name":"NPC","x":-2,"z":3,"y":0.5}],"objects":[]})");
    const auto markers = map_markers(map);
    check("NPC und alle Events (auch ohne Grafik) erhalten Marker", markers.size() == 3);
    check("Marker behält Art, Index und Bodenversatz", markers[0].kind == MapMarkerKind::Npc && markers[0].index == 0 && markers[0].y == 0.5);
    check("Schild wird als Event mit Drehung erkannt", markers[2].kind == MapMarkerKind::Event && markers[2].sign && markers[2].rotation == 1);
    check("ungültiger Markerindex wird abgelehnt", !map_marker_item(map, MapMarkerKind::Event, 22));
    check("Nicht-Marker kann nicht als Event oder NPC aufgefasst werden", !map_marker_item(map, MapMarkerKind::None, 0));
    const auto first = map_marker_select(map, MapMarkerKind::Event, 0, 5);
    check("derselbe Event kann nach dem ersten Klick geöffnet werden", map_marker_same(first, map, MapMarkerKind::Event, 0, 5));
    check("andere Art oder anderes Event öffnet nicht", !map_marker_same(first, map, MapMarkerKind::Npc, 0, 5) && !map_marker_same(first, map, MapMarkerKind::Event, 1, 5));
    check("Kartenwechsel zwischen den Klicks öffnet nicht", !map_marker_same(first, map, MapMarkerKind::Event, 0, 6));
    JsonValue replaced = map;
    replaced.find("events")->arr[0].set("name", JsonValue::make_str("anderes Event"));
    check("ersetzter Eintrag am selben Index öffnet nicht", !map_marker_same(first, replaced, MapMarkerKind::Event, 0, 5));
    const auto invalid = json_parse(R"({"events":[{"x":"kaputt","z":1},{"x":1,"x":2,"z":3}],"npcs":[]})");
    check("ungültige und doppelte Koordinaten erzeugen keine erfundenen Marker", map_markers(invalid).empty());
    check("mehrdeutige Eventliste wird nicht gepickt", map_markers(json_parse(R"({"events":[{"x":1,"z":2}],"events":[]})")).empty());

    double x = 0, z = 0;
    check("Startposition rastet am Kartenraster ein", map_start_point(2.4, -3.6, 1, 20, 20, x, z) && x == 2 && z == -4);
    check("Rundung am Rand bleibt innerhalb der Karte", map_start_point(4.9, -4.9, 2, 10, 10, x, z) && x == 4 && z == -4);
    check("außerhalb der Karte kein Start", !map_start_point(5.1, 0, 1, 10, 10, x, z));
    check("NaN und ungültiges Raster werden verworfen", !map_start_point(NAN, 0, 1, 10, 10, x, z) && !map_start_point(0, 0, 0, 10, 10, x, z));
    JsonValue system;
    check("gültiges system.json lesbar", project_start_parse(R"({"name":"Welt","start":{"map":"alt","x":1,"z":2,"yaw":0.5,"extra":17},"switches":{"a":true}})", system));
    const auto start = project_start_prepare(system, "Karte_ä", -4, 7);
    check("Projektstart trägt neue Karte und Position", start.ok && start.changed && start.value.find("start")->find("map")->str == "Karte_ä" && start.value.find("start")->find("x")->number() == -4);
    check("Richtung und unbekannte Felder bleiben erhalten", start.value.find("start")->find("yaw")->number() == 0.5 && start.value.find("start")->find("extra")->number() == 17 && start.value.find("switches")->find("a")->b);
    check("Vorschau nur auf aktiv markierter Projekt-Startkarte", project_start_marker(start.value, "Karte_ä", x, z) && x == -4 && z == 7 && !project_start_marker(start.value, "alt", x, z));
    check("alte Starts werden nicht still als expliziter Projektstart markiert", !project_start_marker(system, "alt", x, z));
    check("Startbearbeitung lässt Original unverändert", system.find("start")->find("map")->str == "alt" && !system.find("start")->find("use_project_position"));
    check("doppelte Startfelder werden nicht überschrieben", !project_start_prepare(json_parse(R"({"start":{"x":1,"x":2}})"), "a", 0, 0).ok);
    check("beschädigter Start und ungültige Richtung bleiben erhalten", !project_start_prepare(json_parse(R"({"start":[]})"), "a", 0, 0).ok && !project_start_prepare(json_parse(R"({"start":{"yaw":"?"}})"), "a", 0, 0).ok);
    check("kaputtes JSON nicht als leeres System lesen", !project_start_parse("{", system));

    JsonValue document;
    const std::string original = R"({"custom":{"keep":1},"scripts":[{"name":"eins","code":"a\r\nb","extra":true},17]})";
    check("Skriptdatei wird vollständig geladen", script_document_parse(original, document) == ScriptDocumentStatus::Ok && script_document_list(document)->arr.size() == 2);
    check("doppelte Skriptliste wird abgelehnt", script_document_parse(R"({"scripts":[],"scripts":[]})", system) == ScriptDocumentStatus::InvalidScripts);
    check("ungültige Liste wird nicht durch eine leere ersetzt", script_document_parse(R"({"scripts":42})", system) == ScriptDocumentStatus::InvalidScripts);
    check("beschädigte Datei wird nicht als leere Liste gelesen", script_document_parse("{", system) == ScriptDocumentStatus::InvalidJson);
    check("historisches Arrayformat bleibt ein Array", script_document_parse(R"([{"name":"a","code":""}])", system) == ScriptDocumentStatus::Ok && system.is_arr());
    JsonValue* list = script_document_list(document);
    const ScriptForm before = script_form_read(list->arr[0]);
    ScriptForm form = before;
    form.name = "neu";
    form.code = "a\nb";
    const ScriptEdit renamed = script_form_prepare(list->arr[0], before, form);
    check("Namensänderung lässt vorhandene CRLF im Code unverändert", renamed.ok && renamed.changed && renamed.value.find("code")->str == "a\r\nb");
    check("unbekannte Scriptfelder bleiben erhalten", renamed.value.find("extra")->b);
    form.autoload = true;
    form.code = "a\r\nneu";
    const ScriptEdit edited = script_form_prepare(list->arr[0], before, form);
    check("RGSS-Startscript speichert Flag und LF-Code", edited.ok && edited.value.find("autoload")->b && edited.value.find("code")->str == "a\nneu");
    check("Original-Script bleibt bis zur Übernahme unverändert", list->arr[0].find("name")->str == "eins" && !list->arr[0].find("autoload"));
    form.name.clear();
    check("leerer neuer Name wird abgelehnt", !script_form_prepare(list->arr[0], before, form).ok);
    const JsonValue unnamed = json_parse(R"({"code":"puts 1"})");
    const ScriptForm unnamed_before = script_form_read(unnamed);
    ScriptForm unnamed_start = unnamed_before;
    unnamed_start.autoload = true;
    check("ein namenloses Script kann nicht als wirkungsloser Autostart aktiviert werden",
          !script_form_prepare(unnamed, unnamed_before, unnamed_start).ok);
    const JsonValue ambiguous = json_parse(R"({"name":"a","code":"a","code":"b"})");
    ScriptForm protected_before = script_form_read(ambiguous), protected_input = protected_before;
    protected_input.code = "neu";
    check("doppelte Codefelder sind geschützt", !protected_before.code_editable && !script_form_prepare(ambiguous, protected_before, protected_input).ok);
    check("Name eines anderen Scripts gilt als belegt", script_name_used(json_parse(R"({"scripts":[{"name":"a"},{"name":"b"}]})"), "b", 0));
    const auto tab = script_indent(L"a\r\nb\r\nc", 0, 6, false);
    check("Tab rückt markierte Zeilen ein, behält CRLF und die nächste Zeile", tab.changed && tab.begin == 0 && tab.end == 6 && tab.replacement == L"  a\r\n  b\r\n");
    const auto untab = script_indent(L"  a\n\tb\n", 0, 7, true);
    check("Shift+Tab rückt Leerzeichen und Tab aus", untab.changed && untab.replacement == L"a\nb\n");
    const auto caret = script_indent(L"  abc", 4, 4, true);
    check("einzelner Cursor bleibt beim Ausrücken sinnvoll positioniert", caret.changed && caret.replacement == L"abc" && caret.selection_begin == 2);
    check("Tab ohne Auswahl fügt zwei Leerzeichen ein", script_indent(L"abc", 1, 1, false).replacement == L"  ");
    const auto edge = script_indent(L"a\r\nb\r\nc", 0, 3, false);
    check("Auswahl bis Zeilenanfang rückt nur die vorherige Zeile ein", edge.end == 3 && edge.replacement == L"  a\r\n");
    const auto noindent = script_indent(L"abc\n", 1, 1, true);
    check("Ausrücken ohne Einzug ändert nichts", !noindent.changed);
    check("leere letzte Zeile ohne Auswahl bleibt beim Ausrücken unverändert", !script_indent(L"a\n", 2, 2, true).changed);

    // Z8: Kartenbaum-Hierarchie (Einrücktiefen je Karte, wie im XP-Baum).
    {
        std::vector<int> tiefen{2, 0, 0};
        map_tree_normalize(tiefen);
        check("Normalisierung setzt die erste Karte auf Stufe 0", tiefen[0] == 0);

        std::vector<int> sprung{0, 3};
        map_tree_normalize(sprung);
        check("keine Karte steht tiefer als eine Stufe unter ihrer Vorgängerin",
              sprung[0] == 0 && sprung[1] == 1);

        std::vector<int> negativ{-3, -1};
        map_tree_normalize(negativ);
        check("negative Tiefen werden zu 0", negativ[0] == 0 && negativ[1] == 0);

        std::vector<int> baum{0, 0, 0};
        check("Einrücken macht die Karte zum Kind der Karte darüber",
              map_tree_shift(baum, 1, 1) && baum[0] == 0 && baum[1] == 1 && baum[2] == 0);

        std::vector<int> erste{0, 0};
        check("die erste Karte kann nicht einrücken (kein Elternteil)",
              !map_tree_shift(erste, 0, 1) && erste[0] == 0);

        std::vector<int> oben{0, 0};
        check("Stufe 0 kann nicht weiter ausrücken",
              !map_tree_shift(oben, 1, -1) && oben[1] == 0);

        std::vector<int> teilbaum{0, 1, 2, 0};
        check("Ausrücken nimmt den Teilbaum mit",
              map_tree_shift(teilbaum, 1, -1) && teilbaum[0] == 0 && teilbaum[1] == 0 &&
              teilbaum[2] == 1 && teilbaum[3] == 0);

        std::vector<int> tief{0, 1, 2, 3, 4, 5, 6, 7, MAP_TREE_MAX_DEPTH};
        check("Einrücken endet an der maximalen Tiefe",
              map_tree_shift(tief, 8, 1) == false && tief[8] == MAP_TREE_MAX_DEPTH);

        check("Tiefe aus JSON: ganze Zahl wird übernommen, Grenzen geklemmt",
              map_tree_depth_from(3.0, true) == 3 && map_tree_depth_from(99.0, true) == MAP_TREE_MAX_DEPTH &&
              map_tree_depth_from(-2.0, true) == 0 && map_tree_depth_from(2.0, false) == 0);

        std::vector<int> unveraendert{0, 1, 0};
        map_tree_normalize(unveraendert);
        check("gültige Tiefen bleiben beim Normalisieren unverändert",
              unveraendert[0] == 0 && unveraendert[1] == 1 && unveraendert[2] == 0);

        // B3: Teilbaum verschieben (Drag&Drop-Umhängen).
        std::vector<int> ansEnde{0, 1, 2, 0, 0};
        check("Teilbaum ans Ende verschieben nimmt die Kinder mit",
              map_tree_move(ansEnde, 1, 3, 1) &&
              ansEnde == std::vector<int>{0, 0, 0, 1, 2});

        std::vector<int> umhaengen{0, 1, 2, 0, 0};
        check("Knoten wird Kind einer anderen Karte (neue Tiefe)",
              map_tree_move(umhaengen, 2, 3, 1) &&
              umhaengen == std::vector<int>{0, 1, 0, 1, 0});

        std::vector<int> noop{0, 1, 0};
        check("gleiche Position und Tiefe ist ein Noop",
              !map_tree_move(noop, 1, 1, 1) && noop == std::vector<int>{0, 1, 0});

        std::vector<int> ungueltig{0, 1, 0};
        check("ungültige Quellen/Ziele werden abgelehnt",
              !map_tree_move(ungueltig, -1, 0, 0) &&
              !map_tree_move(ungueltig, 3, 0, 0) &&
              !map_tree_move(ungueltig, 0, -1, 0) &&
              !map_tree_move(ungueltig, 0, 4, 0));

        std::vector<int> geklemmt{0, 1, 2, 0};
        check("Verschieben normalisiert und klemmt die Tiefe",
              map_tree_move(geklemmt, 1, 2, MAP_TREE_MAX_DEPTH + 5) &&
              geklemmt[0] == 0 && geklemmt[3] <= MAP_TREE_MAX_DEPTH);

        std::vector<int> wurzel{0, 1, 0};
        check("Wurzel mit Teilbaum hinter eine andere Karte ziehen",
              map_tree_move(wurzel, 0, 1, 0) &&
              wurzel == std::vector<int>{0, 0, 1});

        // B3: Blockgröße und generisches Umordnen (Dateiliste/Namen/Tiefen
        // müssen mit DEMSELBEN Block wandern, sonst laufen Namen und Tiefen
        // auseinander — der Kern des Drag&Drop-Bugfixes).
        std::vector<int> blockTiefen{0, 1, 2, 0, 0};
        check("Blockgröße umfasst den ganzen Teilbaum",
              map_tree_block_size(blockTiefen, 1) == 2 &&
              map_tree_block_size(blockTiefen, 0) == 3 &&
              map_tree_block_size(blockTiefen, 3) == 1 &&
              map_tree_block_size(blockTiefen, -1) == 0 &&
              map_tree_block_size(blockTiefen, 5) == 0);

        std::vector<std::string> namen{"A", "B", "C", "D", "E"};
        check("generisches Umordnen schneidet den Block aus und fügt ihn ein",
              map_tree_reorder(namen, 1, 2, 3) &&
              namen == std::vector<std::string>{"A", "D", "E", "B", "C"});
        std::vector<std::string> noopNamen{"A", "B", "C"};
        check("gleiche Position lässt die Reihenfolge unverändert",
              map_tree_reorder(noopNamen, 1, 1, 1) &&
              noopNamen == std::vector<std::string>{"A", "B", "C"});
        std::vector<std::string> badNamen{"A", "B"};
        check("ungültige Blöcke/Ziele werden abgelehnt",
              !map_tree_reorder(badNamen, 0, 0, 0) &&
              !map_tree_reorder(badNamen, 1, 2, 0) &&
              !map_tree_reorder(badNamen, 0, 1, 2) &&
              !map_tree_reorder(badNamen, -1, 1, 0));

        // Deckungsgleichheit: Tiefen per map_tree_move, Namen per
        // map_tree_reorder mit demselben von/block/nach -> jede Karte behält
        // ihre Tiefe. A0,B1,C2,D0,E0 ; C(2) wird Kind von E(4).
        std::vector<int> alignTiefen{0, 1, 2, 0, 0};
        std::vector<std::string> alignNamen{"A", "B", "C", "D", "E"};
        const int alignBlock = map_tree_block_size(alignTiefen, 2);
        check("Tiefen und Namen wandern mit demselben Block deckungsgleich",
              map_tree_move(alignTiefen, 2, 4, 1) &&
              map_tree_reorder(alignNamen, 2, alignBlock, 4) &&
              alignNamen == std::vector<std::string>{"A", "B", "D", "E", "C"} &&
              alignTiefen == std::vector<int>{0, 1, 0, 0, 1});

        // B3: gespeicherte Reihenfolge (map_order) -> Permutation in die
        // Dateiliste. Nur vorhandene IDs, jede höchstens einmal, Rest ans Ende.
        const std::vector<std::string> diskIds{"welt01", "welt02", "welt03"};
        check("gespeicherte Reihenfolge ordnet die Dateiliste um",
              map_tree_order_permutation(diskIds, {"welt03", "welt01", "welt02"}) ==
              std::vector<int>{2, 0, 1});
        check("unbekannte IDs werden ignoriert, fehlende ans Ende gehängt",
              map_tree_order_permutation(diskIds, {"welt02", "ghost"}) ==
              std::vector<int>{1, 0, 2});
        check("doppelte IDs in der Reihenfolge zählen nur einmal",
              map_tree_order_permutation(diskIds, {"welt03", "welt03", "welt01"}) ==
              std::vector<int>{2, 0, 1});
        check("leere Reihenfolge lässt die Dateilisten-Reihenfolge unverändert",
              map_tree_order_permutation(diskIds, {}) == std::vector<int>{0, 1, 2});
    }

    // B3: Kartenbaum-Zeilen, Gruppen (Ordner), Mehrfachauswahl und Icons.
    {
        std::printf("== Editor: Kartenbaum-Gruppen und Mehrfachauswahl (B3) ==\n");

        // Gruppen-IDs teilen sich map_order mit Karten-IDs; das Präfix hält
        // sie auch dann auseinander, wenn eine Karte zufällig "g1" heißt.
        check("Gruppen-Schlüssel tragen ein Präfix und lassen sich zurücklesen",
              map_group_key("g1") == "gruppe:g1" && map_group_is_key("gruppe:g1") &&
              map_group_id("gruppe:g1") == "g1" && !map_group_is_key("g1") &&
              !map_group_is_key("gruppe:") && map_group_id("welt01").empty());
        check("freie Gruppen-ID nimmt die erste Lücke",
              map_group_free_id({}) == "g1" && map_group_free_id({"g1", "g2"}) == "g3" &&
              map_group_free_id({"g2"}) == "g1");

        // Zeilen aus gespeicherter Reihenfolge: Gruppen und Karten gemischt,
        // unbekannte Schlüssel weg, neue Karten hinten.
        const std::vector<std::string> karten{"welt01", "welt02", "welt03"};
        const std::vector<std::string> gruppen{"g1", "g2"};
        const auto zeilen = map_tree_rows_from_order(karten, gruppen,
                                                    {"gruppe:g1", "welt02", "gruppe:g2", "ghost"});
        check("Reihenfolge mischt Gruppen und Karten wie gespeichert",
              zeilen.size() == 5 && zeilen[0].group && zeilen[0].ref == 0 &&
              !zeilen[1].group && zeilen[1].ref == 1 && zeilen[2].group && zeilen[2].ref == 1);
        check("neue Karten und Gruppen hängen hinten an, Unbekanntes fällt weg",
              !zeilen[3].group && zeilen[3].ref == 0 && !zeilen[4].group && zeilen[4].ref == 2);
        check("Zeilenschlüssel und Rückweg stimmen überein",
              map_tree_row_key(zeilen[0], karten, gruppen) == "gruppe:g1" &&
              map_tree_row_key(zeilen[1], karten, gruppen) == "welt02" &&
              map_tree_row_of_key(zeilen, karten, gruppen, "welt03") == 4 &&
              map_tree_row_of_key(zeilen, karten, gruppen, "fehlt") == -1);
        check("Kartenreihenfolge für Dateiliste/Namen lässt Gruppen heraus",
              map_tree_card_order(zeilen) == std::vector<int>{1, 0, 2});
        check("leere Reihenfolge behält Dateilisten-Reihenfolge, Gruppen danach",
              map_tree_card_order(map_tree_rows_from_order(karten, gruppen, {})) ==
              std::vector<int>{0, 1, 2});

        // Auswahl: Klick ersetzt, Strg schaltet um, Shift nimmt den Bereich.
        MapTreeSelection sel;
        map_tree_select_click(sel, 2, false, false, 6);
        check("einfacher Klick ersetzt die Auswahl und setzt den Anker",
              sel.rows == std::vector<int>{2} && sel.anchor == 2);
        map_tree_select_click(sel, 4, true, false, 6);
        check("Strg-Klick ergänzt eine Zeile", sel.rows == std::vector<int>{2, 4});
        map_tree_select_click(sel, 2, true, false, 6);
        check("Strg-Klick auf eine gewählte Zeile nimmt sie heraus",
              sel.rows == std::vector<int>{4});
        map_tree_select_click(sel, 1, false, false, 6);
        map_tree_select_click(sel, 3, false, true, 6);
        check("Shift-Klick nimmt den Bereich ab dem Anker",
              sel.rows == std::vector<int>{1, 2, 3} && sel.anchor == 1);
        map_tree_select_click(sel, 0, false, true, 6);
        check("Shift rückwärts nimmt denselben Bereich, Anker bleibt",
              sel.rows == std::vector<int>{0, 1} && sel.anchor == 1);
        map_tree_select_click(sel, 99, false, false, 6);
        check("Klick ins Leere leert die Auswahl", sel.empty() && sel.anchor == -1);
        sel.rows = {0, 5, 9};
        sel.anchor = 9;
        map_tree_selection_clamp(sel, 6);
        check("Auswahl übersteht keinen Neu-Aufbau mit weniger Zeilen",
              sel.rows == std::vector<int>{0, 5} && sel.anchor == -1);

        // Wurzeln: ein mitgewähltes Kind zählt nicht doppelt.
        //   0:A0  1:B1  2:C2  3:D2  4:E0  5:F0   (C und D sind Kinder von B)
        const std::vector<int> tiefen{0, 1, 2, 2, 0, 0};
        MapTreeSelection teil;
        teil.rows = {1, 2, 3, 5};
        check("nur die oberste gewählte Zeile eines Teilbaums zählt",
              map_tree_selection_roots(tiefen, teil) == std::vector<int>{1, 5});
        check("die betroffene Menge enthält die Teilbäume vollständig",
              map_tree_selection_covered(tiefen, teil) == std::vector<int>{1, 2, 3, 5});
        check("Teilbaum-Erkennung nimmt Kinder, nicht die Wurzel selbst",
              map_tree_in_subtree(tiefen, 1, 2) && map_tree_in_subtree(tiefen, 1, 3) &&
              !map_tree_in_subtree(tiefen, 1, 1) && !map_tree_in_subtree(tiefen, 1, 4) &&
              !map_tree_in_subtree(tiefen, 4, 1));

        // Mehrfach Löschen: Teilbäume verschwinden ganz, Rest bleibt geordnet.
        {
            std::vector<std::string> namen{"A", "B", "C", "D", "E", "F"};
            std::vector<int> tiefe = tiefen;
            MapTreeSelection loeschen;
            loeschen.rows = {1, 2, 5};   // B mit Kindern, C doppelt, F
            const int weg = map_tree_delete_selection(namen, tiefe, loeschen);
            check("Mehrfach-Löschen entfernt Teilbäume ohne Doppelzählung",
                  weg == 4 && namen == std::vector<std::string>{"A", "E"} &&
                  tiefe == std::vector<int>{0, 0} && loeschen.empty());
        }
        {
            std::vector<std::string> namen{"A", "B"};
            std::vector<int> tiefe{0, 1};
            MapTreeSelection leer;
            check("leere Auswahl löscht nichts", map_tree_delete_selection(namen, tiefe, leer) == 0 &&
                  namen.size() == 2);
            MapTreeSelection schief;
            schief.rows = {0};
            std::vector<int> zu_kurz{0};
            check("ungleich lange Listen werden abgelehnt",
                  map_tree_delete_selection(namen, zu_kurz, schief) == 0 && namen.size() == 2);
        }
        {
            // Eine verwaiste Tiefe nach dem Löschen wird normalisiert.
            std::vector<std::string> namen{"A", "B", "C", "D"};
            std::vector<int> tiefe{0, 1, 2, 0};
            MapTreeSelection mitte;
            mitte.rows = {1};
            check("Löschen normalisiert die Tiefen der Nachbarn",
                  map_tree_delete_selection(namen, tiefe, mitte) == 2 &&
                  namen == std::vector<std::string>{"A", "D"} && tiefe == std::vector<int>{0, 0});
        }

        // Mehrfach Verschieben: alle Wurzeln werden Geschwister unter dem Ziel.
        {
            std::vector<std::string> namen{"A", "B", "C", "D", "E", "F"};
            std::vector<int> tiefe{0, 1, 2, 2, 0, 0};
            MapTreeSelection wurf;
            wurf.rows = {1, 5};   // B(1) mit Kindern und F(0)
            const bool ok = map_tree_move_selection(namen, tiefe, wurf, 4);   // unter E
            check("Mehrfach-Drag hängt alle Wurzeln als Geschwister unter das Ziel",
                  ok && namen == std::vector<std::string>{"A", "E", "B", "C", "D", "F"} &&
                  tiefe == std::vector<int>{0, 0, 1, 2, 2, 1});
        }
        {
            std::vector<std::string> namen{"A", "B", "C"};
            std::vector<int> tiefe{0, 0, 0};
            MapTreeSelection selbst;
            selbst.rows = {0, 1};
            check("Ziel innerhalb der Auswahl wird abgelehnt",
                  !map_tree_move_selection(namen, tiefe, selbst, 1) &&
                  namen == std::vector<std::string>{"A", "B", "C"});
            MapTreeSelection leer;
            check("leere Auswahl verschiebt nichts",
                  !map_tree_move_selection(namen, tiefe, leer, 2));
            check("ungültiges Ziel wird abgelehnt",
                  !map_tree_move_selection(namen, tiefe, selbst, 3));
        }
        {
            // Ziel < 0: auf oberster Ebene ans Ende.
            std::vector<std::string> namen{"A", "B", "C", "D"};
            std::vector<int> tiefe{0, 1, 0, 0};
            MapTreeSelection nach_hinten;
            nach_hinten.rows = {0};
            check("Wurf ohne Ziel hängt den Teilbaum auf Ebene 0 ans Ende",
                  map_tree_move_selection(namen, tiefe, nach_hinten, -1) &&
                  namen == std::vector<std::string>{"C", "D", "A", "B"} &&
                  tiefe == std::vector<int>{0, 0, 0, 1});
        }
        {
            // Die Auswahl folgt ihren Zeilen, nicht ihren alten Indizes.
            std::vector<std::string> vorher{"A", "B", "C", "D"};
            std::vector<std::string> nachher{"C", "D", "A", "B"};
            MapTreeSelection folgt;
            folgt.rows = {0, 2};   // A und C
            map_tree_selection_remap(folgt, vorher, nachher);
            check("Auswahl folgt den Zeilen nach dem Verschieben",
                  folgt.rows == std::vector<int>{0, 2});
            std::vector<std::string> weniger{"C", "A"};
            map_tree_selection_remap(folgt, nachher, weniger);
            check("verschwundene Zeilen fallen aus der Auswahl",
                  folgt.rows == std::vector<int>{0, 1});
        }

        // Ein-/Ausrücken mehrerer Teilbäume.
        {
            std::vector<int> tiefe{0, 0, 0};
            MapTreeSelection zwei;
            zwei.rows = {1, 2};
            check("Mehrfach-Einrücken bewegt jeden gewählten Teilbaum",
                  map_tree_shift_selection(tiefe, zwei, 1) && tiefe == std::vector<int>{0, 1, 1});
            check("Mehrfach-Ausrücken nimmt alle zurück",
                  map_tree_shift_selection(tiefe, zwei, -1) && tiefe == std::vector<int>{0, 0, 0});
            MapTreeSelection erste;
            erste.rows = {0};
            check("die erste Zeile kann nicht einrücken",
                  !map_tree_shift_selection(tiefe, erste, 1) && tiefe == std::vector<int>{0, 0, 0});
            MapTreeSelection leer;
            check("leere Auswahl rückt nichts ein", !map_tree_shift_selection(tiefe, leer, 1));
        }
        {
            // Kind und Eltern gewählt: der Teilbaum wandert genau einmal.
            // A0 B1 C1 D2 E0 - C hat mit B ein Geschwister darüber und darf
            // einrücken; sein Kind D wandert einmal mit (nicht zweimal).
            std::vector<int> tiefe{0, 1, 1, 2, 0};
            MapTreeSelection familie;
            familie.rows = {2, 3};
            check("mitgewählte Kinder rücken nicht doppelt ein",
                  map_tree_shift_selection(tiefe, familie, 1) &&
                  tiefe == std::vector<int>{0, 1, 2, 3, 0});
            // Ohne Geschwister darüber gibt es kein Elternteil: die Bewegung
            // wird abgelehnt statt einen Knoten ohne Eltern zu erzeugen.
            std::vector<int> allein{0, 1, 2, 0};
            MapTreeSelection ohne_eltern;
            ohne_eltern.rows = {1};
            check("Einrücken ohne mögliches Elternteil bleibt wirkungslos",
                  !map_tree_shift_selection(allein, ohne_eltern, 1) &&
                  allein == std::vector<int>{0, 1, 2, 0});
        }

        // Icons: Ordner, Startkarte und frei gewähltes Karten-Icon.
        check("Ordner-Icon folgt dem Aufklappzustand",
              map_tree_icon_for(0, true, false, true, false, -1) == MapIconGroup &&
              map_tree_icon_for(0, true, false, true, true, -1) == MapIconGroupOpen);
        check("Startkarte behält ihr Stern-Icon auch mit Wunsch-Icon",
              map_tree_icon_for(0, false, true, false, false, MapIconTown) == MapIconStart);
        check("gewähltes Karten-Icon gewinnt gegen die Baumrechnung",
              map_tree_icon_for(0, false, false, false, false, MapIconDungeon) == MapIconDungeon &&
              map_tree_icon_for(0, true, false, false, false, MapIconWorld) == MapIconWorld);
        check("ohne gültigen Wunsch bleibt die bisherige Rechnung",
              map_tree_icon_for(0, true, false, false, false, -1) == MapIconBranch &&
              map_tree_icon_for(0, false, false, false, false, MapIconRoot) == MapIconLeaf &&
              map_tree_icon_for(0, false, false, false, false, MapIconGroup) == MapIconLeaf);
        check("nur Karten-Icons sind als Dauerzustand erlaubt",
              map_tree_icon_valid(MapIconLeaf) && map_tree_icon_valid(MapIconTown) &&
              !map_tree_icon_valid(MapIconStart) && !map_tree_icon_valid(MapIconGroup) &&
              !map_tree_icon_valid(MapIconRoot) && !map_tree_icon_valid(99));
        check("Icon-Auswahl bietet genau die erlaubten Karten-Icons",
              map_tree_icon_choices().size() == 5 &&
              map_tree_icon_choices().front() == MapIconLeaf &&
              map_tree_icon_choices().back() == MapIconWorld);
        check("alle Icons haben einen Platz in der Bildliste",
              MapIconCount == 9 && MapIconWorld == MapIconCount - 1);
    }

    // B3: das Kartenbaum-Dokument - zwei Sichten (Zeilen mit Gruppen,
    // Dateiliste ohne Gruppen) bleiben bei jeder Aktion deckungsgleich.
    {
        std::printf("== Editor: Kartenbaum-Dokument mit Gruppen (B3) ==\n");
        MapTreeDocument doc;
        doc.files = {"welt01.json", "welt02.json", "welt03.json"};
        doc.names = {"Dorf", "Wald", "Höhle"};
        doc.rebuild({"gruppe:g1", "welt02", "welt01", "welt03"}, {});
        check("ohne gespeicherte Gruppen entstehen nur Kartenzeilen",
              doc.rows.size() == 3 && doc.files == std::vector<std::string>{"welt02.json", "welt01.json", "welt03.json"} &&
              doc.names == std::vector<std::string>{"Wald", "Dorf", "Höhle"});

        doc.groups.push_back(MapTreeGroup{"g1", "Welt 1"});
        doc.rebuild({"gruppe:g1", "welt02", "welt01", "welt03"},
                    {{"gruppe:g1", 0}, {"welt02", 1}, {"welt01", 1}, {"welt03", 0}});
        check("gespeicherte Gruppe steht mit ihren Karten im Baum",
              doc.rows.size() == 4 && doc.row_is_group(0) && doc.row_name(0) == "Welt 1" &&
              doc.depth == std::vector<int>{0, 1, 1, 0});
        check("Dateiliste bleibt ohne Gruppen und in Baumreihenfolge",
              doc.files == std::vector<std::string>{"welt02.json", "welt01.json", "welt03.json"} &&
              doc.card_of_row(0) == -1 && doc.card_of_row(1) == 0 && doc.row_of_card(0) == 1);
        check("Zeilenschlüssel unterscheiden Gruppe und Karte",
              doc.row_key(0) == "gruppe:g1" && doc.row_key(1) == "welt02" &&
              doc.row_of_key("welt03") == 3);

        // Gruppe anlegen: hinter der Zielzeile, gleiche Tiefe, Karten bleiben.
        const int neu = doc.add_group("Welt 2", 3);
        check("neue Gruppe landet hinter dem Ziel mit gleicher Tiefe",
              neu == 4 && doc.row_is_group(4) && doc.row_name(4) == "Welt 2" &&
              doc.row_depth(4) == 0 && doc.files.size() == 3);
        check("Gruppe ohne Namen wird abgelehnt", doc.add_group("", 0) == -1);
        const int oben = doc.add_group("Ganz oben", -1);
        check("Gruppe ohne Ziel hängt auf Ebene 0 ans Ende",
              oben == 5 && doc.row_depth(5) == 0 && doc.groups.size() == 3);

        // Auswahl folgt der eingefügten Zeile.
        doc.sel.rows = {1, 3};
        doc.sel.anchor = 3;
        doc.add_group("Mitte", 1);
        check("eingefügte Gruppe verschiebt die Auswahl dahinter",
              doc.sel.rows == std::vector<int>{1, 4} && doc.sel.anchor == 4);

        // Umbenennen trifft nur Gruppen.
        check("Gruppe umbenennen wirkt auf den Ordnernamen",
              doc.rename_group(0, "Erste Welt") && doc.row_name(0) == "Erste Welt");
        check("Kartenzeilen lassen sich nicht als Gruppe umbenennen",
              !doc.rename_group(1, "X") && !doc.rename_group(-1, "X") &&
              !doc.rename_group(0, ""));

        // Icons: Wunsch-Icon je Karte, Startkarte behält den Stern.
        {
            MapTreeDocument ic;
            ic.files = {"welt01.json", "welt02.json"};
            ic.names = {"Dorf", "Höhle"};
            ic.rebuild({}, {});
            check("ohne Wunsch rechnet der Baum das Icon selbst",
                  ic.row_icon(0, -1, false) == MapIconLeaf &&
                  ic.row_icon(0, 0, false) == MapIconStart);
            check("Wunsch-Icon wird gespeichert und gezeichnet",
                  ic.set_icon(1, MapIconDungeon) && ic.icon_of("welt02") == MapIconDungeon &&
                  ic.row_icon(1, -1, false) == MapIconDungeon);
            check("Startkarte behält den Stern auch mit Wunsch-Icon",
                  ic.set_icon(0, MapIconTown) && ic.row_icon(0, 0, false) == MapIconStart);
            check("ungültiges Wunsch-Icon entfernt den Eintrag",
                  ic.set_icon(1, MapIconGroup) && ic.icon_of("welt02") == -1 &&
                  ic.row_icon(1, -1, false) == MapIconLeaf);
            check("Gruppenzeilen bekommen kein Karten-Icon",
                  !ic.set_icon(-1, MapIconTown));
            ic.set_icon(1, MapIconWorld);
            ic.icons.emplace_back("ghost", MapIconTown);
            check("nur lebende Karten-Icons werden gespeichert",
                  ic.live_icons().size() == 2 &&
                  ic.live_icons()[0].first == "welt01" && ic.live_icons()[1].first == "welt02");
        }

        // Mehrfach löschen: Gruppe + Karten, Dateiliste folgt.
        {
            MapTreeDocument del;
            del.files = {"a.json", "b.json", "c.json", "d.json"};
            del.names = {"A", "B", "C", "D"};
            del.groups.push_back(MapTreeGroup{"g1", "Ordner"});
            del.rebuild({"gruppe:g1", "a", "b", "c", "d"},
                        {{"gruppe:g1", 0}, {"a", 1}, {"b", 1}, {"c", 0}, {"d", 0}});
            del.sel.rows = {0, 4};   // Ordner mit A,B  und  D
            const std::vector<int> karten = del.selection_cards();
            check("Auswahl nennt die betroffenen Karten in Baumreihenfolge",
                  karten == std::vector<int>{0, 1, 3});
            const std::vector<int> weg = del.delete_selection();
            check("Mehrfach-Löschen entfernt Ordner und Karten, Rest bleibt",
                  weg == std::vector<int>{0, 1, 3} &&
                  del.files == std::vector<std::string>{"c.json"} &&
                  del.names == std::vector<std::string>{"C"} &&
                  del.rows.size() == 1 && del.groups.empty() && del.sel.empty());
            check("Kartenindex der Überlebenden zeigt auf die neue Dateiliste",
                  del.card_of_row(0) == 0 && del.row_name(0) == "C");
        }
        {
            // Ein Ordner nimmt beim Löschen seinen Inhalt mit (wie im
            // Dateimanager). Die Rückfrage nennt vorher jede betroffene Karte;
            // wer die Karten behalten will, löst die Gruppe auf.
            MapTreeDocument nur;
            nur.files = {"a.json"};
            nur.names = {"A"};
            nur.groups.push_back(MapTreeGroup{"g1", "Ordner"});
            nur.rebuild({"gruppe:g1", "a"}, {{"gruppe:g1", 0}, {"a", 1}});
            nur.sel.rows = {0};
            check("Ordner löschen nennt die Karten im Ordner vorab",
                  nur.selection_cards() == std::vector<int>{0});
            const std::vector<int> weg = nur.delete_selection();
            check("Ordner löschen entfernt Ordner und Inhalt",
                  weg == std::vector<int>{0} && nur.files.empty() &&
                  nur.rows.empty() && nur.groups.empty());
        }
        {
            // Ein LEERER Ordner löscht keine Karte.
            MapTreeDocument leerer_ordner;
            leerer_ordner.files = {"a.json"};
            leerer_ordner.names = {"A"};
            leerer_ordner.groups.push_back(MapTreeGroup{"g1", "Leer"});
            leerer_ordner.rebuild({"a", "gruppe:g1"}, {{"a", 0}, {"gruppe:g1", 0}});
            leerer_ordner.sel.rows = {1};
            check("leerer Ordner löschen lässt die Karten unangetastet",
                  leerer_ordner.delete_selection().empty() &&
                  leerer_ordner.files == std::vector<std::string>{"a.json"} &&
                  leerer_ordner.rows.size() == 1 && leerer_ordner.groups.empty());
        }
        {
            MapTreeDocument leer;
            leer.files = {"a.json"};
            leer.names = {"A"};
            leer.rebuild({}, {});
            check("leere Auswahl löscht nichts", leer.delete_selection().empty() && leer.files.size() == 1);
        }

        // Gruppe auflösen: Kinder rücken aus, keine Karte geht verloren.
        {
            MapTreeDocument auf;
            auf.files = {"a.json", "b.json"};
            auf.names = {"A", "B"};
            auf.groups.push_back(MapTreeGroup{"g1", "Ordner"});
            auf.rebuild({"gruppe:g1", "a", "b"}, {{"gruppe:g1", 0}, {"a", 1}, {"b", 2}});
            check("Gruppe auflösen rückt die Kinder eine Stufe aus",
                  auf.dissolve_group(0) && auf.groups.empty() && auf.rows.size() == 2 &&
                  auf.depth == std::vector<int>{0, 1} &&
                  auf.files == std::vector<std::string>{"a.json", "b.json"});
            check("Kartenzeilen lassen sich nicht auflösen", !auf.dissolve_group(0));
        }

        // Mehrfach-Drag im Dokument: Dateiliste und Auswahl folgen.
        {
            MapTreeDocument mv;
            mv.files = {"a.json", "b.json", "c.json"};
            mv.names = {"A", "B", "C"};
            mv.rebuild({}, {});
            mv.sel.rows = {0, 2};   // A und C unter B
            check("Mehrfach-Drag ordnet die Dateiliste um",
                  mv.move_selection(1) &&
                  mv.files == std::vector<std::string>{"b.json", "a.json", "c.json"} &&
                  mv.names == std::vector<std::string>{"B", "A", "C"} &&
                  mv.depth == std::vector<int>{0, 1, 1});
            check("Auswahl bleibt auf denselben Karten",
                  mv.sel.rows == std::vector<int>{1, 2} &&
                  mv.selection_cards() == std::vector<int>{1, 2});
            check("Ziel in der eigenen Auswahl wird abgelehnt", !mv.move_selection(1));
        }

        // Geschwister statt Kind: Einfügen und "Neue Karte" hängen hinter den
        // ganzen Ziel-Teilbaum auf gleicher Tiefe.
        {
            std::vector<std::string> namen{"A", "B", "C", "D"};
            std::vector<int> tiefe{0, 1, 1, 0};
            MapTreeSelection eine;
            eine.rows = {3};   // D hinter den Teilbaum von A (A,B,C)
            // D steht schon genau dort: ein echter Noop wird abgelehnt.
            check("Geschwister-Wurf am selben Platz ist ein Noop",
                  !map_tree_move_selection(namen, tiefe, eine, 0, false) &&
                  namen == std::vector<std::string>{"A", "B", "C", "D"} &&
                  tiefe == std::vector<int>{0, 1, 1, 0});
        }
        {
            std::vector<std::string> namen{"A", "B", "C", "D"};
            std::vector<int> tiefe{0, 1, 0, 0};
            MapTreeSelection eine;
            eine.rows = {3};   // D als Geschwister von A -> hinter A,B
            check("Geschwister-Wurf überspringt die Kinder des Ziels",
                  map_tree_move_selection(namen, tiefe, eine, 0, false) &&
                  namen == std::vector<std::string>{"A", "B", "D", "C"} &&
                  tiefe == std::vector<int>{0, 1, 0, 0});
            check("Kind-Wurf bleibt direkt hinter der Zielzeile",
                  [&] {
                      std::vector<std::string> n2{"A", "B", "C", "D"};
                      std::vector<int> t2{0, 1, 0, 0};
                      MapTreeSelection s2;
                      s2.rows = {3};
                      return map_tree_move_selection(n2, t2, s2, 0, true) &&
                             n2 == std::vector<std::string>{"A", "D", "B", "C"} &&
                             t2 == std::vector<int>{0, 1, 1, 0};
                  }());
        }
        {
            MapTreeDocument einf;
            einf.files = {"a.json", "b.json", "c.json"};
            einf.names = {"A", "B", "C"};
            einf.rebuild({}, {});
            check("einzelne Karte als Geschwister hinter ein Ziel setzen",
                  einf.move_card(2, 0, false) &&
                  einf.files == std::vector<std::string>{"a.json", "c.json", "b.json"} &&
                  einf.depth == std::vector<int>{0, 0, 0});
            check("unbekannte Karte wird abgelehnt", !einf.move_card(9, 0, true));
        }

        // Speichern: Reihenfolge, Tiefen und Icons für system.json.
        {
            MapTreeDocument save;
            save.files = {"a.json", "b.json"};
            save.names = {"A", "B"};
            save.groups.push_back(MapTreeGroup{"g1", "Ordner"});
            save.rebuild({"gruppe:g1", "a", "b"}, {{"gruppe:g1", 0}, {"a", 1}, {"b", 1}});
            save.set_icon(2, MapIconTown);
            check("Reihenfolge mischt Gruppen- und Karten-Schlüssel",
                  save.order() == std::vector<std::string>{"gruppe:g1", "a", "b"});
            const auto tiefen = save.depths();
            check("Tiefen werden mit demselben Schlüssel gespeichert",
                  tiefen.size() == 3 && tiefen[0].first == "gruppe:g1" && tiefen[0].second == 0 &&
                  tiefen[1].second == 1 && tiefen[2].second == 1);
            check("Rücklesen derselben Daten ergibt denselben Baum",
                  [&] {
                      MapTreeDocument zurueck;
                      zurueck.files = save.files;
                      zurueck.names = save.names;
                      zurueck.groups = save.groups;
                      zurueck.icons = save.live_icons();
                      zurueck.rebuild(save.order(), save.depths());
                      return zurueck.rows.size() == save.rows.size() &&
                             zurueck.depth == save.depth && zurueck.files == save.files &&
                             zurueck.row_icon(2, -1, false) == MapIconTown;
                  }());
        }
    }

    // Z8: gemeinsame Regeln für Editor-Issue-Scan und MapCheck.
    {
        check("if_self_switch wird wie if_switch/if_variable rekursiv geprüft",
              event_cmd_has_branches("if_switch") && event_cmd_has_branches("if_variable") &&
              event_cmd_has_branches("if_self_switch"));
        // B4: die übrigen Wenn-Typen (20d/20f/Etappe 48) gehören dazu.
        check("alle zehn Wenn-Typen werden rekursiv geprüft",
              event_cmd_has_branches("if_gold") && event_cmd_has_branches("if_item") &&
              event_cmd_has_branches("if_script") && event_cmd_has_branches("if_battle_result") &&
              event_cmd_has_branches("if_actor") && event_cmd_has_branches("if_button") &&
              event_cmd_has_branches("conditional_branch"));
        check("Kommandos ohne Zweige werden nicht rekursiv geprüft",
              !event_cmd_has_branches("text") && !event_cmd_has_branches("choices") &&
              !event_cmd_has_branches("loop") && !event_cmd_has_branches(""));
        check("nur self_switch-Kommandos tragen einen Buchstaben",
              event_cmd_uses_self_switch_letter("self_switch") &&
              event_cmd_uses_self_switch_letter("if_self_switch") &&
              !event_cmd_uses_self_switch_letter("if_switch"));
        check("Self-Switch-Buchstaben sind A-D (wie GameState)",
              event_self_switch_letter_ok("A") && event_self_switch_letter_ok("D") &&
              !event_self_switch_letter_ok("E") && !event_self_switch_letter_ok("") &&
              !event_self_switch_letter_ok("a"));
    }

    // Etappe 21: Kartenmusik (bgm/bgs) im F2-Dialog.
    {
        BlockedEdit leer;                       // Block-Zonen unveraendert
        JsonValue karte = json_parse(R"({"name":"dorf"})");
        MapPropsForm vorher, nachher;
        vorher.name = "dorf";
        nachher.name = "dorf";
        vorher.bgm_name = "";
        vorher.bgm_volume = "100";
        vorher.bgm_pitch = "100";
        vorher.bgs_name = "";
        vorher.bgs_volume = "100";
        vorher.bgs_pitch = "100";
        nachher = vorher;
        check("Kartenmusik: unveraendertes Formular schreibt nichts",
              map_props_check(karte, vorher, nachher).ok &&
                  !map_props_apply(karte, vorher, nachher, leer).changed);

        nachher.bgm_name = "bgm/dorf.ogg";
        nachher.bgm_volume = "80";
        nachher.bgm_pitch = "120";
        const MapPropsCheck musik_check = map_props_check(karte, vorher, nachher);
        check("Kartenmusik: gueltige Werte werden angenommen", musik_check.ok);
        MapPropsChanges musik = map_props_apply(karte, vorher, nachher, leer);
        const JsonValue* bgm = karte.find("bgm");
        check("Kartenmusik: bgm landet mit Name, Lautstaerke und Pitch in der Karte",
              musik.changed && musik.audio && bgm && bgm->is_obj() &&
                  bgm->find("name") && bgm->find("name")->str == "bgm/dorf.ogg" &&
                  bgm->find("volume") && bgm->find("volume")->number() == 80 &&
                  bgm->find("pitch") && bgm->find("pitch")->number() == 120);

        MapPropsForm kaputt = nachher;
        kaputt.bgm_volume = "101";
        check("Kartenmusik: Lautstaerke ueber 100 wird abgelehnt",
              !map_props_check(karte, vorher, kaputt).ok &&
                  map_props_check(karte, vorher, kaputt).field == "bgm");
        kaputt = nachher;
        kaputt.bgm_pitch = "20";
        check("Kartenmusik: Pitch unter 50 wird abgelehnt",
              !map_props_check(karte, vorher, kaputt).ok);
        kaputt = nachher;
        kaputt.bgs_name = "bgs/regen.ogg";
        kaputt.bgs_pitch = "151";
        check("Kartenmusik: Hintergrundklang wird genauso geprueft",
              !map_props_check(karte, vorher, kaputt).ok &&
                  map_props_check(karte, vorher, kaputt).field == "bgs");

        MapPropsForm weg = nachher;
        weg.bgm_name = "";
        MapPropsChanges entfernt = map_props_apply(karte, nachher, weg, leer);
        check("Kartenmusik: leerer Name entfernt den Karten-Eintrag",
              entfernt.changed && !karte.find("bgm"));

        JsonValue mit_zusatz = json_parse(
            R"({"name":"dorf","bgm":{"name":"bgm/alt.ogg","volume":40,"pitch":100,"fade":2}})");
        MapPropsForm alt_vorher, alt_nachher;
        alt_vorher.name = alt_nachher.name = "dorf";
        alt_vorher.bgm_name = alt_nachher.bgm_name = "bgm/alt.ogg";
        alt_vorher.bgm_volume = "40";
        alt_nachher.bgm_volume = "50";
        alt_vorher.bgm_pitch = alt_nachher.bgm_pitch = "100";
        MapPropsChanges geaendert = map_props_apply(mit_zusatz, alt_vorher, alt_nachher, leer);
        const JsonValue* alt = mit_zusatz.find("bgm");
        check("Kartenmusik: unbekannte Zusatzschluessel bleiben erhalten",
              geaendert.changed && alt && alt->find("fade") &&
                  alt->find("volume")->number() == 50);

        JsonValue kein_objekt = json_parse(R"({"name":"dorf","bgm":"kaputt"})");
        check("Kartenmusik: vorhandenes Nicht-Objekt wird nicht ueberschrieben",
              !map_props_check(kein_objekt, vorher, nachher).ok);
    }

    // B-Optik: der "look"-Block der Karte (game/engine/map_look.rb) hat kein
    // Formularfeld, darf aber beim Speichern aus F2 NICHT verschwinden. Die
    // Gegenprobe unten ist der eigentliche Punkt: fiele "look" heraus, wäre
    // das Bild solcher Karten nach jedem Editor-Speichern still wieder flach.
    {
        BlockedEdit leer;
        MapPropsForm vorher, nachher;
        vorher.name = nachher.name = "dorf";
        JsonValue karte = json_parse(
            R"({"name":"dorf","look":{"preset":"lebendig","bloom":0.8},"note":"x"})");
        check("Optik: unveraendertes F2-Formular laesst look stehen",
              !map_props_apply(karte, vorher, nachher, leer).changed &&
                  karte.find("look") && karte.find("look")->is_obj() &&
                  karte.find("look")->find("preset") &&
                  karte.find("look")->find("preset")->str == "lebendig" &&
                  karte.find("look")->find("bloom") &&
                  karte.find("look")->find("bloom")->number() == 0.8);

        // Gegenprobe: eine andere Änderung (Name) darf look ebenfalls nicht
        // anfassen - weder entfernen noch umschreiben.
        MapPropsForm umbenannt = nachher;
        umbenannt.name = "dorf-neu";
        MapPropsChanges namenswechsel = map_props_apply(karte, nachher, umbenannt, leer);
        const JsonValue* look = karte.find("look");
        check("Optik: Namensaenderung behaelt look unveraendert",
              namenswechsel.changed && namenswechsel.name && look && look->is_obj() &&
                  look->find("preset") && look->find("preset")->str == "lebendig" &&
                  look->find("bloom")->number() == 0.8);

        // Kaputte Handbearbeitung (look ist kein Objekt) bleibt als Zeichenkette
        // stehen - F2 schreibt kein Objekt darüber, MapCheck meldet sie.
        JsonValue kaputt = json_parse(R"({"name":"dorf","look":"an"})");
        map_props_apply(kaputt, vorher, nachher, leer);
        check("Optik: vorhandenes Nicht-Objekt wird nicht ueberschrieben",
              kaputt.find("look") && kaputt.find("look")->is_str());
    }

    std::printf("EDITOR-ARBEITSABLAUF: %d Prüfungen, %d Fehler\n", checks, failures);
    if (std::getenv("GITHUB_ACTIONS"))
        std::printf("::notice title=Editor-Arbeitsablauf::%d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
