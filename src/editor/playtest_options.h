#pragma once
// ============================================================================
//  B8: Playtest-Optionen (F4) — portabel, ohne Win32.
//
//  Bisher startete F4 immer die aktuelle Editor-Karte direkt im Spiel. Jetzt
//  lässt sich das Ziel ausdrücklich wählen:
//
//    * Karte: aktuelle Editor-Karte (Standard, wie bisher), Projekt-Startkarte
//      oder eine feste Karte.
//    * Startposition/Blickrichtung: leer = Start der Karte bzw. Projektstart.
//    * Titelbild zeigen: für den Weg über Scene_Title (Neues Spiel/Laden).
//    * Debug-Modus: zusätzliche Ausgaben und $DEBUG für eigene Skripte.
//    * Kampf testen: startet nach dem Kartenaufbau direkt eine Truppe.
//
//  Die Rechnung, Prüfung, Kommandozeile und Persistenz stehen hier, damit sie
//  kopflos geprüft sind (tools/playtest_options_test.cpp). Die Fenster liegen
//  in playtest_dialog_win.h, die Engine-Seite in game/engine/playtest.rb.
//
//  Wichtig für eigenen Code: ohne gesetzte Optionen bleibt das Kommando exakt
//  das bisherige (`--project X --map Y`). Es wird nichts zusätzlich angehängt,
//  damit bestehende Aufrufe und Tests unverändert weitergelten.
// ============================================================================

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "editor/json.h"

namespace rune::editor {

// Koordinaten-Obergrenze für eine Startposition. Großzügig, aber endlich —
// eine unendliche oder absurd große Zahl würde im Renderer zu NaN führen.
inline constexpr double PLAYTEST_MAX_COORD = 1000000.0;

enum class PlaytestMapChoice {
    CurrentMap = 0,   // aktuelle Editor-Karte (Standard, bisheriges F4)
    ProjectStart = 1, // Startkarte aus system.json
    Named = 2,        // ausdrücklich genannte Karte
};

struct PlaytestOptions {
    PlaytestMapChoice map_choice = PlaytestMapChoice::CurrentMap;
    std::string map;          // Karten-ID ohne .json (nur bei Named)

    bool use_position = false;
    double x = 0.0, z = 0.0;
    bool use_yaw = false;
    double yaw = 0.0;         // Grad, wird auf [0, 360) gebracht

    bool show_title = false;  // false = direkt ins Spiel (wie bisher)
    bool debug = false;
    bool battle_test = false;
    std::string troop;        // Truppen-ID oder Name (nur bei battle_test)

