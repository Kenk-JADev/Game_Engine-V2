#pragma once
// Tileset-Formular auf einer Kopie vorbereiten. Eine reine Texturänderung
// darf ein unberührtes, möglicherweise extrem großes tile nicht ersetzen.
#include "editor/map_props_form.h"

#include <cmath>
#include <cstddef>
#include <string>

namespace rune::editor {

// Zeilen bleiben auch bei ungültigen Altdaten an ihren Originalindex im
// JSON gebunden; das UI darf nicht mit Indizes einer gefilterten Liste löschen.
struct SplatListRow {
    std::size_t original_index = 0;
    bool valid = false;
    world::SplatRect splat;
};

struct SplatListModel {
    std::vector<SplatListRow> rows;
    std::size_t omitted = 0;
};

inline SplatListModel splat_list_model(const JsonValue* list) {
    SplatListModel model;
    if (!list || !list->is_arr()) return model;
    const std::size_t count = std::min(list->arr.size(), world::TERRAIN_MAX_SPLATS);
    model.rows.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        SplatListRow row;
        row.original_index = i;
        row.valid = preview_splat(list->arr[i], row.splat);
        model.rows.push_back(std::move(row));
    }
    model.omitted = list->arr.size() - count;
    return model;
}

enum class SplatDeleteState { Unavailable, Ready, NeedsConfirmation };

// Ausschließlich sichtbare Originalindizes zulassen, nicht den Sentinel oder
// einen mehrdeutigen JSON-Pfad. Die Prüfung und die Mutation arbeiten auf dem
// aktuellen Baum, sodass nach einer Rückfrage kein alter JSON-Zeiger lebt.
inline SplatDeleteState splat_delete_state(const JsonValue& root, std::ptrdiff_t original) {
    if (original < 0 || static_cast<std::size_t>(original) >= world::TERRAIN_MAX_SPLATS ||
        !root.is_obj() || !preview_unique(root, "terrain")) return SplatDeleteState::Unavailable;
    const JsonValue* terrain = root.find("terrain");
    if (!terrain || !terrain->is_obj() || !preview_unique(*terrain, "splats"))
        return SplatDeleteState::Unavailable;
    const JsonValue* list = terrain->find("splats");
    if (!list || !list->is_arr() || static_cast<std::size_t>(original) >= list->arr.size())
        return SplatDeleteState::Unavailable;
    world::SplatRect splat;
    return preview_splat(list->arr[static_cast<std::size_t>(original)], splat)
        ? SplatDeleteState::Ready : SplatDeleteState::NeedsConfirmation;
}

inline bool splat_delete_apply(JsonValue& root, std::ptrdiff_t original, bool confirmed_invalid) {
    const SplatDeleteState state = splat_delete_state(root, original);
    if (state == SplatDeleteState::Unavailable ||
        (state == SplatDeleteState::NeedsConfirmation && !confirmed_invalid)) return false;
    JsonValue* list = root.find("terrain")->find("splats");
    list->arr.erase(list->arr.begin() + original);
    // Eine absichtlich vorhandene Liste bleibt auch nach dem letzten Löschen
    // erhalten; nur die ausgewählte Zeile wurde bearbeitet.
    return true;
}

struct TileFormEdit {
    bool ok = true;
    bool changed = false;
    bool replaces_invalid = false;
    std::string error;
    JsonValue value;
};

// B7: `blend_before`/`blend_after` sind die Übergangsbreite in Metern. Beide
// leer (Standard) heißt "nicht angefasst" - alte Aufrufer bleiben unverändert.
inline TileFormEdit tile_form_prepare(const JsonValue* old, const std::string& texture_before,
                                      const std::string& texture_after, const std::string& tile_before,
                                      const std::string& tile_after,
                                      const std::string& blend_before = std::string(),
                                      const std::string& blend_after = std::string()) {
    TileFormEdit edit;
    const bool texture_changed = texture_before != texture_after;
    const bool tile_changed = tile_before != tile_after;
    const bool blend_changed = !blend_after.empty() && blend_before != blend_after;
    if (texture_changed && !world::terrain_valid_texture_name(texture_after)) {
        edit.ok = false; edit.error = "Ungültiger oder zu langer Texturname."; return edit;
    }
    if (old && !old->is_obj()) {
        edit.ok = false; edit.error = "terrain ist kein Objekt; Altdaten bleiben erhalten."; return edit;
    }
    if (!texture_changed && !tile_changed && !blend_changed) return edit;
    const JsonValue* old_texture = old ? old->find("texture") : nullptr;
    const JsonValue* old_tile = old ? old->find("tile") : nullptr;
    const JsonValue* old_blend = old ? old->find("blend") : nullptr;
    if ((texture_changed && old && !preview_unique(*old, "texture")) ||
        (tile_changed && old && !preview_unique(*old, "tile")) ||
        (blend_changed && old && !preview_unique(*old, "blend"))) {
        edit.ok = false; edit.error = "Mehrfach vorhandene texture-/tile-/blend-Schlüssel bleiben geschützt."; return edit;
    }
    double tile = 0.0;
    if (tile_changed && (!map_props_number(tile_after, tile) || !world::terrain_valid_tile(tile))) {
        edit.ok = false; edit.error = "Kachelgröße muss zwischen 0.01 und 10000 liegen."; return edit;
    }
    double blend = 0.0;
    if (blend_changed && (!map_props_number(blend_after, blend) || !std::isfinite(blend) ||
                          blend < 0.0 || blend > static_cast<double>(world::TERRAIN_BLEND_MAX))) {
        edit.ok = false;
        edit.error = "Übergangsbreite muss zwischen 0 und " +
                     std::to_string(static_cast<int>(world::TERRAIN_BLEND_MAX)) + " Metern liegen.";
        return edit;
    }
    edit.replaces_invalid =
        (texture_changed && old_texture && !old_texture->is_null() &&
         (!old_texture->is_str() || !world::terrain_valid_texture_name(old_texture->str))) ||
        (tile_changed && old_tile && !old_tile->is_null() &&
         (!old_tile->is_num() || !world::terrain_valid_tile(old_tile->number()))) ||
        (blend_changed && old_blend && !old_blend->is_null() &&
         (!old_blend->is_num() || !std::isfinite(old_blend->number()) ||
          old_blend->number() < 0.0 ||
          old_blend->number() > static_cast<double>(world::TERRAIN_BLEND_MAX)));
    edit.value = old ? *old : JsonValue::make_obj();
    if (texture_changed) edit.value.set("texture", JsonValue::make_str(texture_after));
    if (tile_changed) edit.value.set("tile", JsonValue::make_num(tile, false));
    if (blend_changed) edit.value.set("blend", JsonValue::make_num(blend, false));
    edit.changed = texture_changed || tile_changed || blend_changed;
    return edit;
}

} // namespace rune::editor
