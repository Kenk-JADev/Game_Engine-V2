// ============================================================================
//  B7: XP-Tileset-Raster, Autotiles, Terrain-Felder und Grafik-Asset-Browser.
//
//  Portabel (kein Win32): CI prüft damit die Rechnung hinter der neuen
//  Grafikvorschau im 8-Spalten-Raster und hinter dem Asset-Browser mit
//  Ordnern, Vorschau und Drag&Drop-Import.
//
//     g++ -std=c++20 -Isrc tools/tileset_test.cpp -o tileset_test
// ============================================================================

#include "editor/asset_catalog.h"
#include "editor/event_command_settings.h"
#include "editor/tileset_grid.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace rune::editor;

static int checks = 0, failures = 0;
static void check(const char* name, bool ok) {
    ++checks;
    if (!ok) ++failures;
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok && std::getenv("GITHUB_ACTIONS"))
        std::printf("::error title=Tileset-und-Asset-Browser::%s\n", name);
}

int main() {
    std::printf("== B7: XP-Tileset-Raster (8 Spalten) ==\n");
    check("ein XP-Tileset ist immer 8 Kacheln breit",
          TILESET_COLUMNS == 8 && tileset_image_width(32) == 256 &&
          tileset_image_width(48) == 384 && tileset_image_width(0) == 0);
    check("Zeilen und Kachelzahl folgen der Bildhöhe",
          tileset_rows_for_height(512, 32) == 16 && tileset_tile_count(512, 32) == 128 &&
          tileset_rows_for_height(500, 32) == 15 && tileset_tile_count(0, 32) == 0);
    check("gültige Bildgrößen sind 8 Kacheln breit und ohne Restzeile",
          tileset_image_valid(256, 512, 32) && tileset_image_valid(256, 32, 32) &&
          !tileset_image_valid(256, 500, 32) && !tileset_image_valid(250, 512, 32) &&
          !tileset_image_valid(256, 512, 0) && !tileset_image_valid(0, 0, 32));

    // Kachel 0 oben links, Kachel 8 beginnt die zweite Zeile.
    const TilesetRect erste = tileset_tile_rect(0, 32, 512);
    const TilesetRect neunte = tileset_tile_rect(8, 32, 512);
    check("Kacheln laufen zeilenweise im 8er-Raster",
          erste.valid && erste.x == 0 && erste.y == 0 && erste.w == 32 && erste.h == 32 &&
          neunte.valid && neunte.x == 0 && neunte.y == 32);
    check("die letzte Kachel liegt unten rechts",
          [&] {
              const TilesetRect letzte = tileset_tile_rect(127, 32, 512);
              return letzte.valid && letzte.x == 224 && letzte.y == 480;
          }());
    check("ungültige Kachelindizes liefern keinen Ausschnitt",
          !tileset_tile_rect(-1, 32, 512).valid && !tileset_tile_rect(128, 32, 512).valid &&
          !tileset_tile_rect(0, 0, 512).valid);
    check("Klick im Bild trifft die richtige Kachel",
          tileset_tile_at(0, 0, 32, 512) == 0 && tileset_tile_at(31, 31, 32, 512) == 0 &&
          tileset_tile_at(32, 0, 32, 512) == 1 && tileset_tile_at(0, 32, 32, 512) == 8 &&
          tileset_tile_at(255, 511, 32, 512) == 127);
    check("Klick außerhalb trifft nichts",
          tileset_tile_at(-1, 0, 32, 512) == -1 && tileset_tile_at(256, 0, 32, 512) == -1 &&
          tileset_tile_at(0, 512, 32, 512) == -1);
    check("Tilemap-IDs beginnen wie in XP bei 384",
          TILEMAP_TILE_OFFSET == 384 && tileset_tilemap_id(0) == 384 &&
          tileset_tilemap_id(127) == 511 && tileset_tilemap_id(-1) == 0 &&
          tileset_index_from_tilemap(384) == 0 && tileset_index_from_tilemap(383) == -1);

    std::printf("== B7: Autotiles und Terrain-Felder ==\n");
    check("XP hat 7 Autotile-Plätze mit je 48 Frames",
          TILESET_AUTOTILE_SLOTS == 7 && TILESET_AUTOTILE_FRAMES == 48);
    const TilesetRect a0 = tileset_autotile_rect(0, 0, 32, 512);
    check("Autotile-Frame liegt im Block des Platzes",
          a0.valid && a0.x == 0 && a0.y == 0 && a0.w == 32 && a0.h == 32);
    check("Frames laufen im Halbkachel-Raster des Blocks",
          [&] {
              const TilesetRect a1 = tileset_autotile_rect(0, 1, 32, 512);
              return a1.valid && a1.x == 16 && a1.y == 0;
          }());
    check("Platz 1 steht rechts neben Platz 0",
          [&] {
              const TilesetRect a = tileset_autotile_rect(1, 0, 32, 512);
              return a.valid && a.x == 64 && a.y == 0;
          }());
    check("ungültige Plätze und Frames liefern keinen Ausschnitt",
          !tileset_autotile_rect(-1, 0, 32, 512).valid &&
          !tileset_autotile_rect(7, 0, 32, 512).valid &&
          !tileset_autotile_rect(0, 48, 32, 512).valid &&
          !tileset_autotile_rect(0, 0, 32, 16).valid);
    check("Nachbarschaftsbits folgen XP (oben/rechts/unten/links)",
          tileset_autotile_mask(false, false, false, false) == 0 &&
          tileset_autotile_mask(true, false, false, false) == 1 &&
          tileset_autotile_mask(false, true, false, false) == 2 &&
          tileset_autotile_mask(false, false, true, false) == 4 &&
          tileset_autotile_mask(false, false, false, true) == 8 &&
          tileset_autotile_mask(true, true, true, true) == 15);
    check("jede Nachbarschaft wählt einen der 16 Frames",
          tileset_autotile_frame(0) == 0 && tileset_autotile_frame(15) == 15 &&
          tileset_autotile_frame(16) == 0 && tileset_autotile_frame(-1) == 0);

    TilesetTerrain terrain;
    check("Terrain-Tags gehen von 0 bis 7",
          TILESET_TERRAIN_TAGS == 8 && tileset_terrain_valid(0) &&
          tileset_terrain_valid(7) && !tileset_terrain_valid(8) && !tileset_terrain_valid(-1));
    check("fehlende Terrain-Einträge sind Tag 0", terrain.at(0) == 0 && terrain.at(99) == 0);
    check("Terrain-Tag setzen und lesen",
          terrain.set(5, 3) && terrain.at(5) == 3 && terrain.at(4) == 0 &&
          !terrain.set(-1, 2) && !terrain.set(0, 8));
    check("gespeichert wird nur bis zur letzten echten Angabe",
          [&] {
              const std::vector<int> kurz = terrain.trimmed(128);
              return kurz.size() == 6 && kurz[5] == 3;
          }());
    check("Kachelzahl begrenzt die gespeicherten Tags",
          terrain.trimmed(3).size() == 0 && terrain.trimmed(0).empty());

    std::printf("== B7: Vorschau im Fenster ==\n");
    check("Vorschau skaliert ganzzahlig und begrenzt nach oben",
          tileset_preview_scale(256, 512, 256, 512) == 1 &&
          tileset_preview_scale(256, 512, 512, 1024) == 2 &&
          tileset_preview_scale(256, 512, 4096, 8192) == 4 &&
          tileset_preview_scale(256, 512, 100, 100) == 1 &&
          tileset_preview_scale(0, 0, 100, 100) == 1);
    const TilesetRect view = tileset_preview_rect(256, 512, 300, 560, 1);
    check("Vorschau wird im Fenster zentriert",
          view.valid && view.x == 22 && view.y == 24 && view.w == 256 && view.h == 512);
    check("Klick in der Vorschau trifft die Kachel",
          tileset_preview_hit(22, 24, view, 1, 32, 512) == 0 &&
          tileset_preview_hit(22 + 32, 24, view, 1, 32, 512) == 1 &&
          tileset_preview_hit(22, 24 + 32, view, 1, 32, 512) == 8);
    check("Klick neben der Vorschau trifft nichts",
          tileset_preview_hit(0, 0, view, 1, 32, 512) == -1 &&
          tileset_preview_hit(22 + 256, 24, view, 1, 32, 512) == -1 &&
          tileset_preview_hit(30, 30, TilesetRect{}, 1, 32, 512) == -1);
    check("skalierte Vorschau rechnet den Klick zurück",
          [&] {
              const TilesetRect gross = tileset_preview_rect(256, 512, 600, 1100, 2);
              return tileset_preview_hit(gross.x + 64, gross.y, gross, 2, 32, 512) == 1 &&
                     tileset_preview_hit(gross.x, gross.y + 64, gross, 2, 32, 512) == 8;
          }());

    std::printf("== B7: Grafik-Asset-Browser ==\n");
    check("alle XP-Grafiksammlungen sind mit Ordner hinterlegt",
          asset_collections().size() == 11 &&
          asset_collection("tilesets") && asset_collection("characters") &&
          asset_collection("faces") && asset_collection("animations") &&
          asset_collection("battlers") && asset_collection("windowskins") &&
          asset_collection("pictures") && !asset_collection("gibtsnicht"));
    check("Sammlungsordner entsprechen der Engine (ec_asset_subdir)",
          std::string(asset_collection("tilesets")->sub) == "pictures/tilesets" &&
          std::string(asset_collection("faces")->sub) == "pictures/faces" &&
          std::string(asset_collection("pictures")->sub) == "pictures");
    check("Bildendungen werden angenommen, andere nicht",
          asset_accepts_file("held.png") && asset_accepts_file("foto.JPG") &&
          asset_accepts_file("kachel.bmp") && asset_accepts_file("bild.webp") &&
          !asset_accepts_file("lied.ogg") && !asset_accepts_file("daten.json") &&
          !asset_accepts_file("ohneendung"));
    check("versteckte Dateien und Pfadanteile werden abgelehnt",
          !asset_accepts_file(".versteckt.png") && !asset_accepts_file("ordner/bild.png") &&
          !asset_accepts_file("ordner\\bild.png") && !asset_accepts_file("..\\bild.png") &&
          !asset_accepts_file(""));
    check("Endung wird unabhängig von der Schreibweise erkannt",
          asset_extension("HELD.PNG") == "png" && asset_extension("a.b.JPG") == "jpg" &&
          asset_extension("ohne") == "" && asset_extension("punkt.") == "");

    check("Unterordner sind einfache Namen ohne Ausbruch",
          asset_subpath_valid("") && asset_subpath_valid("welt1") &&
          asset_subpath_valid("welt1/dorf") && !asset_subpath_valid("/absolut") &&
          asset_subpath_valid("welt1/") == false && !asset_subpath_valid("welt1//dorf") &&
          !asset_subpath_valid("..") && !asset_subpath_valid("welt1/..") &&
          !asset_subpath_valid("C:/windows") && !asset_subpath_valid("welt1\\dorf"));
    check("Asset-Schlüssel ist relativ zum Projekt und nutzt Slash",
          asset_key("tilesets", "", "welt.png") == "pictures/tilesets/welt.png" &&
          asset_key("characters", "helden", "arik.png") == "pictures/characters/helden/arik.png" &&
          asset_key("pictures", "", "titel.png") == "pictures/titel.png");
    check("ungültige Eingaben liefern keinen Schlüssel",
          asset_key("gibtsnicht", "", "a.png").empty() &&
          asset_key("tilesets", "../ausbruch", "a.png").empty() &&
          asset_key("tilesets", "", "lied.ogg").empty());
    check("Dateiname und Unterordner lassen sich aus dem Schlüssel zurücklesen",
          asset_filename("pictures/characters/helden/arik.png") == "arik.png" &&
          asset_filename("arik.png") == "arik.png" &&
          asset_subdir_of("characters", "pictures/characters/helden/arik.png") == "helden" &&
          asset_subdir_of("characters", "pictures/characters/arik.png") == "" &&
          asset_subdir_of("faces", "pictures/characters/arik.png") == "");
    check("eine Ebene höher führt zum Sammlungsordner",
          asset_parent_subdir("welt1/dorf") == "welt1" &&
          asset_parent_subdir("welt1") == "" && asset_parent_subdir("") == "");

    std::printf("== B7: Drag&Drop-Import ==\n");
    const AssetImport gut = asset_import_check("tilesets", "eigene", "C:/tmp/welt.png", "welt.png");
    check("ein fallengelassenes Bild wird mit Zielschlüssel angenommen",
          gut.accepted && gut.key == "pictures/tilesets/eigene/welt.png" &&
          gut.filename == "welt.png" && gut.reason.empty());
    check("Nicht-Bilder werden mit Grund abgelehnt",
          [&] {
              const AssetImport schlecht = asset_import_check("tilesets", "", "C:/tmp/lied.ogg", "lied.ogg");
              return !schlecht.accepted && schlecht.key.empty() && !schlecht.reason.empty();
          }());
    check("Ausbruch aus dem Projektordner wird abgelehnt",
          !asset_import_check("tilesets", "../../windows", "C:/tmp/a.png", "a.png").accepted &&
          !asset_import_check("tilesets", "", "C:/tmp/x.png", "..\\x.png").accepted &&
          !asset_import_check("gibtsnicht", "", "C:/tmp/a.png", "a.png").accepted);
    check("vorhandene Dateien werden nie überschrieben, sondern umbenannt",
          asset_free_name("welt.png", {}) == "welt.png" &&
          asset_free_name("welt.png", {"welt.png"}) == "welt_2.png" &&
          asset_free_name("welt.png", {"welt.png", "welt_2.png"}) == "welt_3.png" &&
          asset_free_name("ohne", {"ohne"}) == "ohne_2");

    std::printf("== B7: Browserliste mit Ordnern ==\n");
    const auto liste = asset_list_model({"welt2", "Welt1"}, {"b.png", "a.PNG", "lied.ogg", ".weg.png"},
                                        "tilesets", "eigene");
    check("Unterordner stehen vor den Bildern, beide alphabetisch",
          liste.size() == 5 && liste[0].name == ".." && liste[0].folder &&
          liste[1].name == "Welt1" && liste[1].folder && liste[2].name == "welt2" &&
          liste[3].name == "a.PNG" && !liste[3].folder && liste[4].name == "b.png");
    check("Ordner tragen ihren Unterordnerpfad, Bilder ihren Asset-Schlüssel",
          liste[1].key == "eigene/Welt1" &&
          liste[3].key == "pictures/tilesets/eigene/a.PNG" &&
          liste[0].key == "");
    check("Nicht-Bilder und versteckte Dateien erscheinen nicht",
          [&] {
              for (const AssetEntry& e : liste)
                  if (e.name == "lied.ogg" || e.name == ".weg.png") return false;
              return true;
          }());
    check("im Sammlungsordner gibt es kein ..",
          [&] {
              const auto oben = asset_list_model({}, {"a.png"}, "tilesets", "");
              return oben.size() == 1 && oben[0].name == "a.png" &&
                     oben[0].key == "pictures/tilesets/a.png";
          }());
    check("leere Ordner und . / .. werden nicht als Unterordner gezeigt",
          [&] {
              const auto sauber = asset_list_model({"", ".", "..", "echt"}, {}, "tilesets", "");
              return sauber.size() == 1 && sauber[0].name == "echt";
          }());
    check("Vorschau skaliert nur ganzzahlig und passt ins Fenster",
          asset_preview_size(32, 32, 128, 128) == 4 &&
          asset_preview_size(256, 512, 256, 512) == 1 &&
          asset_preview_size(256, 512, 100, 100) == 0 &&
          asset_preview_size(0, 0, 100, 100) == 0);

    // Die Sammlungsordner müssen EXAKT zu ec_asset_subdir passen, sonst
    // speichert der Browser einen Schlüssel, den die Engine nicht findet.
    check("Sammlungsordner stimmen mit ec_asset_subdir überein",
          [&] {
              for (const AssetCollection& c : asset_collections()) {
                  std::string erwartet = ec_asset_subdir(c.key);
                  std::replace(erwartet.begin(), erwartet.end(), '\\', '/');
                  if (erwartet != c.sub) return false;
                  if (ec_asset_is_audio(c.key)) return false;
              }
              // Und umgekehrt: jede Bildsammlung der Befehle kennt der Browser.
              const char* alle[] = {"pictures", "faces", "characters", "animations", "battlers",
                                    "windowskins", "transitions", "panoramas", "fogs",
                                    "battlebacks", "tilesets"};
              for (const char* key : alle) if (!asset_collection(key)) return false;
              return true;
          }());
    check("Audio bleibt beim bisherigen Browser (bgms/bgss/ses)",
          ec_asset_is_audio("bgms") && ec_asset_is_audio("bgss") && ec_asset_is_audio("ses") &&
          !ec_asset_is_audio("pictures") && !ec_asset_is_audio("tilesets"));
    check("Bildendungen des Browsers decken die Befehlsfilter ab",
          [&] {
              const char* bilder[] = {"a.png", "a.jpg", "a.jpeg", "a.bmp", "a.PNG", "a.BMP"};
              for (const char* b : bilder)
                  if (!ec_asset_matches("pictures", b) || !asset_accepts_file(b)) return false;
              return !asset_accepts_file("a.ogg") && ec_asset_matches("bgms", "a.ogg");
          }());
    check("Schlüssel des Browsers entspricht ec_asset_key",
          asset_key("tilesets", "", "welt.png") == ec_asset_key("tilesets", "welt.png") &&
          asset_key("faces", "", "held.png") == ec_asset_key("faces", "held.png"));

    std::printf("TILESET-TEST: %d Prüfungen, %d Fehler\n", checks, failures);
    if (std::getenv("GITHUB_ACTIONS"))
        std::printf("::notice title=Tileset-und-Asset-Browser::%d Prüfungen, %d Fehler\n", checks, failures);
    return failures ? 1 : 0;
}