    // Ist überhaupt etwas gegenüber dem bisherigen F4 verstellt?
    bool changed() const {
        return map_choice != PlaytestMapChoice::CurrentMap || use_position || use_yaw ||
               show_title || debug || battle_test;
    }
};

inline bool playtest_coord_valid(double value) {
    return std::isfinite(value) && value >= -PLAYTEST_MAX_COORD && value <= PLAYTEST_MAX_COORD;
}

// Blickrichtung auf [0, 360) bringen. Unendlich/NaN ist kein Winkel.
inline bool playtest_yaw_normalize(double value, double& out) {
    if (!std::isfinite(value)) return false;
    double rest = std::fmod(value, 360.0);
    if (rest < 0.0) rest += 360.0;
    // fmod kann bei winzigen negativen Werten -0.0 liefern.
    out = rest == 0.0 ? 0.0 : rest;
    return true;
}

struct PlaytestCheck {
    bool ok = true;
    std::string error;
};

// Eingaben prüfen, bevor ein Prozess startet. Eine ungültige Angabe wird
// abgelehnt statt still ersetzt — der Nutzer soll sehen, was nicht stimmt.
inline PlaytestCheck playtest_options_check(const PlaytestOptions& options) {
    PlaytestCheck result;
    auto fail = [&result](const std::string& why) {
        result.ok = false;
        result.error = why;
        return result;
    };
    if (options.map_choice == PlaytestMapChoice::Named && options.map.empty())
        return fail("Für eine feste Karte muss eine Karten-ID gewählt sein.");
    if (options.use_position &&
        (!playtest_coord_valid(options.x) || !playtest_coord_valid(options.z)))
        return fail("Die Startposition muss endlich und innerhalb von ±1000000 liegen.");
    if (options.use_yaw) {
        double normalized = 0.0;
        if (!playtest_yaw_normalize(options.yaw, normalized))
            return fail("Die Blickrichtung muss eine endliche Zahl in Grad sein.");
    }
    if (options.battle_test && options.troop.empty())
        return fail("Für den Kampf-Test muss eine Truppe gewählt sein.");
    // Ein Kampf-Test braucht ein laufendes Spiel, nicht den Titel.
    if (options.battle_test && options.show_title)
        return fail("Kampf-Test und Titelbild schließen sich aus: der Kampf startet im Spiel.");
    return result;
}

// Karten-ID, die das Kommando bekommt. CurrentMap wird vom Aufrufer mit der
// aktuellen Editor-Karte gefüllt; ProjectStart bleibt leer (die Engine nimmt
// dann system.json).
inline std::string playtest_target_map(const PlaytestOptions& options,
                                       const std::string& current_map) {
    switch (options.map_choice) {
        case PlaytestMapChoice::ProjectStart: return std::string();
        case PlaytestMapChoice::Named: return options.map;
        case PlaytestMapChoice::CurrentMap: break;
    }
    return current_map;
}

// Zahl ohne überflüssige Nullen, damit die Kommandozeile lesbar bleibt und
// ein Roundtrip über die Optionen exakt dieselbe Zahl ergibt.
inline std::string playtest_number_text(double value) {
    if (!std::isfinite(value)) return "0";
    std::string out = std::to_string(value);
    // std::to_string liefert immer 6 Nachkommastellen.
    const std::size_t dot = out.find('.');
    if (dot == std::string::npos) return out;
    std::size_t last = out.size();
    while (last > dot + 1 && out[last - 1] == '0') --last;
    if (last == dot + 1) last = dot;   // auch den Punkt weg
    out.erase(last);
    return out == "-0" ? "0" : out;
}

// Kommandozeilen-Argumente (UTF-8, ohne Anführungszeichen — die Win32-Schicht
// setzt sie). Ohne Optionen exakt der bisherige Aufbau.
inline std::vector<std::string> playtest_arguments(const std::string& project,
                                                   const std::string& map,
                                                   const PlaytestOptions& options) {
    std::vector<std::string> args{ "--project", project };
    if (!map.empty()) {
        args.push_back("--map");
        args.push_back(map);
    }
    if (options.use_position) {
        args.push_back("--start-x");
        args.push_back(playtest_number_text(options.x));
        args.push_back("--start-z");
        args.push_back(playtest_number_text(options.z));
    }
    if (options.use_yaw) {
        double normalized = 0.0;
        playtest_yaw_normalize(options.yaw, normalized);
        args.push_back("--start-yaw");
        args.push_back(playtest_number_text(normalized));
    }
    if (options.show_title) args.push_back("--title");
    if (options.debug) args.push_back("--debug");
    if (options.battle_test) {
        args.push_back("--battle");
        args.push_back(options.troop);
    }
    return args;
}

// Kurzbeschreibung für Statuszeile und Playtest-Fenster. Sie nennt nur, was
// wirklich vom Standard abweicht — sonst "Standard".
inline std::string playtest_options_summary(const PlaytestOptions& options,
                                            const std::string& current_map) {
    if (!options.changed()) return "Standard";
    std::string out;
    auto add = [&out](const std::string& part) {
        if (!out.empty()) out += ", ";
        out += part;
    };
    switch (options.map_choice) {
        case PlaytestMapChoice::ProjectStart: add("Projekt-Startkarte"); break;
        case PlaytestMapChoice::Named: add("Karte " + options.map); break;
        case PlaytestMapChoice::CurrentMap:
            if (!current_map.empty()) add("Karte " + current_map);
            break;
    }
    if (options.use_position)
        add("Position " + playtest_number_text(options.x) + " / " + playtest_number_text(options.z));
    if (options.use_yaw) {
        double normalized = 0.0;
        playtest_yaw_normalize(options.yaw, normalized);
        add("Blick " + playtest_number_text(normalized) + "°");
    }
    if (options.show_title) add("mit Titelbild");
    if (options.debug) add("Debug");
    if (options.battle_test) add("Kampf-Test " + options.troop);
    return out.empty() ? "Standard" : out;
}

// ---- Persistenz (editor_settings.json → "playtest") ------------------------

inline JsonValue playtest_options_to_json(const PlaytestOptions& options) {
    JsonValue value = JsonValue::make_obj();
    value.set("map_choice", JsonValue::make_num(static_cast<int>(options.map_choice), true));
    if (!options.map.empty()) value.set("map", JsonValue::make_str(options.map));
    value.set("use_position", JsonValue::make_bool(options.use_position));
    if (options.use_position) {
        value.set("x", JsonValue::make_num(options.x, false));
        value.set("z", JsonValue::make_num(options.z, false));
    }
    value.set("use_yaw", JsonValue::make_bool(options.use_yaw));
    if (options.use_yaw) {
        double normalized = 0.0;
        playtest_yaw_normalize(options.yaw, normalized);
        value.set("yaw", JsonValue::make_num(normalized, false));
    }
    value.set("show_title", JsonValue::make_bool(options.show_title));
    value.set("debug", JsonValue::make_bool(options.debug));
    value.set("battle_test", JsonValue::make_bool(options.battle_test));
    if (!options.troop.empty()) value.set("troop", JsonValue::make_str(options.troop));
    return value;
}

// Laden ist nachsichtig: fehlende oder unbrauchbare Angaben ergeben die
// Vorgabe, nie einen ungültigen Zustand. Ein gespeicherter Kampf-Test ohne
// Truppe wird abgeschaltet statt einen Fehler beim Start zu erzeugen.
inline PlaytestOptions playtest_options_from_json(const JsonValue* value) {
    PlaytestOptions options;
    if (!value || !value->is_obj()) return options;
    const JsonValue* choice = value->find("map_choice");
    if (choice && choice->is_num() && std::isfinite(choice->number())) {
        const int numeric = static_cast<int>(choice->number());
        if (numeric >= 0 && numeric <= 2) options.map_choice = static_cast<PlaytestMapChoice>(numeric);
    }
    const JsonValue* map = value->find("map");
    if (map && map->is_str()) options.map = map->str;
    if (options.map_choice == PlaytestMapChoice::Named && options.map.empty())
        options.map_choice = PlaytestMapChoice::CurrentMap;

    const JsonValue* use_position = value->find("use_position");
    const JsonValue* x = value->find("x");
    const JsonValue* z = value->find("z");
    if (use_position && use_position->type == JsonValue::Type::Bool && use_position->b &&
        x && x->is_num() && z && z->is_num() &&
        playtest_coord_valid(x->number()) && playtest_coord_valid(z->number())) {
        options.use_position = true;
        options.x = x->number();
        options.z = z->number();
    }
    const JsonValue* use_yaw = value->find("use_yaw");
    const JsonValue* yaw = value->find("yaw");
    double normalized = 0.0;
    if (use_yaw && use_yaw->type == JsonValue::Type::Bool && use_yaw->b &&
        yaw && yaw->is_num() && playtest_yaw_normalize(yaw->number(), normalized)) {
        options.use_yaw = true;
        options.yaw = normalized;
    }
    const JsonValue* title = value->find("show_title");
    if (title && title->type == JsonValue::Type::Bool) options.show_title = title->b;
    const JsonValue* debug = value->find("debug");
    if (debug && debug->type == JsonValue::Type::Bool) options.debug = debug->b;
    const JsonValue* battle = value->find("battle_test");
    const JsonValue* troop = value->find("troop");
    if (troop && troop->is_str()) options.troop = troop->str;
    if (battle && battle->type == JsonValue::Type::Bool && battle->b && !options.troop.empty())
        options.battle_test = true;
    // Gespeicherte Kombination Titel+Kampf ist ungültig: der Kampf gewinnt,
    // das Titelbild wird verworfen (sonst käme der Kampf nie zustande).
    if (options.battle_test) options.show_title = false;
    return options;
}

} // namespace rune::editor
