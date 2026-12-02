// ============================================================================
//  B8: Playtest-Optionen — Karte, Startposition, Titel, Debug, Kampf-Test.
//
//  Portabel (kein Win32): CI prüft damit Prüfung, Kommandozeile, Kurztext und
//  Persistenz, bevor ein Prozess gestartet wird.
//
//     g++ -std=c++20 -Isrc src/editor/json.cpp tools/playtest_options_test.cpp
//         -o playtest_options_test
// ============================================================================

#include "editor/playtest_options.h"
#include "editor/playtest_layout.h"
#include "editor/editor_settings.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok && std::getenv("GITHUB_ACTIONS"))
        std::printf("::error title=Playtest-Optionen::%s\n", name);
}

static std::string joined(const std::vector<std::string>& args) {
    std::string out;
    for (const std::string& a : args) {
        if (!out.empty()) out += ' ';
        out += a;
    }
    return out;
}

int main() {
    std::printf("== B8: Vorgaben und Kartenwahl ==\n");
    const PlaytestOptions standard;
    check("ohne Einstellungen bleibt F4 beim bisherigen Verhalten",
          standard.map_choice == PlaytestMapChoice::CurrentMap && !standard.changed() &&
          !standard.use_position && !standard.use_yaw && !standard.show_title &&
          !standard.debug && !standard.battle_test);
    check("Standard-Kommando ist exakt das bisherige",
          joined(playtest_arguments("dorf", "welt01", standard)) == "--project dorf --map welt01" &&
          joined(playtest_arguments("dorf", "", standard)) == "--project dorf");
    check("CurrentMap nimmt die aktuelle Editor-Karte",
          playtest_target_map(standard, "welt03") == "welt03");
    PlaytestOptions projektstart;
    projektstart.map_choice = PlaytestMapChoice::ProjectStart;
    check("Projekt-Startkarte lässt die Karten-ID leer",
          playtest_target_map(projektstart, "welt03").empty() &&
          joined(playtest_arguments("dorf", playtest_target_map(projektstart, "welt03"),
                                    projektstart)) == "--project dorf");
    PlaytestOptions fest;
    fest.map_choice = PlaytestMapChoice::Named;
    fest.map = "hoehle02";
    check("eine feste Karte schlägt die Editor-Auswahl",
          playtest_target_map(fest, "welt03") == "hoehle02" &&
          joined(playtest_arguments("dorf", playtest_target_map(fest, "welt03"), fest)) ==
              "--project dorf --map hoehle02");
    check("jede Abweichung zählt als geändert",
          projektstart.changed() && fest.changed());

    std::printf("== B8: Eingabeprüfung ==\n");
    check("Standard und sinnvolle Optionen sind gültig",
          playtest_options_check(standard).ok && playtest_options_check(fest).ok);
    PlaytestOptions ohne_karte;
    ohne_karte.map_choice = PlaytestMapChoice::Named;
    check("feste Karte ohne ID wird abgelehnt",
          !playtest_options_check(ohne_karte).ok && !playtest_options_check(ohne_karte).error.empty());
    PlaytestOptions position;
    position.use_position = true;
    position.x = 12.5;
    position.z = -8.0;
    check("gültige Startposition wird angenommen", playtest_options_check(position).ok);
    position.x = INFINITY;
    check("unendliche Position wird abgelehnt", !playtest_options_check(position).ok);
    position.x = 1e9;
    check("zu große Position wird abgelehnt", !playtest_options_check(position).ok);
    position.x = PLAYTEST_MAX_COORD;
    position.z = -PLAYTEST_MAX_COORD;
    check("die Grenzwerte selbst sind noch gültig", playtest_options_check(position).ok);
    PlaytestOptions winkel;
    winkel.use_yaw = true;
    winkel.yaw = NAN;
    check("unbrauchbare Blickrichtung wird abgelehnt", !playtest_options_check(winkel).ok);
    winkel.yaw = 720.0 + 90.0;
    check("mehrere Umdrehungen sind gültig", playtest_options_check(winkel).ok);
    PlaytestOptions kampf;
    kampf.battle_test = true;
    check("Kampf-Test ohne Truppe wird abgelehnt", !playtest_options_check(kampf).ok);
    kampf.troop = "1";
    check("Kampf-Test mit Truppe ist gültig", playtest_options_check(kampf).ok);
    kampf.show_title = true;
    check("Kampf-Test und Titelbild schließen sich aus", !playtest_options_check(kampf).ok);

    std::printf("== B8: Zahlen und Blickrichtung ==\n");
    check("Winkel werden auf [0, 360) gebracht",
          [&] {
              double out = -1.0;
              return playtest_yaw_normalize(0.0, out) && out == 0.0 &&
                     playtest_yaw_normalize(360.0, out) && out == 0.0 &&
                     playtest_yaw_normalize(-90.0, out) && out == 270.0 &&
                     playtest_yaw_normalize(450.0, out) && out == 90.0 &&
                     !playtest_yaw_normalize(INFINITY, out);
          }());
    check("Zahlen verlieren nur überflüssige Nullen",
          playtest_number_text(12.5) == "12.5" && playtest_number_text(-8.0) == "-8" &&
          playtest_number_text(0.0) == "0" && playtest_number_text(0.25) == "0.25" &&
          playtest_number_text(-0.0) == "0" && playtest_number_text(INFINITY) == "0");

    std::printf("== B8: Kommandozeile ==\n");
    check("Startposition erzeugt zwei Argumente",
          [&] {
              PlaytestOptions o;
              o.use_position = true;
              o.x = 1.5;
              o.z = -2.0;
              return joined(playtest_arguments("dorf", "welt01", o)) ==
                     "--project dorf --map welt01 --start-x 1.5 --start-z -2";
          }());
    check("Blickrichtung wird normalisiert übergeben",
          [&] {
              PlaytestOptions o;
              o.use_yaw = true;
              o.yaw = -90.0;
              return joined(playtest_arguments("dorf", "", o)) == "--project dorf --start-yaw 270";
          }());
    check("Titel, Debug und Kampf haben eigene Schalter",
          [&] {
              PlaytestOptions o;
              o.show_title = true;
              o.debug = true;
              const std::string mit_titel = joined(playtest_arguments("dorf", "welt01", o));
              o.show_title = false;
              o.battle_test = true;
              o.troop = "Slimes";
              const std::string mit_kampf = joined(playtest_arguments("dorf", "welt01", o));
              return mit_titel == "--project dorf --map welt01 --title --debug" &&
                     mit_kampf == "--project dorf --map welt01 --debug --battle Slimes";
          }());
    check("Reihenfolge bleibt stabil (Projekt, Karte, Position, Blick, Schalter)",
          [&] {
              PlaytestOptions o;
              o.use_position = true;
              o.x = 0.0;
              o.z = 0.0;
              o.use_yaw = true;
              o.yaw = 90.0;
              o.debug = true;
              o.battle_test = true;
              o.troop = "1";
              return joined(playtest_arguments("dorf", "welt01", o)) ==
                     "--project dorf --map welt01 --start-x 0 --start-z 0 --start-yaw 90 "
                     "--debug --battle 1";
          }());
    check("Leerzeichen und Unicode in Namen bleiben unangetastet",
          [&] {
              PlaytestOptions o;
              o.battle_test = true;
              o.troop = "Böse Wölfe";
              const auto args = playtest_arguments("Mein Dorf", "höhle 01", o);
              return args[1] == "Mein Dorf" && args[3] == "höhle 01" && args.back() == "Böse Wölfe";
          }());

    std::printf("== B8: Kurztext ==\n");
    check("Standard wird als Standard benannt",
          playtest_options_summary(standard, "welt01") == "Standard");
    check("Kartenwahl erscheint im Kurztext",
          playtest_options_summary(projektstart, "welt01") == "Projekt-Startkarte" &&
          playtest_options_summary(fest, "welt01") == "Karte hoehle02");
    check("Position, Blick und Schalter werden genannt",
          [&] {
              PlaytestOptions o;
              o.use_position = true;
              o.x = 1.5;
              o.z = -2.0;
              o.use_yaw = true;
              o.yaw = 90.0;
              o.debug = true;
              return playtest_options_summary(o, "") == "Position 1.5 / -2, Blick 90°, Debug";
          }());
    check("Kampf-Test nennt die Truppe",
          [&] {
              PlaytestOptions o;
              o.battle_test = true;
              o.troop = "1";
              return playtest_options_summary(o, "") == "Kampf-Test 1";
          }());

    std::printf("== B8: Persistenz ==\n");
    check("Roundtrip über JSON erhält alle Optionen",
          [&] {
              PlaytestOptions o;
              o.map_choice = PlaytestMapChoice::Named;
              o.map = "hoehle02";
              o.use_position = true;
              o.x = 12.5;
              o.z = -8.25;
              o.use_yaw = true;
              o.yaw = 270.0;
              o.debug = true;
              o.battle_test = true;
              o.troop = "Slimes";
              const JsonValue saved = playtest_options_to_json(o);
              const PlaytestOptions back = playtest_options_from_json(&saved);
              return back.map_choice == o.map_choice && back.map == o.map &&
                     back.use_position && back.x == o.x && back.z == o.z &&
                     back.use_yaw && back.yaw == o.yaw && back.debug &&
                     back.battle_test && back.troop == o.troop && !back.show_title;
          }());
    check("Standard bleibt nach dem Roundtrip Standard",
          [&] {
              const JsonValue saved = playtest_options_to_json(standard);
              return !playtest_options_from_json(&saved).changed();
          }());
    check("fehlende Angaben ergeben die Vorgabe",
          [&] {
              const JsonValue leer = json_parse("{}");
              const PlaytestOptions back = playtest_options_from_json(&leer);
              return !back.changed() && playtest_options_from_json(nullptr).map_choice ==
                                            PlaytestMapChoice::CurrentMap;
          }());
    check("unbrauchbare gespeicherte Werte fallen auf die Vorgabe",
          [&] {
              const JsonValue kaputt = json_parse(
                  R"({"map_choice":9,"use_position":true,"x":"weit","z":3,)"
                  R"("use_yaw":true,"yaw":"links","battle_test":true,"troop":""})");
              const PlaytestOptions back = playtest_options_from_json(&kaputt);
              return back.map_choice == PlaytestMapChoice::CurrentMap && !back.use_position &&
                     !back.use_yaw && !back.battle_test && playtest_options_check(back).ok;
          }());
    check("gespeicherte feste Karte ohne ID wird zur Editor-Karte",
          [&] {
              const JsonValue ohne = json_parse(R"({"map_choice":2})");
              return playtest_options_from_json(&ohne).map_choice == PlaytestMapChoice::CurrentMap;
          }());
    check("gespeichertes Titel+Kampf wird zugunsten des Kampfs bereinigt",
          [&] {
              const JsonValue beide = json_parse(R"({"show_title":true,"battle_test":true,"troop":"1"})");
              const PlaytestOptions back = playtest_options_from_json(&beide);
              return back.battle_test && !back.show_title && playtest_options_check(back).ok;
          }());
    check("Position ohne Häkchen wird nicht still aktiviert",
          [&] {
              const JsonValue nur_zahlen = json_parse(R"({"x":5,"z":6})");
              return !playtest_options_from_json(&nur_zahlen).use_position;
          }());
    check("gespeicherte Winkel werden normalisiert",
          [&] {
              const JsonValue weit = json_parse(R"({"use_yaw":true,"yaw":-90})");
              const PlaytestOptions back = playtest_options_from_json(&weit);
              return back.use_yaw && back.yaw == 270.0;
          }());

    std::printf("== B8: Dialogfläche und Einstellungen ==\n");
    check("jede Control-Kante passt in die Dialogfläche",
          playtest_control_fits(104 + 332, 10 + 24) &&      // Karten-Combo
          playtest_control_fits(296 + 60, 44 + 24) &&       // Z-Feld
          playtest_control_fits(278 + 158, 78 + 20) &&      // Grad-Hinweis
          playtest_control_fits(12 + 424, 140 + 22) &&      // Debug-Häkchen
          playtest_control_fits(236 + 200, 166 + 24) &&     // Truppenfeld
          playtest_control_fits(54 + 382, 266 + 34) &&      // Kurzfassung
          playtest_control_fits(342 + 110, 330 + 28) &&     // Abbrechen
          playtest_control_fits(12 + 440, 366 + 18));       // Statuszeile
    check("außerhalb und negative Kanten werden abgelehnt",
          !playtest_control_fits(PLAYTEST_CLIENT_WIDTH + 1, 10) &&
          !playtest_control_fits(10, PLAYTEST_CLIENT_HEIGHT + 1) &&
          !playtest_control_fits(-1, 10) && !playtest_control_fits(10, -1));
    check("Standard hinterlässt keinen playtest-Schlüssel in den Einstellungen",
          [&] {
              const EditorSettings frisch;
              const JsonValue saved = editor_settings_to_json(frisch);
              return saved.find("playtest") == nullptr;
          }());
    check("Optionen überleben das Speichern und Laden der Einstellungen",
          [&] {
              EditorSettings einstellungen;
              einstellungen.playtest.map_choice = PlaytestMapChoice::Named;
              einstellungen.playtest.map = "hoehle02";
              einstellungen.playtest.use_position = true;
              einstellungen.playtest.x = 3.5;
              einstellungen.playtest.z = -1.25;
              einstellungen.playtest.debug = true;
              einstellungen.playtest.battle_test = true;
              einstellungen.playtest.troop = "Böse Wölfe";
              const EditorSettings back = editor_settings_parse(editor_settings_serialize(einstellungen));
              return back.playtest.map_choice == PlaytestMapChoice::Named &&
                     back.playtest.map == "hoehle02" && back.playtest.use_position &&
                     back.playtest.x == 3.5 && back.playtest.z == -1.25 &&
                     back.playtest.debug && back.playtest.battle_test &&
                     back.playtest.troop == "Böse Wölfe";
          }());
    check("eine alte Einstellungsdatei ohne playtest bleibt beim Standard",
          [&] {
              const EditorSettings back = editor_settings_parse(R"({"version":1,"last_project":"dorf"})");
              return !back.playtest.changed() && back.last_project == "dorf";
          }());
    check("kaputte playtest-Angaben in den Einstellungen ergeben den Standard",
          [&] {
              const EditorSettings back = editor_settings_parse(
                  R"({"playtest":{"map_choice":7,"use_position":true,"x":"weit"}})");
              return !back.playtest.use_position &&
                     back.playtest.map_choice == PlaytestMapChoice::CurrentMap &&
                     playtest_options_check(back.playtest).ok;
          }());
    check("unbekannte Schlüssel bleiben neben playtest erhalten",
          [&] {
              const EditorSettings back = editor_settings_parse(
                  R"({"playtest":{"debug":true},"mein_feld":"bleibt"})");
              const JsonValue saved = editor_settings_to_json(back);
              return back.playtest.debug && saved.find("mein_feld") &&
                     saved.find("mein_feld")->is_str() && saved.find("mein_feld")->str == "bleibt";
          }());

    std::printf("PLAYTEST-OPTIONEN: %d Prüfungen, %d Fehler\n", checks, failures);
    if (std::getenv("GITHUB_ACTIONS"))
        std::printf("::notice title=Playtest-Optionen::%d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
