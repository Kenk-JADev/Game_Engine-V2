#pragma once
// ============================================================================
//  Etappe 41: Register-Katalog des Datenbank-Dialogs (F9) wie RPG Maker XP.
//
//  XP hat 13 Register in fester Reihenfolge (Actors, Classes, Skills, Items,
//  Weapons, Armors, Enemies, Troops, States, Animations, Tilesets,
//  Common Events, System). Rune3D bildet sie auf EINE Datei ab:
//  projekte/<name>/data/database.json. Zwölf Register sind Listen, "system"
//  ist - wie in XP - ein einzelner Datensatz.
//
//  Der Katalog ist bewusst ohne Win32: Felder, Auswahlwerte, Vorgaben für
//  neue Einträge und Listenbeschriftungen lassen sich damit kopflos prüfen
//  (tools/json_test.cpp, tools/sync_test.rb).
//
//  Wichtig: `engine` sagt ehrlich, ob das Spiel die Daten heute schon liest.
//  "prepared" heißt: Der Editor pflegt die Daten verlustfrei, die Engine
//  wertet sie noch nicht aus (siehe docs/BACKLOG.md).
// ============================================================================

#include "editor/database_form.h"
#include "editor/event_numbered_registry.h"

#include <string>
#include <vector>

namespace rune::editor {

constexpr int DATABASE_AREA_COUNT = 13;

enum class DatabaseAreaKind { List, Object };
enum class DatabaseEngineState { Wired, Prepared };

struct DatabaseArea {
    const char* key;            // Schlüssel in database.json
    const char* label;          // Registerkarte (UTF-8)
    DatabaseAreaKind kind;
    DatabaseEngineState engine;
    const char* id_prefix;      // neue Einträge: <prefix>_1, <prefix>_2, ...
    bool numeric_id;            // Common Events zählen wie XP numerisch
    const char* hint;           // Kurzbeschreibung unter dem Formular
};

// Reihenfolge wie im XP-Datenbankfenster.
inline const DatabaseArea& database_area(int index) {
    static const DatabaseArea areas[DATABASE_AREA_COUNT] = {
        { "actors", "Helden", DatabaseAreaKind::List, DatabaseEngineState::Wired, "held", false,
          "Startwerte eines Helden. 'class' ist ein Klassenname, 'skills' die Startfertigkeiten." },
        { "classes", "Klassen", DatabaseAreaKind::List, DatabaseEngineState::Wired, "klasse", false,
          "position dämpft körperliche Treffer (front/middle/back = 100/85/70 %). 'weapons'/'armors' begrenzen das Anlegen; leere Listen erlauben alles." },
        { "skills", "Fertigkeiten", DatabaseAreaKind::List, DatabaseEngineState::Wired, "skill", false,
          "kind: damage/heal/buff, scope: enemy/ally/self. 'state' nennt einen Zustand." },
        { "items", "Items", DatabaseAreaKind::List, DatabaseEngineState::Wired, "item", false,
          "kind: heal/mana wirken, quest/money sind Vorräte. 'start' ist die Startmenge." },
        { "weapons", "Waffen", DatabaseAreaKind::List, DatabaseEngineState::Wired, "waffe", false,
          "atk/def/spi/agi wirken angelegt im Kampf, 'element_set' gibt das Angriffselement. 'kind' ist die Waffenart (nur Beschreibung)." },
        { "armors", "Rüstungen", DatabaseAreaKind::List, DatabaseEngineState::Wired, "ruestung", false,
          "slot: shield/head/body belegen den Rüstungsplatz, accessory den Schmuckplatz. def/spi/agi/eva wirken angelegt im Kampf." },
        { "enemies", "Gegner", DatabaseAreaKind::List, DatabaseEngineState::Wired, "gegner", false,
          "'color' ist eine RGB-Zahl (0..16777215), 'drop' eine Item-ID." },
        { "troops", "Truppen", DatabaseAreaKind::List, DatabaseEngineState::Wired, "trupp", false,
          "Gegner-IDs komma-getrennt; F2 wählt gespeicherte Truppen für Zufallskämpfe." },
        { "states", "Zustände", DatabaseAreaKind::List, DatabaseEngineState::Wired, "zustand", false,
          "kind: poison/regen oder <wert>_up/<wert>_down (atk/def/spi/agi), 'turns' = Runden." },
        { "animations", "Animationen", DatabaseAreaKind::List, DatabaseEngineState::Wired, "animation", false,
          "frames/duration/position/se/color steuern den Effekt in Kampf und Karte (XP 207/337). Gezeichnet wird der Partikeleffekt; 'sheet' pflegt das Bild für eine Textur-Animation." },
        { "tilesets", "Tilesets", DatabaseAreaKind::List, DatabaseEngineState::Wired, "tileset", false,
          "texture/tile sind die Boden-Vorgabe für Karten ohne eigene Angabe (terrain.tileset nennt die Vorlage, sonst gilt die erste). 'splats' pflegt die Zusatz-Texturen für F7. 'blend' ist die Breite weicher Boden-Übergänge in Metern (0 = harte Karten, leer = 0.75); 'image' nennt das Tileset-Bild für das 8-Spalten-Raster in F7." },
        { "common_events", "Gem. Events", DatabaseAreaKind::List, DatabaseEngineState::Wired, "ereignis", true,
          "trigger: none/autorun/parallel, 'switch' gibt autorun/parallel frei. Befehle als JSON-Liste." },
        { "system", "System", DatabaseAreaKind::Object, DatabaseEngineState::Wired, "system", false,
          "Startparty (Helden-IDs, leer = alle), Titel-/Kampfmusik, Game-Over-, Cursor- und Abbruch-Klang. Ein Datensatz in database.json; Projektstart und Kartenbaum stehen in system.json." },
    };
    const int safe = index < 0 || index >= DATABASE_AREA_COUNT ? 0 : index;
    return areas[safe];
}

inline int database_area_index(const std::string& key) {
    for (int i = 0; i < DATABASE_AREA_COUNT; ++i)
        if (key == database_area(i).key) return i;
    return -1;
}

// --- B5: Zusatzregister Schalter/Variablen ---------------------------------
// XP adressiert Schalter und Variablen über NUMMERN (1..999), nicht über freie
// IDs. Der Editor pflegt dazu je Nummer einen Namen (NumberedRegistry); die
// Engine arbeitet weiter mit Namen. Diese beiden Register stehen HINTER den
// 13 XP-Bereichen — Reihenfolge und Inhalt des XP-Katalogs bleiben unverändert.
// Sie haben eine feste Größe: kein Neu/Löschen/Kopieren/„Change Maximum".
constexpr int DB_TAB_SWITCHES  = DATABASE_AREA_COUNT;
constexpr int DB_TAB_VARIABLES = DATABASE_AREA_COUNT + 1;
constexpr int DB_TAB_COUNT     = DATABASE_AREA_COUNT + 2;

inline bool database_numbered_tab(int tab) {
    return tab == DB_TAB_SWITCHES || tab == DB_TAB_VARIABLES;
}
inline const char* database_numbered_key(int tab) {
    return tab == DB_TAB_VARIABLES ? "variables" : "switches";
}
inline const char* database_numbered_label(int tab) {
    return tab == DB_TAB_VARIABLES ? "Variablen" : "Schalter";
}
inline const char* database_numbered_hint(int tab) {
    return tab == DB_TAB_VARIABLES
        ? "Variablen werden über ihre Nummer (1..999) gewählt. Der Name ist die Adresse der Engine."
        : "Schalter werden über ihre Nummer (1..999) gewählt. Der Name ist die Adresse der Engine.";
}

// Wie viele Nummern schon einen Namen tragen (für die Kopfzeile).
inline int database_numbered_named_count(const NumberedRegistry& reg) {
    int n = 0;
    for (int i = 1; i <= EC_NUMBERED_MAX; ++i)
        if (!reg.name_of(i).empty()) ++n;
    return n;
}

struct NumberedRenameResult {
    bool ok = false;
    bool changed = false;
    std::string error;
};

// B5: Namen einer Nummer setzen. Leerer Name macht die Nummer wieder unbenannt.
// Ein Name darf nur EINER Nummer gehören: die Engine adressiert über den Namen,
// und NumberedRegistry::number_of liefert sonst immer nur die erste Nummer.
// Doppelte Namen werden darum abgelehnt statt stillschweigend aliased.
inline NumberedRenameResult database_numbered_rename(NumberedRegistry& reg, int number,
                                                     const std::string& raw) {
    NumberedRenameResult r;
    if (!reg.valid(number)) { r.error = "Ungültige Nummer."; return r; }
    const std::string name = database_trim(raw);
    if (name.empty()) {
        r.ok = true;
        r.changed = !reg.name_of(number).empty();
        if (r.changed) reg.set_name(number, std::string());
        return r;
    }
    if (!database_single_line(name)) { r.error = "Der Name muss einzeilig sein."; return r; }
    const int other = reg.number_of(name);
    if (other != 0 && other != number) {
        r.error = "Der Name gehört bereits zu Nummer " + std::to_string(other) + ".";
        return r;
    }
    r.ok = true;
    r.changed = reg.name_of(number) != name;
    if (r.changed) reg.set_name(number, name);
    return r;
}

// --- Feldbausteine ---------------------------------------------------------

inline DatabaseFieldSpec database_text(const char* key, const char* label) {
    return { key, DatabaseFieldKind::Text, {}, label };
}
inline DatabaseFieldSpec database_int(const char* key, const char* label) {
    return { key, DatabaseFieldKind::Integer, {}, label };
}
inline DatabaseFieldSpec database_decimal(const char* key, const char* label) {
    return { key, DatabaseFieldKind::Decimal, {}, label };
}
inline DatabaseFieldSpec database_ids(const char* key, const char* label) {
    return { key, DatabaseFieldKind::IdList, {}, label };
}
inline DatabaseFieldSpec database_json(const char* key, const char* label) {
    return { key, DatabaseFieldKind::Json, {}, label };
}
inline DatabaseFieldSpec database_learnings(const char* key, const char* label) {
    return { key, DatabaseFieldKind::Learnings, {}, label };
}
inline DatabaseFieldSpec database_choice(const char* key, const char* label,
                                         std::vector<std::string> choices) {
    return { key, DatabaseFieldKind::Choice, std::move(choices), label };
}
// Ein Feld, das in vorhandenen Projekten fehlen darf (alte Datenbestände).
inline DatabaseFieldSpec database_optional(DatabaseFieldSpec spec) {
    spec.optional = true;
    return spec;
}

// Auswahlwerte, die die Engine wirklich versteht (game/engine/battle.rb,
// party.rb, common_events.rb). tools/sync_test.rb gleicht sie damit ab.
inline const std::vector<std::string>& database_item_kinds() {
    static const std::vector<std::string> values{ "heal", "mana", "quest", "money" };
    return values;
}
inline const std::vector<std::string>& database_skill_kinds() {
    static const std::vector<std::string> values{ "damage", "heal", "buff" };
    return values;
}
inline const std::vector<std::string>& database_skill_scopes() {
    static const std::vector<std::string> values{ "enemy", "ally", "self" };
    return values;
}
inline const std::vector<std::string>& database_state_kinds() {
    static const std::vector<std::string> values{
        "poison", "regen", "atk_up", "atk_down", "def_up", "def_down",
        "spi_up", "spi_down", "agi_up", "agi_down",
        // A6: Zustandsarten mit Handlungsbeschränkung (Battle::RESTRICTION_KINDS).
        "sleep", "silence", "paralyze"
    };
    return values;
}
inline const std::vector<std::string>& database_common_triggers() {
    static const std::vector<std::string> values{ "none", "autorun", "parallel" };
    return values;
}
inline const std::vector<std::string>& database_positions() {
    static const std::vector<std::string> values{ "front", "middle", "back" };
    return values;
}
inline const std::vector<std::string>& database_armor_slots() {
    static const std::vector<std::string> values{ "shield", "head", "body", "accessory" };
    return values;
}
inline const std::vector<std::string>& database_weapon_kinds() {
    static const std::vector<std::string> values{ "sword", "axe", "spear", "bow", "staff", "dagger" };
    return values;
}
inline const std::vector<std::string>& database_animation_positions() {
    static const std::vector<std::string> values{ "top", "middle", "bottom", "screen" };
    return values;
}

// --- Feldtabellen ----------------------------------------------------------

inline const std::vector<DatabaseFieldSpec>& database_area_fields(int index) {
    static const std::vector<std::vector<DatabaseFieldSpec>> tables = {
        // 0 Helden
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_text("class", "Klasse"),
            database_int("level", "Stufe"),
            database_int("hp", "HP (max)"),
            database_int("mp", "MP (max)"),
            database_int("atk", "ATK"),
            database_int("def", "DEF"),
            database_int("spi", "SPI"),
            database_int("agi", "AGI"),
            database_int("exp", "Exp (gesamt)"),
            database_ids("skills", "Fertigkeiten (IDs, komma-getrennt)"),
        },
        // 1 Klassen
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_choice("position", "Kampfposition", database_positions()),
            database_ids("weapons", "Erlaubte Waffen (IDs)"),
            database_ids("armors", "Erlaubte Rüstungen (IDs)"),
            database_optional(database_learnings("learnings", "Lernliste (Stufe:Fertigkeit, komma-getrennt)")),
            database_text("desc", "Beschreibung"),
        },
        // 2 Fertigkeiten
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_choice("kind", "Art", database_skill_kinds()),
            database_choice("scope", "Ziel", database_skill_scopes()),
            database_int("mp", "MP-Kosten"),
            database_int("power", "Stärke"),
            database_text("state", "Zustand (ID, leer = keiner)"),
            database_decimal("state_rate", "Zustandschance (0..1)"),
            database_int("turns", "Zustandsdauer (Runden)"),
            database_text("desc", "Beschreibung"),
        },
        // 3 Items
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_choice("kind", "Art", database_item_kinds()),
            database_int("power", "Stärke"),
            database_int("price", "Preis"),
            database_int("start", "Startmenge"),
            database_text("desc", "Beschreibung"),
        },
        // 4 Waffen
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_choice("kind", "Art", database_weapon_kinds()),
            database_int("atk", "ATK"),
            database_int("def", "DEF"),
            database_int("spi", "SPI"),
            database_int("agi", "AGI"),
            database_int("price", "Preis"),
            database_text("desc", "Beschreibung"),
            // B5: was die Engine zusätzlich liest (Combat.waffen_elemente).
            database_ids("element_set", "Angriffselemente (IDs)"),
        },
        // 5 Rüstungen
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_choice("slot", "Platz", database_armor_slots()),
            database_int("atk", "ATK"),
            database_int("def", "DEF"),
            database_int("spi", "SPI"),
            database_int("agi", "AGI"),
            database_int("price", "Preis"),
            database_text("desc", "Beschreibung"),
            // B5: Ausweichen kommt aus der Rüstung (Combat.parameter).
            database_int("eva", "Ausweichen (eva)"),
        },
        // 6 Gegner
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_int("hp", "HP"),
            database_int("mp", "MP"),
            database_int("atk", "ATK"),
            database_int("def", "DEF"),
            database_int("spi", "SPI"),
            database_int("agi", "AGI"),
            database_int("exp", "Exp (Belohnung)"),
            database_int("gold", "Gold (Beute)"),
            database_text("drop", "Drop (Item-ID, leer = keins)"),
            database_decimal("drop_rate", "Drop-Chance (0..1)"),
            database_int("color", "Farbe (RGB 0..16777215)"),
            database_text("desc", "Beschreibung"),
        },
        // 7 Truppen
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_ids("enemies", "Gegner (IDs, komma-getrennt)"),
            database_text("desc", "Beschreibung"),
        },
        // 8 Zustände
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_choice("kind", "Art", database_state_kinds()),
            database_int("power", "Stärke pro Runde"),
            database_int("turns", "Dauer (Runden)"),
            database_text("desc", "Beschreibung"),
        },
        // 9 Animationen
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_text("sheet", "Bild (Materialname)"),
            database_choice("position", "Position", database_animation_positions()),
            database_int("frames", "Einzelbilder"),
            database_int("duration", "Dauer (Frames)"),
            database_text("se", "Klang (SE)"),
            database_text("desc", "Beschreibung"),
        },
        // 10 Tilesets
        {
            database_text("id", "ID"),
            database_text("name", "Name"),
            database_text("texture", "Boden-Textur"),
            database_decimal("tile", "Kachelgröße (m)"),
            database_ids("splats", "Weitere Boden-Texturen"),
            database_text("desc", "Beschreibung"),
            // B7: neue Felder werden ANGEHÄNGT, damit bestehende Feldindizes
            // (und damit gespeicherte Auswahlzustände) unverändert bleiben.
            database_decimal("blend", "Übergang (m)"),
            // Ein Tileset braucht kein Bild: ohne Raster bleibt der Boden
            // trotzdem spielbar (wie in XP ohne Tileset-Grafik).
            database_optional(database_text("image", "Tileset-Bild")),
        },
        // 11 Gemeinsame Events
        {
            database_int("id", "Nummer"),
            database_text("name", "Name"),
            database_choice("trigger", "Auslöser", database_common_triggers()),
            database_optional(database_text("switch", "Schalter (leer = immer)")),
            database_json("commands", "Befehle (JSON-Liste wie im Event-Editor)"),
        },
        // 12 System (ein Datensatz)
        {
            database_ids("party", "Startparty (Helden-IDs)"),
            database_text("title_bgm", "Titelmusik (BGM)"),
            database_text("battle_bgm", "Kampfmusik (BGM)"),
            database_text("gameover_me", "Game-Over-Klang (ME)"),
            database_text("cursor_se", "Cursor-Klang (SE)"),
            database_text("cancel_se", "Abbruch-Klang (SE)"),
            // Lokalisierung: die XP-Beschriftungen stehen als Daten hier und
            // werden von den Defaultscripts über $data_system.words gelesen.
            // Objekt statt Liste, weil jeder Schlüssel ein Text ist. Der Platz
            // am Ende lässt die bestehenden Feldreihenfolgen unangetastet.
            database_json("words", "Begriffe (JSON-Objekt: Schlüssel -> Text)"),
        },
    };
    const int safe = index < 0 || index >= DATABASE_AREA_COUNT ? 0 : index;
    return tables[static_cast<size_t>(safe)];
}

