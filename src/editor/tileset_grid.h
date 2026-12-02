#pragma once
// ============================================================================
//  B7: XP-Tileset-Raster, Autotiles und Terrain-Felder.
//
//  Reine Rechnung ohne Win32, damit CI sie portabel prüfen kann
//  (tools/tileset_test.cpp). Der Tileset-Editor (F7) zeigt damit eine echte
//  Grafikvorschau im XP-Raster statt nur einer Texturliste.
//
//  XP-Regeln, die hier stehen:
//    * Ein Tileset-Bild ist 8 Kacheln breit (256 px bei 32 px Kacheln). Die
//      Höhe ist ein Vielfaches der Kachelgröße.
//    * Kachel-IDs laufen zeilenweise: id = reihe * 8 + spalte. XP zählt ab 0;
//      0 ist die leere Kachel ("kein Tile"), die erste echte Kachel ist 384
//      im Tilemap-Datenstrom - die-editorseitige Bildposition bleibt aber
//      der Index im Raster.
//    * Autotiles stehen in einem eigenen Bereich: 7 Plätze (XP: autotile_names
//      mit 7 Einträgen), jeder 48 Frames groß. Ein Autotile-Frame ist ein
//      2x2-Block aus Halbkacheln; die Nachbarschaft (4 Seiten) wählt einen
//      von 16 Zuständen.
//    * Terrain-Tags (0..7) liegen je Kachel und stecken in den Kartendaten.
//      Sie sind unabhängig vom Bild - dieselbe Grafik kann anderes Terrain
//      tragen.
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace rune::editor {

// XP: ein Tileset-Bild ist immer 8 Spalten breit.
inline constexpr int TILESET_COLUMNS = 8;
inline constexpr int TILESET_AUTOTILE_SLOTS = 7;
inline constexpr int TILESET_AUTOTILE_FRAMES = 48;
inline constexpr int TILESET_TERRAIN_TAGS = 8;
// XP-Tilemap: die erste Bildkachel hat im Datenstrom die ID 384.
inline constexpr int TILEMAP_TILE_OFFSET = 384;

struct TilesetRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool valid = false;
};

// Bildgröße aus Kachelgröße und Zeilenzahl. `rows` ist die Zahl der
// Kachelzeilen im Bild (mindestens 1).
inline int tileset_image_width(int tile_size) {
    return tile_size > 0 ? tile_size * TILESET_COLUMNS : 0;
}

inline int tileset_rows_for_height(int image_height, int tile_size) {
    if (tile_size <= 0 || image_height <= 0) return 0;
    return image_height / tile_size;
}

// Zahl der Kacheln im Bild (8 Spalten x Zeilen).
inline int tileset_tile_count(int image_height, int tile_size) {
    return tileset_rows_for_height(image_height, tile_size) * TILESET_COLUMNS;
}

// Ist eine Bildgröße ein gültiges XP-Tileset? Breite genau 8 Kacheln, Höhe ein
// Vielfaches der Kachelgröße. Ein Bild mit Restzeile wird abgelehnt, damit die
// Vorschau keine halbe Kachel zeigt.
inline bool tileset_image_valid(int image_width, int image_height, int tile_size) {
    if (tile_size <= 0 || image_width <= 0 || image_height <= 0) return false;
    return image_width == tileset_image_width(tile_size) && image_height % tile_size == 0;
}

// Ausschnitt einer Kachel im Bild (Pixelkoordinaten, oben links).
inline TilesetRect tileset_tile_rect(int index, int tile_size, int image_height) {
    TilesetRect r;
    const int count = tileset_tile_count(image_height, tile_size);
    if (tile_size <= 0 || index < 0 || index >= count) return r;
    r.x = (index % TILESET_COLUMNS) * tile_size;
    r.y = (index / TILESET_COLUMNS) * tile_size;
    r.w = tile_size;
    r.h = tile_size;
    r.valid = true;
    return r;
}

// Kachelindex unter einem Bildpunkt (-1 außerhalb). Die Vorschau wählt damit
// per Klick eine Kachel.
inline int tileset_tile_at(int px, int py, int tile_size, int image_height) {
    if (tile_size <= 0 || px < 0 || py < 0) return -1;
    if (px >= tileset_image_width(tile_size) || py >= image_height) return -1;
    const int rows = tileset_rows_for_height(image_height, tile_size);
    const int col = px / tile_size;
    const int row = py / tile_size;
    if (row >= rows) return -1;
    return row * TILESET_COLUMNS + col;
}

// ID im XP-Tilemap-Datenstrom (Bildkacheln beginnen bei 384).
inline int tileset_tilemap_id(int index) {
    return index >= 0 ? index + TILEMAP_TILE_OFFSET : 0;
}

inline int tileset_index_from_tilemap(int tilemap_id) {
    return tilemap_id >= TILEMAP_TILE_OFFSET ? tilemap_id - TILEMAP_TILE_OFFSET : -1;
}

// ---- Autotiles -------------------------------------------------------------

