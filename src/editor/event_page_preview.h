#pragma once
// ============================================================================
//  B4: Seitenvorschau für den Event-Editor (F6).
//
//  Rendert eine Event-Seite als lesbare Zeile: Nummer, Trigger und die
//  Bedingungen (Schalter mit an/aus, Variable mit Vergleich und Wert,
//  Self-Switch mit Buchstabe und an/aus). Ohne Win32; kopflos geprüft in
//  tools/json_test.cpp. Die F6-Seitenliste (ev_refresh_pages) nutzt sie.
// ============================================================================

#include "editor/event_form.h"

#include <string>

namespace rune::editor {

// Deutsche Trigger-Namen in Reihenfolge von EVENT_TRIGGERS.
inline const char* event_trigger_label(int trigger) {
    switch (trigger) {
        case 0: return "Aktion";
        case 1: return "Berührung";
        case 2: return "Automatisch";
        case 3: return "Parallel";
        default: return "Trigger?";
    }
}

// B4: Trigger als Icon statt Text. Liefert einen stabilen Icon-Index in
// Reihenfolge der EVENT_TRIGGERS (0 Aktion, 1 Berührung, 2 Automatisch,
// 3 Parallel); unbekannte Trigger fallen auf Aktion (0) zurück. Die F6-
// Seitenliste zeichnet das Icon vor die Zeile (ev_trigger_icon_bitmap).
inline int event_trigger_icon(int trigger) {
    switch (trigger) {
        case 1: return 1;
        case 2: return 2;
        case 3: return 3;
        default: return 0;
    }
}

// an/aus für einen Bedingungswert. event_bool_view liefert 0 = true (an),
// 1 = false (aus), -1 = ungültig/nicht darstellbar.
inline const char* event_condition_on_off(int value) {
    return value == 0 ? "an" : (value == 1 ? "aus" : "?");
}

// Liesbare Vorschauzeile einer Seite. `index` ist 0-basiert; die Anzeige
// beginnt bei "Seite 1". Ungültige/implizite Seiten werden gekennzeichnet.
inline std::string event_page_preview(const JsonValue& event, size_t index) {
    std::string line = "Seite " + std::to_string(index + 1);
    const JsonValue* page = event_page_view(event, index);
    if (!page) return line + "  [ungültiger Eintrag]";
    if (event_legacy_page(event)) return line + "  [implizit / Altformat]";

    const int trigger = event_unique(*page, "trigger")
        ? event_choice_view(page->find("trigger"), EVENT_TRIGGERS, 4, 0) : -1;
    line += "  [" + std::string(event_trigger_label(trigger)) + "]";

    const JsonValue* cond = page->find("conditions");
    if (!cond || cond->is_null()) return line + "  [immer]";
    if (!cond->is_obj()) return line + "  [Bedingungen ungültig]";

    const JsonValue* sw = cond->find("switch");
    const JsonValue* va = cond->find("variable");
    const JsonValue* ss = cond->find("self_switch");
    bool any = false;
    if (sw && sw->is_obj()) {
        const int value = event_unique(*sw, "value") ? event_bool_view(sw->find("value"), 1) : -1;
        line += "  [Schalter '" + event_string_view(sw->find("name")) + "' " +
                event_condition_on_off(value) + "]";
        any = true;
    }
    if (va && va->is_obj()) {
        const int op = event_unique(*va, "op") ? event_choice_view(va->find("op"), EVENT_OPS, 6, -1) : -1;
        const std::string op_text = op >= 0 && op < 6 ? EVENT_OPS[op] : "?";
        line += "  [Var '" + event_string_view(va->find("name")) + "' " + op_text + " " +
                event_number_view(va->find("value"), "0") + "]";
        any = true;
    }
    if (ss && ss->is_obj()) {
        const JsonValue* l = ss->find("letter");
        const std::string letter = l && l->is_str() && l->str.size() == 1 ? l->str : "?";
        const int value = event_unique(*ss, "value") ? event_bool_view(ss->find("value"), 1) : -1;
        line += "  [Self-Switch '" + letter + "' " + event_condition_on_off(value) + "]";
        any = true;
    }
    if (!any) line += "  [immer/weitere Bedingungen]";
    return line;
}

} // namespace rune::editor