// Platzhalter-Vorgaben: Zahlen starten bei 0, Auswahlfelder beim ersten
// erlaubten Wert. Sinnvolle Startwerte setzt database_default_entry danach.
inline JsonValue database_field_default(const DatabaseFieldSpec& spec) {
    switch (spec.kind) {
        case DatabaseFieldKind::Integer: return JsonValue::make_num(0, true);
        case DatabaseFieldKind::Decimal: return JsonValue::make_num(0.0, false);
        case DatabaseFieldKind::IdList:  return JsonValue::make_arr();
        case DatabaseFieldKind::Json:    return JsonValue::make_arr();
        case DatabaseFieldKind::Learnings: return JsonValue::make_arr();
        case DatabaseFieldKind::Choice:
            return JsonValue::make_str(spec.choices.empty() ? std::string() : spec.choices.front());
        case DatabaseFieldKind::Text:    break;
    }
    return JsonValue::make_str("");
}

// Freie ID suchen. Zahlen-IDs (Common Events) werden wie Text verglichen,
// damit auch sehr große vorhandene Nummern exakt bleiben.
inline std::string database_free_id(int index, const JsonValue* array) {
    const DatabaseArea& area = database_area(index);
    for (int n = 1; n < 1000000; ++n) {
        const std::string number = std::to_string(n);
        const std::string candidate = area.numeric_id ? number : std::string(area.id_prefix) + "_" + number;
        bool used = false;
        if (array && array->is_arr()) {
            for (const JsonValue& entry : array->arr) {
                if (!entry.is_obj()) continue;
                const JsonValue* id = entry.find("id");
                if (!id) continue;
                if (area.numeric_id) {
                    if (id->is_num() && (id->integer_text() == number ||
                        (!id->is_int && id->number() == static_cast<double>(n)))) { used = true; break; }
                } else if (id->is_str() && id->str == candidate) { used = true; break; }
            }
        }
        if (!used) return candidate;
    }
    return area.numeric_id ? "1" : std::string(area.id_prefix) + "_1";
}

