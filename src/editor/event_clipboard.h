#pragma once
// ============================================================================
//  B4: Event-Zwischenablage für das Rechtsklick-Kontextmenü auf der Karte.
//
//  Kopieren legt eine tiefe JSON-Kopie eines Events ab; Einfügen erzeugt daraus
//  ein NEUES Event mit freier ID, freiem Namen und der Zielposition. Seiten,
//  Bedingungen und Befehlslisten bleiben unverändert erhalten. Die Quelle darf
//  eine andere Karte sein - deshalb wird nichts aus der Quellkarte referenziert,
//  sondern nur das kopierte JSON plus die Zielkarte (für ID/Namen) benutzt.
//
//  Ohne Win32; kopflos geprüft in tools/json_test.cpp. Die Menü-Verdrahtung
//  lebt in editor_main.cpp (show_view_context / ctx_event).
// ============================================================================

#include "editor/event_form.h"

#include <cmath>
#include <string>

namespace rune::editor {

// Eine Event-Zwischenablage. `event` ist ein leeres Objekt, solange nichts
// kopiert wurde; ein gültiger Inhalt ist immer ein Event-Objekt mit "pages".
struct EventClipboard {
    JsonValue event = JsonValue::make_obj();
    bool has_value() const { return event.is_obj() && event.find("pages") != nullptr; }
    void clear() { event = JsonValue::make_obj(); }
};

// Kopiert ein Event tief in die Ablage. Ungültige Einträge (kein Objekt, keine
// Seitenliste) werden abgelehnt, damit später nichts Halbgares eingefügt wird.
inline bool event_clipboard_copy(EventClipboard& clipboard, const JsonValue& event) {
    if (!event.is_obj()) return false;
    const JsonValue* pages = event.find("pages");
    if (!pages || !pages->is_arr()) return false;
    clipboard.event = event;   // JsonValue-Kopie ist tief
    return true;
}

// Bereitet das Einfügen vor: neue ID, freier Name, Zielposition. Der Rest des
// Events (Seiten, Bedingungen, Befehle, Zusatzfelder) bleibt unangetastet.
// `root` ist die Zielkarte; nullptr erlaubt das Vorbereiten ohne Namensabgleich.
inline EventEdit event_paste_prepare(const JsonValue& copied, int new_id,
                                     const JsonValue* root, double x, double z) {
    if (!copied.is_obj())
        return event_failure(copied, "event", "Die Zwischenablage enthält kein gültiges Event.");
    const JsonValue* pages = copied.find("pages");
    if (!pages || !pages->is_arr())
        return event_failure(copied, "pages", "Das kopierte Event hat keine Seitenliste.");
    if (new_id <= 0)
        return event_failure(copied, "id", "Für die Kopie ist keine gültige Event-ID verfügbar.");
    for (const char* key : {"id", "name", "x", "z"})
        if (!event_unique(copied, key))
            return event_failure(copied, key, "Ein für die Kopie benötigter Schlüssel ist mehrfach vorhanden.");
    const JsonValue* n = copied.find("name");
    if (n && !n->is_null() && !n->is_str())
        return event_failure(copied, "name", "Der Name ist kein Text; die Kopie würde Daten verlieren.");
    if (!std::isfinite(x) || !std::isfinite(z) || std::fabs(x) > 1000000.0 || std::fabs(z) > 1000000.0)
        return event_failure(copied, "x", "Die Zielposition ist nicht darstellbar.");
    EventEdit r;
    r.value = copied;
    r.value.set("id", JsonValue::make_integer(std::to_string(new_id)));
    const std::string base = n && n->is_str() ? n->str : "Event";
    r.value.set("name", JsonValue::make_str(root ? event_available_name(*root, base) : base));
    r.value.set("x", JsonValue::make_num(x, false));
    r.value.set("z", JsonValue::make_num(z, false));
    r.changed = true;
    return r;
}

} // namespace rune::editor
