#pragma once
// ============================================================================
//  Zwischenablage für das XP-Auswahlwerkzeug (3D-Karte).
//
//  Kopiert werden Objekte und Event-Marker eines Bereichs als tiefe JSON-
//  Kopien. NPCs bleiben bewusst außen vor: Sie haben keine stabile ID wie
//  Events, und ein still duplizierter Name wäre in Skripten mehrdeutig.
//  Beim Einfügen wird die Anordnung um den Kartenpunkt erhalten; Events
//  bekommen eine freie ID und einen freien Namen (wie beim Einzel-Einfügen).
//
//  Portabel, ohne Win32; geprüft in tools/json_test.cpp.
// ============================================================================

#include "editor/event_clipboard.h"
#include "editor/map_interaction.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace rune::editor {

struct MapAreaClipboard {
    JsonValue objects = JsonValue::make_arr();
    std::vector<JsonValue> events;

    bool has_value() const {
        return (objects.is_arr() && !objects.arr.empty()) || !events.empty();
    }
    void clear() {
        objects = JsonValue::make_arr();
        events.clear();
    }
    int count() const {
        return static_cast<int>((objects.is_arr() ? objects.arr.size() : 0) + events.size());
    }
};

inline bool map_area_clipboard_xy(const JsonValue& item, double& x, double& z) {
    if (!item.is_obj() || !map_field_unique(item, "x") || !map_field_unique(item, "z")) return false;
    const JsonValue* xv = item.find("x");
    const JsonValue* zv = item.find("z");
    if (!xv || !zv || !xv->is_num() || !zv->is_num()) return false;
    x = xv->number();
    z = zv->number();
    return std::isfinite(x) && std::isfinite(z) &&
           std::fabs(x) <= 1000000.0 && std::fabs(z) <= 1000000.0;
}

inline bool map_area_copy(MapAreaClipboard& clipboard, const JsonValue& map,
                          const MapAreaSelection& selection) {
    MapAreaClipboard next;
    const JsonValue* objects = map.find("objects");
    if (!selection.objects.empty() && (!objects || !objects->is_arr())) return false;
    if (objects && objects->is_arr()) {
        for (int index : selection.objects) {
            if (index < 0 || static_cast<std::size_t>(index) >= objects->arr.size()) return false;
            const JsonValue& item = objects->arr[static_cast<std::size_t>(index)];
            double x = 0.0, z = 0.0;
            if (!map_area_clipboard_xy(item, x, z)) return false;
            next.objects.arr.push_back(item);
        }
    }
    for (const MapAreaMarkerRef& marker : selection.markers) {
        if (marker.kind != MapMarkerKind::Event) continue;
        const JsonValue* item = map_marker_item(map, marker.kind, marker.index);
        if (!item) return false;
        EventClipboard single;
        if (!event_clipboard_copy(single, *item)) return false;
        next.events.push_back(single.event);
    }
    if (!next.has_value()) return false;
    clipboard = std::move(next);
    return true;
}

// Gemeinsamer Anker für Objekte UND Events. Bei einer reinen Event-Kopie ist
// das deren eigener Bereich; Events landen deshalb nicht alle auf dem Cursor.
inline bool map_area_paste_center(const MapAreaClipboard& clipboard, double& out_x, double& out_z) {
    if (!clipboard.has_value() || !clipboard.objects.is_arr()) return false;
    double min_x = 0.0, max_x = 0.0, min_z = 0.0, max_z = 0.0;
    bool first = true;
    const auto include = [&](const JsonValue& item) {
        double x = 0.0, z = 0.0;
        if (!map_area_clipboard_xy(item, x, z)) return false;
        if (first) {
            min_x = max_x = x;
            min_z = max_z = z;
            first = false;
        } else {
            min_x = std::min(min_x, x);
            max_x = std::max(max_x, x);
            min_z = std::min(min_z, z);
            max_z = std::max(max_z, z);
        }
        return true;
    };
    for (const JsonValue& item : clipboard.objects.arr)
        if (!include(item)) return false;
    for (const JsonValue& item : clipboard.events)
        if (!include(item)) return false;
    if (first) return false;
    out_x = (min_x + max_x) * 0.5;
    out_z = (min_z + max_z) * 0.5;
    return std::isfinite(out_x) && std::isfinite(out_z);
}

struct MapAreaPasteResult {
    int objects = 0;
    int events = 0;
    bool ok = false;
};

inline MapAreaPasteResult map_area_paste(JsonValue& map, const MapAreaClipboard& clipboard,
                                         double target_x, double target_z) {
    MapAreaPasteResult result;
    if (!clipboard.has_value() || !clipboard.objects.is_arr() || !map.is_obj() ||
        !std::isfinite(target_x) || !std::isfinite(target_z) ||
        std::fabs(target_x) > 1000000.0 || std::fabs(target_z) > 1000000.0) return result;

    const bool need_objects = !clipboard.objects.arr.empty();
    const bool need_events = !clipboard.events.empty();
    if ((need_objects && !map_field_unique(map, "objects")) ||
        (need_events && !map_field_unique(map, "events"))) return result;

    double old_x = 0.0, old_z = 0.0;
    if (!map_area_paste_center(clipboard, old_x, old_z)) return result;
    const double dx = target_x - old_x;
    const double dz = target_z - old_z;
    if (!std::isfinite(dx) || !std::isfinite(dz)) return result;

    // Starke Fehlergarantie: Sämtliche Listen, IDs und Namen entstehen auf
    // einer Kopie. Erst nach vollständiger Prüfung ersetzt sie die Karte.
    JsonValue next = map;
    const auto ensure_list = [](JsonValue& root, const char* key) -> JsonValue* {
        JsonValue* list = root.find(key);
        if (list) return list->is_arr() ? list : nullptr;
        return &root.set(key, JsonValue::make_arr());
    };
    JsonValue* object_list = need_objects ? ensure_list(next, "objects") : nullptr;
    JsonValue* event_list = need_events ? ensure_list(next, "events") : nullptr;
    if ((need_objects && !object_list) || (need_events && !event_list)) return result;

    std::vector<JsonValue> prepared_objects;
    for (const JsonValue& item : clipboard.objects.arr) {
        double x = 0.0, z = 0.0;
        if (!map_area_clipboard_xy(item, x, z)) return {};
        const double nx = x + dx, nz = z + dz;
        if (!std::isfinite(nx) || !std::isfinite(nz) ||
            std::fabs(nx) > 1000000.0 || std::fabs(nz) > 1000000.0) return {};
        JsonValue copy = item;
        copy.set("x", JsonValue::make_num(nx, false));
        copy.set("z", JsonValue::make_num(nz, false));
        prepared_objects.push_back(std::move(copy));
    }

    // Bereits vorbereitete Events stehen in `next`: Dadurch sieht der nächste
    // Durchlauf deren IDs und Namen und vergibt keine Duplikate.
    for (const JsonValue& event : clipboard.events) {
        double x = 0.0, z = 0.0;
        if (!map_area_clipboard_xy(event, x, z)) return {};
        const int id = event_next_id(next);
        if (id <= 0) return {};
        EventEdit edit = event_paste_prepare(event, id, &next, x + dx, z + dz);
        if (!edit.ok) return {};
        event_list->arr.push_back(std::move(edit.value));
        ++result.events;
    }
    for (JsonValue& item : prepared_objects) {
        object_list->arr.push_back(std::move(item));
        ++result.objects;
    }
    result.ok = result.objects > 0 || result.events > 0;
    if (result.ok) map = std::move(next);
    return result;
}

} // namespace rune::editor