// Neuer Eintrag mit Vorgaben. Unbekannte Zusatzfelder entstehen nicht.
inline JsonValue database_default_entry(int index, const JsonValue* array) {
    const DatabaseArea& area = database_area(index);
    const std::string id = database_free_id(index, array);
    JsonValue entry = JsonValue::make_obj();
    entry.set("id", area.numeric_id ? JsonValue::make_integer(id) : JsonValue::make_str(id));
    entry.set("name", JsonValue::make_str(area.numeric_id ? std::string(area.id_prefix) + "_" + id : id));
    for (const DatabaseFieldSpec& spec : database_area_fields(index)) {
        const std::string key = spec.key;
        if (key == "id" || key == "name") continue;
        entry.set(key, database_field_default(spec));
    }
    switch (index) {
        case 0:   // Helden
            entry.set("class", JsonValue::make_str("Krieger"));
            entry.set("level", JsonValue::make_num(1, true));
            entry.set("hp", JsonValue::make_num(100, true));
            entry.set("mp", JsonValue::make_num(20, true));
            entry.set("atk", JsonValue::make_num(10, true));
            entry.set("def", JsonValue::make_num(8, true));
            entry.set("spi", JsonValue::make_num(6, true));
            entry.set("agi", JsonValue::make_num(8, true));
            break;
        case 2:   // Fertigkeiten
            entry.set("mp", JsonValue::make_num(3, true));
            entry.set("power", JsonValue::make_num(10, true));
            entry.set("state_rate", JsonValue::make_num(1.0, false));
            entry.set("turns", JsonValue::make_num(3, true));
            break;
        case 3:   // Items
            entry.set("power", JsonValue::make_num(20, true));
            entry.set("price", JsonValue::make_num(10, true));
            break;
        case 4:   // Waffen
        case 5:   // Rüstungen
            entry.set("atk", JsonValue::make_num(index == 4 ? 5 : 0, true));
            entry.set("def", JsonValue::make_num(index == 5 ? 5 : 0, true));
            entry.set("price", JsonValue::make_num(50, true));
            break;
        case 6:   // Gegner
            entry.set("hp", JsonValue::make_num(30, true));
            entry.set("atk", JsonValue::make_num(10, true));
            entry.set("def", JsonValue::make_num(8, true));
            entry.set("spi", JsonValue::make_num(5, true));
            entry.set("agi", JsonValue::make_num(8, true));
            entry.set("exp", JsonValue::make_num(10, true));
            entry.set("color", JsonValue::make_num(13209632, true));
            break;
        case 8:   // Zustände
            entry.set("power", JsonValue::make_num(5, true));
            entry.set("turns", JsonValue::make_num(3, true));
            break;
        case 9:   // Animationen
            entry.set("frames", JsonValue::make_num(4, true));
            entry.set("duration", JsonValue::make_num(20, true));
            break;
        case 10:  // Tilesets
            entry.set("tile", JsonValue::make_num(1.0, false));
            // B7: weiche Boden-Übergänge als Vorgabe der Vorlage.
            entry.set("blend", JsonValue::make_num(0.75, false));
            break;
        default: break;
    }
    return entry;
}

