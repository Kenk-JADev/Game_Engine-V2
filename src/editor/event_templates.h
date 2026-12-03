#pragma once
// ============================================================================
//  XP-Arbeitsablauf: neue Events aus kleinen, direkt bearbeitbaren Vorlagen.
//
//  Die Vorlagen erzeugen kanonische Seiten/Befehle (keine Skript-Hooks und
//  keine versteckte Zweitlogik). Truhe, Tür und Schalter zeigen zugleich das
//  XP-Muster "Aktion -> Self-Switch A -> bedingte zweite Seite".
//
//  Reine JSON-Logik ohne Win32; geprüft in tools/json_test.cpp.
// ============================================================================

#include "editor/event_form.h"

#include <cmath>
#include <initializer_list>
#include <string>

namespace rune::editor {

enum class EventTemplateKind { Blank = 0, Message = 1, Chest = 2, Door = 3, Switch = 4 };

inline const char* event_template_label(EventTemplateKind kind) {
    switch (kind) {
    case EventTemplateKind::Message: return "Text-NPC";
    case EventTemplateKind::Chest:   return "Truhe";
    case EventTemplateKind::Door:    return "Tür";
    case EventTemplateKind::Switch:  return "Schalter";
    case EventTemplateKind::Blank:   break;
    }
    return "Leeres Event";
}

inline JsonValue event_template_page(const char* trigger = "action") {
    JsonValue page = JsonValue::make_obj();
    page.set("conditions", JsonValue::make_obj());
    page.set("trigger", JsonValue::make_str(trigger));
    page.set("commands", JsonValue::make_arr());
    return page;
}

inline JsonValue event_template_text(std::initializer_list<const char*> lines) {
    JsonValue command = JsonValue::make_obj();
    command.set("cmd", JsonValue::make_str("text"));
    JsonValue text = JsonValue::make_arr();
    for (const char* line : lines) text.arr.push_back(JsonValue::make_str(line));
    command.set("lines", std::move(text));
    return command;
}

inline JsonValue event_template_self_switch(bool value) {
    JsonValue command = JsonValue::make_obj();
    command.set("cmd", JsonValue::make_str("self_switch"));
    command.set("letter", JsonValue::make_str("A"));
    command.set("value", JsonValue::make_bool(value));
    return command;
}

inline JsonValue event_template_condition_self_a() {
    JsonValue self = JsonValue::make_obj();
    self.set("letter", JsonValue::make_str("A"));
    self.set("value", JsonValue::make_bool(true));
    JsonValue conditions = JsonValue::make_obj();
    conditions.set("self_switch", std::move(self));
    return conditions;
}

// Erzeugt nur das neue Event; die Win32-Schicht fügt es nach erfolgreicher
// Vorbereitung in einem Undo-Schritt ein. Die Karte bleibt unverändert.
inline EventEdit event_template_prepare(const JsonValue& map, EventTemplateKind kind,
                                        double x, double z) {
    const int template_id = static_cast<int>(kind);
    if (template_id < static_cast<int>(EventTemplateKind::Blank) ||
        template_id > static_cast<int>(EventTemplateKind::Switch))
        return event_failure(map, "event", "Unbekannte Event-Vorlage.");
    if (!map.is_obj() || !event_unique(map, "events"))
        return event_failure(map, "events", "events ist ungültig oder mehrfach vorhanden.");
    const JsonValue* events = map.find("events");
    if (events && !events->is_arr())
        return event_failure(map, "events", "events ist keine Liste; die Altdaten bleiben erhalten.");
    if (!std::isfinite(x) || !std::isfinite(z) || std::fabs(x) > 1000000.0 || std::fabs(z) > 1000000.0)
        return event_failure(map, "x", "Die Position des neuen Events ist nicht darstellbar.");
    const int id = event_next_id(map);
    if (id <= 0) return event_failure(map, "events", "Keine freie Event-ID gefunden.");

    EventEdit result;
    result.value = JsonValue::make_obj();
    result.value.set("id", JsonValue::make_integer(std::to_string(id)));
    const std::string base = kind == EventTemplateKind::Blank
        ? "Event " + std::to_string(id) : event_template_label(kind);
    result.value.set("name", JsonValue::make_str(event_available_name(map, base)));
    result.value.set("x", JsonValue::make_num(x, false));
    result.value.set("z", JsonValue::make_num(z, false));
    result.value.set("radius", JsonValue::make_num(2.0, false));

    JsonValue first = event_template_page();
    switch (kind) {
    case EventTemplateKind::Message:
        first.find("commands")->arr.push_back(event_template_text({
            "Hallo, Reisender!", "Diesen Text im Event-Editor anpassen."}));
        break;
    case EventTemplateKind::Chest: {
        JsonValue* commands = first.find("commands");
        commands->arr.push_back(event_template_text({"Du öffnest die Truhe.", "Du erhältst einen Heiltrank."}));
        JsonValue item = JsonValue::make_obj();
        item.set("cmd", JsonValue::make_str("item"));
        item.set("name", JsonValue::make_str("heiltrank"));
        item.set("count", JsonValue::make_integer("1"));
        commands->arr.push_back(std::move(item));
        commands->arr.push_back(event_template_self_switch(true));
        break;
    }
    case EventTemplateKind::Door:
        first.find("commands")->arr.push_back(event_template_text({"Die Tür öffnet sich."}));
        first.find("commands")->arr.push_back(event_template_self_switch(true));
        break;
    case EventTemplateKind::Switch:
        first.find("commands")->arr.push_back(event_template_text({"Der Schalter klickt."}));
        first.find("commands")->arr.push_back(event_template_self_switch(true));
        break;
    case EventTemplateKind::Blank:
        break;
    }

    JsonValue pages = JsonValue::make_arr();
    pages.arr.push_back(std::move(first));
    if (kind == EventTemplateKind::Chest || kind == EventTemplateKind::Door ||
        kind == EventTemplateKind::Switch) {
        JsonValue second = event_template_page();
        second.set("conditions", event_template_condition_self_a());
        if (kind == EventTemplateKind::Chest)
            second.find("commands")->arr.push_back(event_template_text({"Die Truhe ist leer."}));
        else if (kind == EventTemplateKind::Switch)
            second.find("commands")->arr.push_back(event_template_text({"Der Schalter ist aktiviert."}));
        pages.arr.push_back(std::move(second));
    }
    result.value.set("pages", std::move(pages));
    result.changed = true;
    return result;
}

} // namespace rune::editor