// Ein Autotile-Platz belegt im Bild einen Block von 2x3 Kacheln (XP: 64x96 bei
// 32 px). Die Frames laufen darin zeilenweise; 48 Frames passen in 8 Spalten
// x 6 Zeilen von Halbkacheln. Für die Vorschau reicht der Ausschnitt des
// jeweiligen Frames.
inline TilesetRect tileset_autotile_rect(int slot, int frame, int tile_size, int image_height) {
    TilesetRect r;
    if (tile_size <= 0 || slot < 0 || slot >= TILESET_AUTOTILE_SLOTS) return r;
    if (frame < 0 || frame >= TILESET_AUTOTILE_FRAMES) return r;
    // Jeder Platz ist 2 Kacheln breit und 3 Kacheln hoch, die Plätze stehen
    // nebeneinander in den ersten drei Zeilen des Bildes.
    const int block_w = tile_size * 2;
    const int block_h = tile_size * 3;
    const int slots_per_row = std::max(1, tileset_image_width(tile_size) / block_w);
    const int sx = (slot % slots_per_row) * block_w;
    const int sy = (slot / slots_per_row) * block_h;
    if (sy + block_h > image_height) return r;
    // Frame-Raster innerhalb des Blocks: 4 Spalten x 12 Zeilen Halbkacheln.
    const int half = tile_size / 2;
    if (half <= 0) return r;
    const int cols = 4;
    r.x = sx + (frame % cols) * half;
    r.y = sy + (frame / cols) * half;
    r.w = tile_size;
    r.h = tile_size;
    // Der Frame muss ganz im Block liegen.
    if (r.x + r.w > sx + block_w || r.y + r.h > sy + block_h) return r;
    r.valid = true;
    return r;
}

// Nachbarschaftsbits wie XP: bit0 = oben, bit1 = rechts, bit2 = unten,
// bit3 = links. Ein gesetztes Bit heißt "gleiches Autotile daneben".
inline int tileset_autotile_mask(bool up, bool right, bool down, bool left) {
    return (up ? 1 : 0) | (right ? 2 : 0) | (down ? 4 : 0) | (left ? 8 : 0);
}

// Frame-Index eines Autotiles für eine Nachbarschaft (0..15). XP legt die
// 16 Zustände in dieser Reihenfolge in den ersten 16 Frames ab.
inline int tileset_autotile_frame(int mask) {
    return mask >= 0 && mask < 16 ? mask : 0;
}

// ---- Terrain-Tags ----------------------------------------------------------

inline bool tileset_terrain_valid(int tag) { return tag >= 0 && tag < TILESET_TERRAIN_TAGS; }

// Terrain-Tags je Kachel. Fehlende Einträge sind 0 (XP-Standard: kein Tag).
struct TilesetTerrain {
    std::vector<int> tags;   // index = Kachelindex im Raster

    int at(int index) const {
        if (index < 0 || index >= static_cast<int>(tags.size())) return 0;
        const int tag = tags[static_cast<std::size_t>(index)];
        return tileset_terrain_valid(tag) ? tag : 0;
    }

    bool set(int index, int tag) {
        if (index < 0 || !tileset_terrain_valid(tag)) return false;
        if (index >= static_cast<int>(tags.size())) tags.resize(static_cast<std::size_t>(index) + 1, 0);
        tags[static_cast<std::size_t>(index)] = tag;
        return true;
    }

    // Nur so viele Einträge speichern, wie das Bild Kacheln hat - und den
    // abschließenden Nullschwanz kappen, damit die Daten klein bleiben.
    std::vector<int> trimmed(int tile_count) const {
        const int n = std::max(0, std::min(tile_count, static_cast<int>(tags.size())));
        std::vector<int> out(tags.begin(), tags.begin() + n);
        while (!out.empty() && out.back() == 0) out.pop_back();
        return out;
    }
};

// ---- Vorschau-Layout -------------------------------------------------------

// Die Vorschau zeigt das Bild aufrecht in einem festen Fenster. Damit eine
// 32-px-Kachel nicht zu winzig wird, wird ganzzahlig hochskaliert (mindestens
// 1x), und nach oben begrenzt, damit ein großes Tileset ins Fenster passt.
inline int tileset_preview_scale(int image_width, int image_height, int view_w, int view_h) {
    if (image_width <= 0 || image_height <= 0 || view_w <= 0 || view_h <= 0) return 1;
    const int fit_w = view_w / image_width;
    const int fit_h = view_h / image_height;
    const int fit = std::min(fit_w, fit_h);
    return std::clamp(fit, 1, 4);
}

// Zielrechteck der Vorschau (zentriert im Fenster).
inline TilesetRect tileset_preview_rect(int image_width, int image_height,
                                        int view_w, int view_h, int scale) {
    TilesetRect r;
    if (image_width <= 0 || image_height <= 0 || scale <= 0) return r;
    r.w = image_width * scale;
    r.h = image_height * scale;
    r.x = std::max(0, (view_w - r.w) / 2);
    r.y = std::max(0, (view_h - r.h) / 2);
    r.valid = true;
    return r;
}

// Kachelindex unter einem Punkt in der Vorschau (-1 außerhalb).
inline int tileset_preview_hit(int px, int py, const TilesetRect& view, int scale,
                               int tile_size, int image_height) {
    if (!view.valid || scale <= 0) return -1;
    const int lx = (px - view.x) / scale;
    const int ly = (py - view.y) / scale;
    if (px < view.x || py < view.y) return -1;
    return tileset_tile_at(lx, ly, tile_size, image_height);
}

} // namespace rune::editor