// B5: Kopieren — baut eine Kopie des Eintrags `sel` mit neuer freier ID. Der
// Name erhält den Zusatz " (Kopie)", alle übrigen Felder bleiben erhalten.
// Liefert false (und lässt `out` unberührt), wenn array keine Liste ist, der
// Index ungültig ist oder der Eintrag kein Objekt ist. Portabel, kopflos geprüft.
inline bool database_duplicate_entry(int index, const JsonValue* array, int sel, JsonValue& out) {
    if (!array || !array->is_arr() || sel < 0 || sel >= static_cast<int>(array->arr.size())) return false;
    JsonValue copy = array->arr[static_cast<size_t>(sel)];
    if (!copy.is_obj()) return false;
    const DatabaseArea& area = database_area(index);
    const std::string id = database_free_id(index, array);
    copy.set("id", area.numeric_id ? JsonValue::make_integer(id) : JsonValue::make_str(id));
    const JsonValue* name = copy.find("name");
    if (name && name->is_str()) copy.set("name", JsonValue::make_str(name->str + " (Kopie)"));
    out = std::move(copy);
    return true;
}

// B5: „Change Maximum" (XP-Verhalten) — setzt eine Liste auf genau `new_count`
// Einträge. Neue Plätze erhalten die Vorgaben des Registers (database_default_entry,
// freie ID wird fortlaufend vergeben); überzählige Einträge fallen am Ende weg.
// Der Aufrufer fragt das Entfernen vorher ab (removed > 0). Negative Zahlen
// werden zu 0, sehr große auf DB_LIST_MAX begrenzt. Nicht-Listen bleiben unberührt.
constexpr int DB_LIST_MAX = 9999;

