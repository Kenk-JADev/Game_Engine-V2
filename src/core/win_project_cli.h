#pragma once
// Windows-Kommandozeile: Projekt- und Kartenname ohne Umweg über die
// CRT-Codepage lesen. Die Editor-CLI behält ihren bisherigen Projektparser.
#ifdef _WIN32
#include "core/win_component.h"
#include "core/win_path.h"
#include <shellapi.h>

#include <string>
#include <utility>

namespace rune::core::win_project_cli {

enum class ProjectArgument { Absent, Present, Invalid };

inline ProjectArgument parse_project(int argc, wchar_t* const* argv, std::string& project) {
    project.clear();
    bool found = false;
    for (int i = 1; i < argc; ++i) {
        if (std::wstring(argv[i]) != L"--project") continue;
        // Mehrdeutige oder nicht verlustfrei konvertierbare Angaben ablehnen.
        if (found || ++i >= argc || !win_path::to_utf8(argv[i], project)) {
            project.clear();
            return ProjectArgument::Invalid;
        }
        found = true;
    }
    return found ? ProjectArgument::Present : ProjectArgument::Absent;
}

inline ProjectArgument current_project(std::string& project) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) { project.clear(); return ProjectArgument::Invalid; }
    const ProjectArgument result = parse_project(argc, argv, project);
    LocalFree(argv);
    return result;
}

// Eine Karten-ID ist der Dateiname ohne die Erweiterung. Sie darf z. B. auf
// einen Punkt oder ein Leerzeichen enden, wenn die tatsächliche Komponente
// durch das angehängte .json gültig ist. Pfade und Gerätenamen sind ungültig.
inline bool valid_map_id(const std::wstring& map) {
    return !map.empty() && win_path::component(map + L".json");
}

struct GameArguments {
    bool has_project = false;
    bool has_map = false;
    std::string project;
    std::string map;
    // B8: Playtest-Optionen. Alle freiwillig; ohne sie bleibt der Start exakt
    // wie bisher. Position und Blickrichtung werden erst in der Engine
    // geprüft (endlich, Grenzen) - hier nur verlustfrei als Text durchgereicht.
    bool has_start_x = false, has_start_z = false, has_start_yaw = false;
    std::string start_x, start_z, start_yaw;
    bool show_title = false;
    bool debug = false;
    bool has_battle = false;
    std::string battle;
};

// Für Rune3D sind --project/--map und die B8-Playtest-Optionen die einzigen
// Optionen. Ein Wert wird immer als nächstes Argument gelesen, auch wenn er
// selbst wie eine Option heißt: Ein Projekt namens "--map" bleibt so eindeutig
// darstellbar. --title und --debug sind Schalter ohne Wert.
//
// Eine Startposition braucht immer BEIDE Achsen (sonst wäre unklar, welche
// Achse gemeint ist), und alle Zusatzoptionen setzen ein Projekt voraus -
// genau wie --map. Ein Kampf-Test ohne Titel ist die einzige sinnvolle
// Kombination; die Engine lehnt die Mischung ab.
inline bool parse_game(int argc, wchar_t* const* argv, GameArguments& out) {
    out = {};
    GameArguments parsed;
    for (int i = 1; i < argc; ++i) {
        const std::wstring option(argv[i]);
        if (option == L"--title" || option == L"--debug") {
            const bool title = option == L"--title";
            if ((title && parsed.show_title) || (!title && parsed.debug)) return false;
            if (title) parsed.show_title = true;
            else parsed.debug = true;
            continue;
        }
        const bool is_project = option == L"--project";
        const bool is_map = option == L"--map";
        const bool is_x = option == L"--start-x";
        const bool is_z = option == L"--start-z";
        const bool is_yaw = option == L"--start-yaw";
        const bool is_battle = option == L"--battle";
        if (!is_project && !is_map && !is_x && !is_z && !is_yaw && !is_battle) return false;
        const bool schon_da = (is_project && parsed.has_project) || (is_map && parsed.has_map) ||
                              (is_x && parsed.has_start_x) || (is_z && parsed.has_start_z) ||
                              (is_yaw && parsed.has_start_yaw) || (is_battle && parsed.has_battle);
        if (schon_da || ++i >= argc) return false;
        const std::wstring value(argv[i]);
        std::string utf8;
        if (!win_path::to_utf8(value, utf8) || (is_map && !valid_map_id(value))) return false;
        // Zahlen und Truppennamen dürfen nicht leer sein: eine leere Angabe
        // wäre ein Tippfehler, kein "Standard".
        if ((is_x || is_z || is_yaw || is_battle) && utf8.empty()) return false;
        if (is_project) {
            parsed.has_project = true;
            parsed.project = std::move(utf8);
        } else if (is_map) {
            parsed.has_map = true;
            parsed.map = std::move(utf8);
        } else if (is_x) {
            parsed.has_start_x = true;
            parsed.start_x = std::move(utf8);
        } else if (is_z) {
            parsed.has_start_z = true;
            parsed.start_z = std::move(utf8);
        } else if (is_yaw) {
            parsed.has_start_yaw = true;
            parsed.start_yaw = std::move(utf8);
        } else {
            parsed.has_battle = true;
            parsed.battle = std::move(utf8);
        }
    }
    // Zusatzoptionen gehören immer zu einem Projekt (wie --map).
    const bool hat_zusatz = parsed.has_map || parsed.has_start_x || parsed.has_start_z ||
                            parsed.has_start_yaw || parsed.show_title || parsed.debug ||
                            parsed.has_battle;
    if (hat_zusatz && !parsed.has_project) return false;
    if (parsed.has_start_x != parsed.has_start_z) return false;
    if (parsed.has_battle && parsed.show_title) return false;
    out = std::move(parsed);
    return true;
}

