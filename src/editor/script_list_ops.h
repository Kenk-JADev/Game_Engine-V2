#pragma once
// ============================================================================
//  B6: Scriptliste bearbeiten — Kopieren, Einfügen, Duplizieren, Umhängen.
//
//  Ohne Win32; kopflos geprüft in tools/json_test.cpp. Die Verdrahtung lebt in
//  script_dialog_win.h (Kontextmenü, Tastatur, Drag).
//
//  Zwei Regeln schützen die tragenden XP-Defaultscripts:
//
//  1. Eine Kopie ist ein NEUES Projektscript. Sie verliert `xp_default`, damit
//     nicht zwei Einträge dieselbe XP-Sektion beanspruchen, und ihr `autoload`
//     wird ausgeschaltet — eine Kopie läuft nicht still mit.
//  2. Der Name der Kopie wird VORANGESTELLT („Kopie von X“), nicht angehängt.
//     Scripts.main_script? erkennt den Systemeinstieg am Namensanfang
//     (/\A089\s*-\s*Main\b/i). „089 - Main (Kopie)“ würde weiter als Main
//     gelten und @main_code überschreiben — auch ohne autoload.
//
//  Beim Umhängen (Reihenfolge) wird kein Eintrag inhaltlich verändert.
// ============================================================================

#include "editor/json.h"
#include "editor/script_document.h"

#include <cstddef>
#include <string>
#include <utility>

namespace rune::editor {

// Ablage im Editor (kein Windows-Clipboard): reicht für Kopieren/Einfügen
// innerhalb der Sitzung, auch über Projektgrenzen hinweg.
struct ScriptClipboard {
    JsonValue entry = JsonValue::make_obj();
    bool has_value() const { return entry.is_obj() && entry.find("code") != nullptr; }
    void clear() { entry = JsonValue::make_obj(); }
};

inline bool script_clipboard_copy(ScriptClipboard& clipboard, const JsonValue& entry) {
    if (!entry.is_obj()) return false;
    const JsonValue* code = entry.find("code");
    if (!code || !code->is_str()) return false;
    clipboard.entry = entry;   // JsonValue-Kopie ist tief
    return true;
}

// Freier Name: basis, basis (2), basis (3) … Die Namen müssen eindeutig bleiben,
// weil die Engine Scripts über ihren Namen adressiert.
inline std::string script_available_name(const JsonValue& root, const std::string& base) {
    const std::string start = base.empty() ? std::string("Script") : base;
    std::string candidate = start;
    for (int i = 2; i < 100000; ++i) {
        if (!script_name_used(root, candidate, static_cast<std::size_t>(-1))) return candidate;
        candidate = start + " (" + std::to_string(i) + ")";
    }
    return start;
}

// Kopie vorbereiten (ändert nichts). Ergebnis trägt den freien Namen, kein
// xp_default und autoload = false; alle übrigen Felder bleiben bytegleich.
inline ScriptEdit script_copy_prepare(const JsonValue& root, const JsonValue& entry) {
    ScriptEdit r;
    if (!entry.is_obj()) { r.error = "Die Zwischenablage enthält kein gültiges Script."; return r; }
    const JsonValue* code = entry.find("code");
    if (!code || !code->is_str()) { r.error = "Das kopierte Script hat keinen Text-Code."; return r; }
    for (const char* key : {"name", "code", "autoload", "xp_default"}) {
        if (!map_field_unique(entry, key)) {
            r.error = "Das kopierte Script hat mehrdeutige Schlüssel und wird nicht eingefügt.";
            return r;
        }
    }
    const JsonValue* name = entry.find("name");
    if (name && !name->is_str()) { r.error = "Der Name des kopierten Scripts ist kein Text."; return r; }

    // xp_default fällt weg, alles andere bleibt in seiner Reihenfolge erhalten.
    JsonValue cleaned = JsonValue::make_obj();
    for (const auto& pair : entry.obj)
        if (pair.first != "xp_default") cleaned.obj.push_back(pair);

    const std::string base = name && !name->str.empty() ? "Kopie von " + name->str : std::string("Kopie");
    cleaned.set("name", JsonValue::make_str(script_available_name(root, base)));
    cleaned.set("autoload", JsonValue::make_bool(false));
    r.value = std::move(cleaned);
    r.ok = true;
    r.changed = true;
    return r;
}

struct ScriptListEdit {
    bool ok = false;
    int index = -1;      // neuer Auswahl-Index
    std::string error;
};

// Einfügen an `at` (wie XP vor der Auswahl). Ohne gültige Auswahl wird die
// übliche Einfügeposition benutzt (vor „089 - Main“).
inline ScriptListEdit script_paste(JsonValue& root, const JsonValue& entry, int at) {
    ScriptListEdit r;
    JsonValue* list = script_document_list(root, true);
    if (!list) { r.error = "Das Dokument hat keine Scriptliste."; return r; }
    const ScriptEdit prepared = script_copy_prepare(root, entry);
    if (!prepared.ok) { r.error = prepared.error; return r; }
    const std::size_t pos = script_insert_position(*list, at);
    list->arr.insert(list->arr.begin() + static_cast<std::ptrdiff_t>(pos), prepared.value);
    r.ok = true;
    r.index = static_cast<int>(pos);
    return r;
}

inline ScriptListEdit script_duplicate(JsonValue& root, int index) {
    ScriptListEdit r;
    JsonValue* list = script_document_list(root);
    if (!list) { r.error = "Das Dokument hat keine Scriptliste."; return r; }
    if (index < 0 || static_cast<std::size_t>(index) >= list->arr.size()) {
        r.error = "Es ist kein Script ausgewählt."; return r;
    }
    // Die Kopie steht direkt HINTER dem Original (nicht davor wie „Neu“).
    const JsonValue copy = list->arr[static_cast<std::size_t>(index)];
    const ScriptEdit prepared = script_copy_prepare(root, copy);
    if (!prepared.ok) { r.error = prepared.error; return r; }
    const std::size_t pos = static_cast<std::size_t>(index) + 1;
    list->arr.insert(list->arr.begin() + static_cast<std::ptrdiff_t>(pos), prepared.value);
    r.ok = true;
    r.index = static_cast<int>(pos);
    return r;
}

// Reihenfolge ändern: `to` ist der gewünschte END-Index. Kein Eintrag wird
// inhaltlich verändert, insbesondere bleiben xp_default und autoload erhalten.
inline ScriptListEdit script_move(JsonValue& root, int from, int to) {
    ScriptListEdit r;
    JsonValue* list = script_document_list(root);
    if (!list) { r.error = "Das Dokument hat keine Scriptliste."; return r; }
    const int count = static_cast<int>(list->arr.size());
    if (from < 0 || from >= count || to < 0 || to >= count) {
        r.error = "Die Verschiebung liegt außerhalb der Scriptliste."; return r;
    }
    if (from == to) { r.ok = true; r.index = from; return r; }
    JsonValue moved = std::move(list->arr[static_cast<std::size_t>(from)]);
    list->arr.erase(list->arr.begin() + from);
    list->arr.insert(list->arr.begin() + to, std::move(moved));
    r.ok = true;
    r.index = to;
    return r;
}

// Zielzeile für eine Drag-Bewegung: ausserhalb der Liste wird nicht umgehängt.
inline int script_drop_target(int count, int row, bool inside) {
    if (!inside || count <= 0 || row < 0 || row >= count) return -1;
    return row;
}

} // namespace rune::editor