struct DatabaseResizePlan {
    int old_count = 0;
    int new_count = 0;
    int added = 0;
    int removed = 0;
    bool ok = false;        // false, wenn array keine Liste ist
};

inline DatabaseResizePlan database_resize_list(int index, JsonValue& array, int new_count) {
    DatabaseResizePlan plan;
    if (!array.is_arr()) return plan;
    plan.ok = true;
    plan.old_count = static_cast<int>(array.arr.size());
    int target = new_count < 0 ? 0 : new_count;
    if (target > DB_LIST_MAX) target = DB_LIST_MAX;
    plan.new_count = target;
    while (static_cast<int>(array.arr.size()) < target)
        array.arr.push_back(database_default_entry(index, &array));
    if (static_cast<int>(array.arr.size()) > target) {
        plan.removed = static_cast<int>(array.arr.size()) - target;
        array.arr.resize(static_cast<size_t>(target));
    }
    if (target > plan.old_count) plan.added = target - plan.old_count;
    return plan;
}

// Listenzeile "1. Name  (Zusatz)" - portabel, damit CI sie prüfen kann.
inline std::string database_list_label(int index, int row, const JsonValue& entry) {
    std::string label = std::to_string(row + 1) + ". ";
    if (!entry.is_obj()) return label + "[ungültiger Eintrag]";
    const auto text_of = [&entry](const char* key, const char* fallback) {
        const JsonValue* value = entry.find(key);
        return value && value->is_str() && !value->str.empty() ? value->str : std::string(fallback);
    };
    const auto count_of = [&entry](const char* key) {
        const JsonValue* value = entry.find(key);
        return value && value->is_arr() ? value->arr.size() : size_t{0};
    };
    const JsonValue* name = entry.find("name");
    label += name && name->is_str() ? name->str : "?";
    switch (index) {
        case 0: label += " (" + text_of("class", "-") + ")"; break;
        case 1: label += " [" + text_of("position", "-") + "]"; break;
        case 2: label += " [" + text_of("kind", "-") + ", " +
                        database_number_text(entry.find("mp")) + " MP]"; break;
        case 3: label += " [" + text_of("kind", "-") + "]"; break;
        case 4: label += " [" + text_of("kind", "-") + ", ATK " +
                        database_number_text(entry.find("atk")) + "]"; break;
        case 5: label += " [" + text_of("slot", "-") + ", DEF " +
                        database_number_text(entry.find("def")) + "]"; break;
        case 6: label += " (HP " + database_number_text(entry.find("hp")) + ")"; break;
        case 7: label += " (" + std::to_string(count_of("enemies")) + " Gegner)"; break;
        case 8: label += " [" + text_of("kind", "-") + ", " +
                        database_number_text(entry.find("turns")) + " Runden]"; break;
        case 9: label += " [" + database_number_text(entry.find("frames")) + " Bilder]"; break;
        case 10: label += " [" + text_of("texture", "-") + "]"; break;
        case 11: label += " [" + text_of("trigger", "none") + ", " +
                         std::to_string(count_of("commands")) + " Befehle]"; break;
        default: break;
    }
    return label;
}

} // namespace rune::editor