inline bool current_game(GameArguments& out) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) { out = {}; return false; }
    const bool ok = parse_game(argc, argv, out);
    LocalFree(argv);
    return ok;
}

inline bool set_project_environment(const std::string& project) {
    std::wstring wide;
    return win_path::to_wide(project, wide) && SetEnvironmentVariableW(L"RUNE_PROJECT", wide.c_str());
}

inline bool set_start_map_environment(const std::string& map) {
    std::wstring wide;
    return win_path::to_wide(map, wide) && valid_map_id(wide) &&
           SetEnvironmentVariableW(L"RUNE_PLAYTEST_MAP", wide.c_str());
}

inline bool clear_start_map_environment() {
    if (SetEnvironmentVariableW(L"RUNE_PLAYTEST_MAP", nullptr)) return true;
    return GetLastError() == ERROR_ENVVAR_NOT_FOUND;
}

// B8: Die Playtest-Optionen gehen als eigene Umgebungsvariablen an Ruby -
// dieselbe Route wie RUNE_PLAYTEST_MAP, damit Unicode und Leerzeichen exakt
// ankommen (kein JSON-String, der Escaping bräuchte). Ruby liest und löscht
// sie einmalig, damit ein F5-Neustart nicht alte Vorgaben wiederholt.
inline bool set_playtest_option(const wchar_t* name, const std::string& value) {
    std::wstring wide;
    return win_path::to_wide(value, wide) && SetEnvironmentVariableW(name, wide.c_str());
}

inline bool clear_playtest_option(const wchar_t* name) {
    if (SetEnvironmentVariableW(name, nullptr)) return true;
    return GetLastError() == ERROR_ENVVAR_NOT_FOUND;
}

// Eine Variable setzen oder löschen, je nachdem ob die Option gewählt ist.
inline bool apply_playtest_text(const wchar_t* name, bool present, const std::string& value) {
    return present ? set_playtest_option(name, value) : clear_playtest_option(name);
}

inline bool apply_playtest_flag(const wchar_t* name, bool gesetzt) {
    return gesetzt ? set_playtest_option(name, "1") : clear_playtest_option(name);
}

// Keine alte Kartenoption aus der Elternumgebung in einen normalen Start
// übernehmen. RUNE_PROJECT ohne CLI-Option bleibt aus Kompatibilität erhalten.
inline bool apply_game_environment(const GameArguments& args) {
    const bool hat_zusatz = args.has_map || args.has_start_x || args.has_start_z ||
                            args.has_start_yaw || args.show_title || args.debug || args.has_battle;
    if (hat_zusatz && !args.has_project) return false;
    if (args.has_start_x != args.has_start_z) return false;
    if (args.has_battle && args.show_title) return false;
    if (args.has_project && !set_project_environment(args.project)) return false;
    if (!apply_playtest_text(L"RUNE_PLAYTEST_MAP", args.has_map, args.map)) return false;
    if (!apply_playtest_text(L"RUNE_PLAYTEST_START_X", args.has_start_x, args.start_x)) return false;
    if (!apply_playtest_text(L"RUNE_PLAYTEST_START_Z", args.has_start_z, args.start_z)) return false;
    if (!apply_playtest_text(L"RUNE_PLAYTEST_YAW", args.has_start_yaw, args.start_yaw)) return false;
    if (!apply_playtest_flag(L"RUNE_PLAYTEST_TITLE", args.show_title)) return false;
    if (!apply_playtest_flag(L"RUNE_PLAYTEST_DEBUG", args.debug)) return false;
    return apply_playtest_text(L"RUNE_PLAYTEST_BATTLE", args.has_battle, args.battle);
}

} // namespace rune::core::win_project_cli
#endif
